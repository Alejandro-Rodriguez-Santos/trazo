#include "backend.h"
#include <QClipboard>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QSaveFile>
#include <QUrl>
#include <QtConcurrent>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

static void restoreObject(fz_context *ctx, pdf_document *doc, int number,
                          pdf_obj *saved) {
  auto copy = pdf_deep_copy_obj(ctx, saved);
  pdf_update_object(ctx, doc, number, copy);
  pdf_drop_obj(ctx, copy);
}
static QByteArray hash(const QByteArray &data) {
  return QCryptographicHash::hash(data, QCryptographicHash::Sha256);
}
static QString localPath(const QString &s) {
  return s.startsWith("file:") ? QUrl(s).toLocalFile() : s;
}
static QString annotId(fz_context *ctx, pdf_annot *a) {
  return QString::number(pdf_to_num(ctx, pdf_annot_obj(ctx, a)));
}
static QColor fromColor(int n, const float *c) {
  if (n == 1)
    return QColor::fromRgbF(c[0], c[0], c[0]);
  if (n == 4)
    return QColor::fromCmykF(c[0], c[1], c[2], c[3]);
  if (n == 3)
    return QColor::fromRgbF(c[0], c[1], c[2]);
  return Qt::black;
}

// MuPDF tessellates shadings and samples rotated images against the clip.
// Preserve their original raster path to keep the same meshes and colours.
static bool supportsRasterBands(fz_context *ctx, fz_display_list *list) {
  struct Inspector {
    fz_device super;
    bool clipSensitive;
  };
  Inspector *inspector = nullptr;
  bool supported = true;
  fz_var(inspector);
  fz_var(supported);
  fz_try(ctx) {
    inspector = fz_new_derived_device(ctx, Inspector);
    inspector->clipSensitive = false;
    inspector->super.fill_shade = [](fz_context *, fz_device *device,
                                     fz_shade *, fz_matrix, float,
                                     fz_color_params) {
      reinterpret_cast<Inspector *>(device)->clipSensitive = true;
    };
    inspector->super.fill_image = [](fz_context *, fz_device *device,
                                     fz_image *, fz_matrix matrix, float,
                                     fz_color_params) {
      if ((matrix.b != 0 || matrix.c != 0) && (matrix.a != 0 || matrix.d != 0))
        reinterpret_cast<Inspector *>(device)->clipSensitive = true;
    };
    inspector->super.fill_image_mask = [](fz_context *, fz_device *device,
                                          fz_image *, fz_matrix matrix,
                                          fz_colorspace *, const float *, float,
                                          fz_color_params) {
      if ((matrix.b != 0 || matrix.c != 0) && (matrix.a != 0 || matrix.d != 0))
        reinterpret_cast<Inspector *>(device)->clipSensitive = true;
    };
    inspector->super.clip_image_mask = [](fz_context *, fz_device *device,
                                          fz_image *, fz_matrix matrix,
                                          fz_rect) {
      if ((matrix.b != 0 || matrix.c != 0) && (matrix.a != 0 || matrix.d != 0))
        reinterpret_cast<Inspector *>(device)->clipSensitive = true;
    };
    fz_run_display_list(ctx, list, &inspector->super, fz_identity,
                        fz_infinite_rect, nullptr);
    fz_close_device(ctx, &inspector->super);
    supported = !inspector->clipSensitive;
  }
  fz_always(ctx) {
    fz_drop_device(ctx, reinterpret_cast<fz_device *>(inspector));
  }
  fz_catch(ctx) { fz_rethrow(ctx); }
  return supported;
}

static QString drawRasterBand(fz_context *ctx, fz_display_list *list,
                              fz_pixmap *target, fz_matrix matrix,
                              fz_irect clip, bool isolated) {
  fz_pixmap *band = nullptr;
  fz_device *device = nullptr;
  QString error;
  fz_var(band);
  fz_var(device);
  fz_try(ctx) {
    if (isolated) {
      const auto bounds = fz_pixmap_bbox(ctx, target);
      // Extra rows keep antialiasing at a band boundary identical to the
      // interior of a page. Workers only copy their nonoverlapping core.
      const fz_irect padded{clip.x0, qMax(bounds.y0, clip.y0 - 2), clip.x1,
                            qMin(bounds.y1, clip.y1 + 2)};
      band =
          fz_new_pixmap_with_bbox(ctx, fz_device_rgb(ctx), padded, nullptr, 0);
      fz_clear_pixmap_with_value(ctx, band, 255);
      device = fz_new_draw_device(ctx, fz_identity, band);
      fz_run_display_list(ctx, list, device, matrix, fz_rect_from_irect(padded),
                          nullptr);
      fz_close_device(ctx, device);
      auto source = fz_pixmap_samples(ctx, band) +
                    (clip.y0 - padded.y0) * fz_pixmap_stride(ctx, band);
      auto dest = fz_pixmap_samples(ctx, target) +
                  (clip.y0 - bounds.y0) * fz_pixmap_stride(ctx, target) +
                  (clip.x0 - bounds.x0) * 3;
      for (int y = clip.y0; y < clip.y1; ++y) {
        std::memcpy(dest, source, size_t(clip.x1 - clip.x0) * 3);
        source += fz_pixmap_stride(ctx, band);
        dest += fz_pixmap_stride(ctx, target);
      }
    } else {
      device = fz_new_draw_device_with_bbox(ctx, fz_identity, target, &clip);
      fz_run_display_list(ctx, list, device, matrix, fz_rect_from_irect(clip),
                          nullptr);
      fz_close_device(ctx, device);
    }
  }
  fz_always(ctx) {
    fz_drop_device(ctx, device);
    fz_drop_pixmap(ctx, band);
  }
  fz_catch(ctx) { error = QString::fromUtf8(fz_caught_message(ctx)); }
  return error;
}

// Display lists are immutable. Each worker owns a context and a pixel buffer;
// none accesses the editable document or shares a drawing device.
static QString drawContents(fz_context *ctx, fz_display_list *list,
                            fz_pixmap *target, fz_matrix matrix, fz_irect clip,
                            QThreadPool &pool, bool supportsBands) {
  const int bands = qMin(pool.maxThreadCount(), (clip.y1 - clip.y0) / 128);
  if (!supportsBands || bands < 2 ||
      qint64(clip.x1 - clip.x0) * (clip.y1 - clip.y0) < 512 * 1024)
    return drawRasterBand(ctx, list, target, matrix, clip, false);

  QList<QFuture<QString>> futures;
  QString error;
  for (int i = 0; i < bands; ++i) {
    const fz_irect band{clip.x0, clip.y0 + (clip.y1 - clip.y0) * i / bands,
                        clip.x1,
                        clip.y0 + (clip.y1 - clip.y0) * (i + 1) / bands};
    auto context = fz_clone_context(ctx);
    if (!context) {
      error = Backend::tr("Cannot initialize raster context");
      break;
    }
    futures.append(
        QtConcurrent::run(&pool, [context, list, target, matrix, band] {
          const auto result =
              drawRasterBand(context, list, target, matrix, band, true);
          fz_drop_context(context);
          return result;
        }));
  }
  // Join every band before reporting a failure: the caller owns the display
  // list and destination and must not free them while a worker is using them.
  for (auto &future : futures) {
    const auto result = future.result();
    if (!result.isEmpty() && error.isEmpty())
      error = result;
  }
  return error;
}
Backend::Backend(QObject *parent) : QObject(parent) {
  m_rasterPool.setMaxThreadCount(qBound(1, QThread::idealThreadCount() / 2, 4));
  readReaderData();
  connect(this, &Backend::changed, this, [this] {
    if(m_notifiedRevision!=m_revision) {
      m_notifiedRevision=m_revision;
      emit revisionChanged();
    }
  });
  m_fitzLockContext.user = this;
  m_fitzLockContext.lock = [](void *user, int index) {
    static_cast<Backend *>(user)->m_fitzMutexes[index].lock();
  };
  m_fitzLockContext.unlock = [](void *user, int index) {
    static_cast<Backend *>(user)->m_fitzMutexes[index].unlock();
  };
  m_ctx = fz_new_context(nullptr, &m_fitzLockContext, 128 * 1024 * 1024);
  if (!m_ctx)
    qFatal("Cannot initialize MuPDF");
  m_renderTimer.setSingleShot(true);
  connect(&m_renderTimer, &QTimer::timeout, this, &Backend::startRender);
  connect(&m_worker, &QFutureWatcher<Frame>::finished, this, [this] {
    auto result = m_worker.result();
    m_activePage = -1;
    if (result.revision == m_revision) {
      int cost = qMax(1, int(result.image.sizeInBytes() / 1024));
      m_frames.insert(result.page, new Frame(result), cost);
      emit rendered(result.page);
      if (!result.error.isEmpty())
        fail(result.error);
    }
    emit busyChanged();
    if (!m_requests.isEmpty() && !m_renderTimer.isActive()) {
      m_renderTimer.start(0);
    }
  });
  m_searchTimer.setSingleShot(true);
  connect(&m_searchTimer, &QTimer::timeout, this, [this] {
    if (!m_mutex.tryLock()) {
      m_searchTimer.start(5);
      return;
    }
    m_searchResults.append(searchPage(m_searchPage++, m_searchQuery));
    m_mutex.unlock();
    if (m_searchPage <= m_searchEnd)
      m_searchTimer.start(1);
    else
      emit searchFinished(std::exchange(m_searchResults, {}));
  });
}
Backend::~Backend() {
  m_worker.waitForFinished();
  clearPageCaches();
  clearHistory();
  freeState(m_inlineBefore);
  pdf_drop_document(m_ctx, m_doc);
  fz_drop_context(m_ctx);
}
QString Backend::fileName() const { return QFileInfo(m_path).fileName(); }
void Backend::fail(const QString &message) {
  qWarning().noquote() << message;
  m_status = message;
  emit changed();
  emit error(message);
}
bool Backend::attempt(const std::function<void()> &action, QString *message) {
  bool ok = true;
  fz_var(ok);
  fz_try(m_ctx) { action(); }
  fz_catch(m_ctx) {
    ok = false;
    if (message)
      *message = QString::fromUtf8(fz_caught_message(m_ctx));
  }
  return ok;
}
bool Backend::openFile(const QString &name) {
  endErase();
  finishInline();
  QString path = QFileInfo(localPath(name)).canonicalFilePath();
  QFile file(path);
  if (path.isEmpty() || !file.open(QIODevice::ReadOnly)) {
    fail(tr("Cannot open this PDF."));
    return false;
  }
  QByteArray data = file.readAll();
  emit leavingDocument();
  m_renderTimer.stop();
  m_worker.waitForFinished();
  QMutexLocker documentLock(&m_mutex);
  pdf_document *doc = nullptr;
  fz_buffer *buffer = nullptr;
  fz_stream *stream = nullptr;
  QString message;
  int pages = 0;
  QSizeF size;
  QList<QSizeF> sizes;
  const bool ok = attempt(
      [&] {
        buffer = fz_new_buffer_from_copied_data(
            m_ctx, reinterpret_cast<const unsigned char *>(data.constData()),
            data.size());
        stream = fz_open_buffer(m_ctx, buffer);
        doc = pdf_open_document_with_stream(m_ctx, stream);
        if (pdf_needs_password(m_ctx, doc))
          fz_throw(m_ctx, FZ_ERROR_ARGUMENT, "Password required");
        if (!pdf_has_permission(m_ctx, doc, FZ_PERMISSION_ANNOTATE))
          fz_throw(m_ctx, FZ_ERROR_ARGUMENT, "Annotations are not allowed");
        pages = pdf_count_pages(m_ctx, doc);
        if (!pages)
          fz_throw(m_ctx, FZ_ERROR_ARGUMENT, "Empty PDF");
        for (int i = 0; i < pages; ++i) {
          fz_rect rect;
          fz_matrix matrix;
          pdf_page_obj_transform_box(m_ctx, pdf_lookup_page_obj(m_ctx, doc, i),
                                     &rect, &matrix, FZ_CROP_BOX);
          rect = fz_transform_rect(rect, matrix);
          sizes.append({rect.x1 - rect.x0, rect.y1 - rect.y0});
        }
        size = sizes[0];
      },
      &message);
  fz_drop_stream(m_ctx, stream);
  fz_drop_buffer(m_ctx, buffer);
  if (!ok) {
    pdf_drop_document(m_ctx, doc);
    documentLock.unlock();
    fail(tr("Cannot open this PDF.") + " " + message);
    return false;
  }
  clearHistory();
  clearPageCaches();
  pdf_drop_document(m_ctx, m_doc);
  m_doc = doc;
  m_sizes = sizes;
  m_requests.clear();
  m_path = path;
  m_diskHash = hash(data);
  m_pages = pages;
  m_page = 0;
  m_size = size;
  m_index = m_savedIndex = m_steps = 0;
  ++m_revision;
  m_frame = {};
  m_status = tr("Ready");
  documentLock.unlock();
  QTimer::singleShot(0, this, [this] {
    if (m_requests.isEmpty() && m_activePage < 0)
      requestRender(m_scale);
  });
  emit changed();
  emit rendered();
  emit opened(m_path);
  return true;
}
bool Backend::diskUnchanged() const {
  QFile f(m_path);
  return f.open(QIODevice::ReadOnly) && hash(f.readAll()) == m_diskHash;
}
bool Backend::save(const QString &name) {
  endErase();
  finishInline();
  if (!m_doc)
    return false;
  if (name.isEmpty() && m_path.isEmpty()) {
    fail(tr("Choose a PDF destination with Save as"));
    return false;
  }
  QString target =
      name.isEmpty() ? m_path : QFileInfo(localPath(name)).absoluteFilePath();
  if (!target.endsWith(".pdf", Qt::CaseInsensitive))
    target += ".pdf";
  if (QFileInfo(target).isSymLink())
    target = QFileInfo(target).canonicalFilePath();
  const bool same = target == m_path;
  if (same && !diskUnchanged()) {
    fail(tr(
        "The file changed outside Trazo. Use Save as to keep both versions."));
    return false;
  }
  QByteArray bytes;
  QString message;
  fz_buffer *buffer = nullptr;
  fz_output *output = nullptr;
  bool ok;
  {
    QMutexLocker lock(&m_mutex);
    ok = attempt(
        [&] {
          buffer = fz_new_buffer(m_ctx, 4096);
          output = fz_new_output_with_buffer(m_ctx, buffer);
          auto options = pdf_default_write_options;
          options.do_compress = 1;
          pdf_write_document(m_ctx, m_doc, output, &options);
          fz_close_output(m_ctx, output);
          unsigned char *data = nullptr;
          auto size = fz_buffer_storage(m_ctx, buffer, &data);
          bytes =
              QByteArray(reinterpret_cast<const char *>(data), qsizetype(size));
        },
        &message);
    fz_drop_output(m_ctx, output);
    fz_drop_buffer(m_ctx, buffer);
    if (ok) {
      pdf_document *check = nullptr;
      fz_stream *stream = nullptr;
      ok = attempt(
          [&] {
            stream = fz_open_memory(
                m_ctx,
                reinterpret_cast<const unsigned char *>(bytes.constData()),
                bytes.size());
            check = pdf_open_document_with_stream(m_ctx, stream);
            if (pdf_count_pages(m_ctx, check) != m_pages)
              fz_throw(m_ctx, FZ_ERROR_FORMAT, "Page count changed");
          },
          &message);
      pdf_drop_document(m_ctx, check);
      fz_drop_stream(m_ctx, stream);
    }
  }
  if (!ok) {
    fail(tr("Could not generate the PDF. Your changes are still open.") + " " +
         message);
    return false;
  }
  if (same && !diskUnchanged()) {
    fail(tr(
        "The file changed outside Trazo. Use Save as to keep both versions."));
    return false;
  }
  QSaveFile outputFile(target);
  outputFile.setDirectWriteFallback(false);
  if (!outputFile.open(QIODevice::WriteOnly) ||
      outputFile.write(bytes) != bytes.size() || !outputFile.commit()) {
    fail(tr("Could not save: %1").arg(outputFile.errorString()));
    return false;
  }
  m_path = target;
  m_diskHash = hash(bytes);
  m_savedIndex = m_index;
  m_status = tr("Saved in the PDF");
  emit changed();
  return true;
}
void Backend::setPage(int pageNumber) {
  if (!m_doc || pageNumber < 0 || pageNumber >= m_pages || pageNumber == m_page)
    return;
  m_page = pageNumber;
  m_size = pageSizeAt(pageNumber);
  emit changed();
}
QList<Mark> Backend::marks(int n) {
  QList<Mark> out;
  if (!m_doc || n < 0 || n >= m_pages)
    return out;
  QMutexLocker lock(&m_mutex);
  pdf_page *page = nullptr;
  QString message;
  bool ok = attempt(
      [&] {
        page = pdf_load_page(m_ctx, m_doc, n);
        auto bounds = pdf_bound_page(m_ctx, page, FZ_CROP_BOX);
        double w = bounds.x1 - bounds.x0, h = bounds.y1 - bounds.y0;
        for (auto a = pdf_first_annot(m_ctx, page); a;
             a = pdf_next_annot(m_ctx, a)) {
          auto type = pdf_annot_type(m_ctx, a);
          if (type == PDF_ANNOT_LINK || type == PDF_ANNOT_WIDGET ||
              type == PDF_ANNOT_POPUP)
            continue;
          Mark m;
          m.id = annotId(m_ctx, a);
          m.page = n;
          m.ink = type == PDF_ANNOT_INK;
          m.kind = type;
          m.text = QString::fromUtf8(pdf_annot_contents(m_ctx, a));
          m.flags = pdf_annot_flags(m_ctx, a);
          auto r = type == PDF_ANNOT_FREE_TEXT ? pdf_annot_rect(m_ctx, a)
                                               : pdf_bound_annot(m_ctx, a);
          m.rect = {(r.x0 - bounds.x0) / w, (r.y0 - bounds.y0) / h,
                    (r.x1 - r.x0) / w, (r.y1 - r.y0) / h};
          float color[4] = {};
          int count = 0;
          pdf_annot_color(m_ctx, a, &count, color);
          m.style.colorValue = fromColor(count, color);
          m.style.widthValue =
              type == PDF_ANNOT_INK ? pdf_annot_border_width(m_ctx, a) : 1;
          m.style.opacityValue = pdf_annot_opacity(m_ctx, a);
          if (m.ink) {
            for (int i = 0; i < pdf_annot_ink_list_count(m_ctx, a); ++i) {
              QVector<QPointF> points;
              for (int j = 0; j < pdf_annot_ink_list_stroke_count(m_ctx, a, i);
                   ++j) {
                auto p = pdf_annot_ink_list_stroke_vertex(m_ctx, a, i, j);
                points.append({(p.x - bounds.x0) / w, (p.y - bounds.y0) / h});
              }
              m.paths.append(points);
            }
          } else if (type == PDF_ANNOT_FREE_TEXT) {
            const char *font = nullptr;
            float size = 14;
            pdf_annot_default_appearance(m_ctx, a, &font, &size, &count, color);
            m.font = QFont("Helvetica");
            m.font.setPointSizeF(size > 0 ? size : 14);
            m.textColor = fromColor(count, color);
          }
          out.append(m);
        }
      },
      &message);
  fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
  if (!ok)
    fail(message);
  return out;
}
Backend::PageState Backend::capturePage(pdf_page *page) {
  PageState state;
  auto annots = pdf_dict_get(m_ctx, page->obj, PDF_NAME(Annots));
  state.annots = annots ? pdf_deep_copy_obj(m_ctx, annots)
                        : pdf_new_array(m_ctx, m_doc, 0);
  for (int i = 0; i < pdf_array_len(m_ctx, annots); ++i) {
    auto ref = pdf_array_get(m_ctx, annots, i);
    int num = pdf_to_num(m_ctx, ref);
    if (num)
      state.objects.insert(
          num, pdf_deep_copy_obj(m_ctx, pdf_resolve_indirect(m_ctx, ref)));
  }
  return state;
}
void Backend::freeState(PageState &state) {
  pdf_drop_obj(m_ctx, state.annots);
  state.annots = nullptr;
  for (auto obj : state.objects)
    pdf_drop_obj(m_ctx, obj);
  state.objects.clear();
}
void Backend::clearHistory() {
  for (auto &e : m_history) {
    freeState(e.before);
    freeState(e.after);
    pdf_drop_obj(m_ctx, e.insertedPage);
    pdf_drop_obj(m_ctx, e.pageDictionaryBefore);
    pdf_drop_obj(m_ctx, e.pageDictionaryAfter);
  }
  m_history.clear();
}
void Backend::restorePage(int number, const PageState &state) {
  auto page = pdf_load_page(m_ctx, m_doc, number);
  for (auto it = state.objects.cbegin(); it != state.objects.cend(); ++it) {
    auto copy = pdf_deep_copy_obj(m_ctx, it.value());
    pdf_update_object(m_ctx, m_doc, it.key(), copy);
    pdf_drop_obj(m_ctx, copy);
  }
  auto array = pdf_deep_copy_obj(m_ctx, state.annots);
  pdf_dict_put(m_ctx, page->obj, PDF_NAME(Annots), array);
  pdf_drop_obj(m_ctx, array);
  pdf_sync_open_pages(m_ctx, m_doc);
  for (auto a = pdf_first_annot(m_ctx, page); a; a = pdf_next_annot(m_ctx, a))
    if (state.objects.contains(pdf_to_num(m_ctx, pdf_annot_obj(m_ctx, a))) &&
        pdf_annot_type(m_ctx, a) != PDF_ANNOT_STAMP &&
        !pdf_to_bool(m_ctx, pdf_dict_gets(m_ctx, pdf_annot_obj(m_ctx, a),
                                          "TrazoSticky")))
      pdf_annot_request_resynthesis(m_ctx, a);
  pdf_update_page(m_ctx, page);
  fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
}
void Backend::historyChanged() {
  ++m_revision;
  m_status = tr("Unsaved changes");
  emit changed();
  requestEditedPage(m_page);
}
void Backend::edit(const QString &,
                   const std::function<void(pdf_page *)> &action) {
  if (!m_doc)
    return;
  QString message;
  pdf_page *page = nullptr;
  HistoryEntry entry;
  entry.page = m_page;
  bool ok;
  {
    QMutexLocker lock(&m_mutex);
    ok = attempt(
        [&] {
          page = pdf_load_page(m_ctx, m_doc, m_page);
          entry.before = capturePage(page);
          action(page);
          pdf_update_page(m_ctx, page);
          entry.after = capturePage(page);
          for (auto it = entry.before.objects.begin();
               it != entry.before.objects.end();) {
            auto other = entry.after.objects.find(it.key());
            if (other != entry.after.objects.end() &&
                pdf_objcmp(m_ctx, it.value(), other.value()) == 0) {
              pdf_drop_obj(m_ctx, it.value());
              pdf_drop_obj(m_ctx, other.value());
              entry.after.objects.erase(other);
              it = entry.before.objects.erase(it);
            } else
              ++it;
          }
        },
        &message);
    fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
    if (ok) {
      record(entry);
    } else {
      if (entry.before.annots)
        attempt([&] { restorePage(entry.page, entry.before); });
      freeState(entry.before);
      freeState(entry.after);
    }
  }
  if (!ok) {
    fail(message);
    return;
  }
  historyChanged();
}
void Backend::pasteClipboardImage(int number, QPointF center) {
  if (!m_doc || number < 0 || number >= m_pages || m_textActive ||
      !std::isfinite(center.x()) || !std::isfinite(center.y()))
    return;
  QImage image = QGuiApplication::clipboard()->image();
  if (image.isNull())
    return;

  const auto pageSize = pageSizeAt(number);
  if (pageSize.isEmpty())
    return;

  // Size the stamp using the clipboard image's logical pixels at 96 dpi.
  const QSizeF naturalSize =
      QSizeF(image.size()) * (.75 / image.devicePixelRatio());
  const double fitScale =
      qMin(1., .9 * qMin(pageSize.width() / naturalSize.width(),
                        pageSize.height() / naturalSize.height()));
  const QSizeF stampSize = naturalSize * fitScale;
  constexpr int maxImageSide = 3072;
  constexpr double pixelsPerPoint = 240. / 72.;
  const double pixelScale = std::min({
      1., double(maxImageSide) / qMax(image.width(), image.height()),
      stampSize.width() * pixelsPerPoint / image.width(),
      stampSize.height() * pixelsPerPoint / image.height()});
  if (pixelScale < 1.) {
    const QSize pixelSize = (image.size() * pixelScale).expandedTo({1, 1});
    image = image.scaled(pixelSize, Qt::IgnoreAspectRatio,
                         Qt::SmoothTransformation);
  }
  const bool alpha = image.hasAlphaChannel();
  image = std::move(image).convertToFormat(
      alpha ? QImage::Format_RGBA8888_Premultiplied : QImage::Format_RGB888);
  if (image.isNull())
    return;

  endErase();
  setPage(number);
  fz_pixmap *pixmap = nullptr;
  fz_image *stampImage = nullptr;
  pdf_annot *stamp = nullptr;
  edit(tr("Paste image"), [&](pdf_page *page) {
    const fz_rect bounds = pdf_bound_page(m_ctx, page, FZ_CROP_BOX);
    const double width = stampSize.width(), height = stampSize.height();
    const double x =
        bounds.x0 + qBound(0., center.x() * pageSize.width() - width / 2,
                           pageSize.width() - width);
    const double y =
        bounds.y0 + qBound(0., center.y() * pageSize.height() - height / 2,
                           pageSize.height() - height);

    // The stamp appearance is drawn in PDF space, before page rotation.
    const int rotation = pdf_to_int(
        m_ctx, pdf_dict_get_inheritable(m_ctx, page->obj, PDF_NAME(Rotate)));
    if (rotation % 360)
      image = image.transformed(QTransform().rotate(-rotation));
    if (image.isNull())
      fz_throw(m_ctx, FZ_ERROR_SYSTEM, "Could not prepare the clipboard image");
    pixmap = fz_new_pixmap(m_ctx, fz_device_rgb(m_ctx), image.width(),
                           image.height(), nullptr, alpha);
    const auto rowSize = size_t(image.width()) * (alpha ? 4 : 3);
    for (int row = 0; row < image.height(); ++row)
      std::memcpy(pixmap->samples + row * pixmap->stride,
                  image.constScanLine(row), rowSize);
    stampImage = fz_new_image_from_pixmap(m_ctx, pixmap, nullptr);
    stamp = pdf_create_annot(m_ctx, page, PDF_ANNOT_STAMP);
    pdf_set_annot_flags(m_ctx, stamp, PDF_ANNOT_IS_PRINT);
    pdf_set_annot_rect(m_ctx, stamp, {float(x), float(y), float(x + width),
                                     float(y + height)});
    pdf_set_annot_stamp_image(m_ctx, stamp, stampImage);
  });
  pdf_drop_annot(m_ctx, stamp);
  fz_drop_image(m_ctx, stampImage);
  fz_drop_pixmap(m_ctx, pixmap);
}
void Backend::undo() {
  endErase();
  finishInline();
  if (!canUndo())
    return;
  QString message;
  int structuralAt = -1;
  {
    QMutexLocker lock(&m_mutex);
    const auto &e = m_history[m_index - 1];
    if (!attempt(
            [&] {
              if (e.global) {
                for (auto it = e.before.objects.cbegin();
                     it != e.before.objects.cend(); ++it)
                  restoreObject(m_ctx, m_doc, it.key(), it.value());
                emit structureChanged();
              } else if (e.insertedPage) {
                pdf_delete_page(m_ctx, m_doc, e.page);
                rebuildGeometry();
                structuralAt = e.page;
              } else if (e.pageDictionaryBefore) {
                auto page = pdf_lookup_page_obj(m_ctx, m_doc, e.page);
                restoreObject(m_ctx, m_doc, pdf_to_num(m_ctx, page),
                              e.pageDictionaryBefore);
                pdf_sync_open_pages(m_ctx, m_doc);
                rebuildGeometry();
              } else
                restorePage(e.page, e.before);
            },
            &message)) {
      fail(message);
      return;
    }
    --m_index;
  }
  if (structuralAt >= 0)
    emit pageStructureChanged(structuralAt, -1);
  historyChanged();
}
void Backend::redo() {
  endErase();
  finishInline();
  if (!canRedo())
    return;
  QString message;
  int structuralAt = -1;
  {
    QMutexLocker lock(&m_mutex);
    const auto &e = m_history[m_index];
    if (!attempt(
            [&] {
              if (e.global) {
                for (auto it = e.after.objects.cbegin();
                     it != e.after.objects.cend(); ++it)
                  restoreObject(m_ctx, m_doc, it.key(), it.value());
                emit structureChanged();
              } else if (e.insertedPage) {
                pdf_insert_page(m_ctx, m_doc, e.page, e.insertedPage);
                rebuildGeometry();
                structuralAt = e.page;
              } else if (e.pageDictionaryAfter) {
                auto page = pdf_lookup_page_obj(m_ctx, m_doc, e.page);
                restoreObject(m_ctx, m_doc, pdf_to_num(m_ctx, page),
                              e.pageDictionaryAfter);
                pdf_sync_open_pages(m_ctx, m_doc);
                rebuildGeometry();
              } else
                restorePage(e.page, e.after);
            },
            &message)) {
      fail(message);
      return;
    }
    ++m_index;
  }
  if (structuralAt >= 0)
    emit pageStructureChanged(structuralAt, 1);
  historyChanged();
}
quint64 Backend::addInk(const QVector<QPointF> &input, const QColor &color,
                        double width, double opacity, bool highlighter) {
  if (!loaded() || input.isEmpty())
    return m_revision;
  QVector<fz_point> points;
  for (auto p : input)
    points.append({float(qBound(0., p.x(), 1.) * m_size.width()),
                   float(qBound(0., p.y(), 1.) * m_size.height())});
  if (points.size() == 1)
    points.append({points[0].x + .01f, points[0].y + .01f});
  int count = points.size();
  float rgb[3] = {float(color.redF()), float(color.greenF()),
                  float(color.blueF())};
  pdf_annot *created = nullptr;
  edit(tr("Pen"), [&](pdf_page *page) {
    created = pdf_create_annot(m_ctx, page, PDF_ANNOT_INK);
    pdf_set_annot_ink_list(m_ctx, created, 1, &count, points.constData());
    pdf_set_annot_border_width(m_ctx, created, width);
    pdf_set_annot_color(m_ctx, created, 3, rgb);
    pdf_set_annot_opacity(m_ctx, created, opacity);
    pdf_set_annot_flags(m_ctx, created, PDF_ANNOT_IS_PRINT);
    if (highlighter)
      pdf_dict_puts(m_ctx, pdf_annot_obj(m_ctx, created),
                    "TrazoHandHighlighter", PDF_TRUE);
    pdf_update_annot(m_ctx, created);
  });
  pdf_drop_annot(m_ctx, created);
  return m_revision;
}
void Backend::addText(double x, double y, const QString &text,
                      const QColor &color, double size, const QString &id) {
  if (!loaded())
    return;
  const double left = qBound(0., x, .95) * m_size.width(),
               top = qBound(0., y, .97) * m_size.height();
  const double width = qMin(300., m_size.width() - left);
  QFont font("Nimbus Sans");
  font.setPixelSize(qRound(size));
  auto measured = QFontMetricsF(font).boundingRect(
      QRectF(0, 0, width - 6, 10000), Qt::TextWordWrap, text);
  const double height = qMin(m_size.height() - top,
                             qMax(size * 1.6, measured.height() + size * .8));
  fz_rect rect = {float(left), float(top), float(left + width),
                  float(top + height)};
  float rgb[3] = {float(color.redF()), float(color.greenF()),
                  float(color.blueF())};
  QByteArray utf8 = text.toUtf8();
  pdf_annot *created = nullptr;
  edit(tr("Text"), [&](pdf_page *page) {
    pdf_annot *a = nullptr;
    if (!id.isEmpty())
      for (auto candidate = pdf_first_annot(m_ctx, page); candidate;
           candidate = pdf_next_annot(m_ctx, candidate))
        if (annotId(m_ctx, candidate) == id) {
          a = candidate;
          break;
        }
    if (text.trimmed().isEmpty()) {
      if (a)
        pdf_delete_annot(m_ctx, page, a);
      return;
    }
    if (!a) {
      created = pdf_create_annot(m_ctx, page, PDF_ANNOT_FREE_TEXT);
      a = created;
      pdf_set_annot_flags(m_ctx, a, PDF_ANNOT_IS_PRINT);
    }
    pdf_set_annot_rect(m_ctx, a, rect);
    pdf_set_annot_border_width(m_ctx, a, 0);
    pdf_set_annot_default_appearance(m_ctx, a, "Helv", size, 3, rgb);
    pdf_set_annot_contents(m_ctx, a, utf8.constData());
    pdf_update_annot(m_ctx, a);
  });
  pdf_drop_annot(m_ctx, created);
}
static double distance(QPointF p, QPointF a, QPointF b) {
  QPointF v = b - a;
  double vv = QPointF::dotProduct(v, v);
  double t = vv ? qBound(0., QPointF::dotProduct(p - a, v) / vv, 1.) : 0;
  return QLineF(p, a + t * v).length();
}
void Backend::eraseAt(double x, double y, double radius) {
  beginErase(m_page);
  eraseTo({x, y}, radius);
  endErase();
}
void Backend::beginErase(int page) {
  endErase();
  m_erasePage = page;
  m_eraseMarks = marks(page);
  m_eraseMarks.removeIf([](const Mark &mark) {
    return mark.flags & (PDF_ANNOT_IS_LOCKED | PDF_ANNOT_IS_READ_ONLY);
  });
}
void Backend::endErase() {
  m_erasePage = m_eraseHistory = -1;
  m_erasePoint.reset();
  m_eraseMarks.clear();
}
void Backend::eraseTo(QPointF point, double radius) {
  if (m_erasePage < 0 || m_eraseMarks.isEmpty())
    return;
  const QPointF previous = m_erasePoint.value_or(point);
  m_erasePoint = point;
  const auto size = pageSizeAt(m_erasePage);
  const double rx = radius / size.width(), ry = radius / size.height();
  const auto sweep =
      QRectF(previous, point).normalized().adjusted(-rx, -ry, rx, ry);
  auto toPoints = [size](QPointF p) {
    return QPointF(p.x() * size.width(), p.y() * size.height());
  };
  const QPointF start = toPoints(previous), end = toPoints(point);
  QSet<QString> ids;
  for (const auto &mark : std::as_const(m_eraseMarks)) {
    if (!mark.rect.intersects(sweep) && !mark.rect.contains(point))
      continue;
    bool hit = !mark.ink && mark.rect.contains(point);
    if (mark.ink) {
      const double tolerance = radius + mark.style.width() / 2;
      for (const auto &path : mark.paths) {
        for (int i = 1; i < path.size(); ++i) {
          const auto a = toPoints(path[i - 1]), b = toPoints(path[i]);
          if (QLineF(start, end).intersects(QLineF(a, b)) ==
                  QLineF::BoundedIntersection ||
              qMin(qMin(distance(start, a, b), distance(end, a, b)),
                   qMin(distance(a, start, end), distance(b, start, end))) <=
                  tolerance) {
            hit = true;
            break;
          }
        }
        if (hit)
          break;
      }
    }
    if (hit)
      ids.insert(mark.id);
  }
  if (ids.isEmpty())
    return;

  HistoryEntry entry;
  entry.page = m_erasePage;
  pdf_page *page = nullptr;
  QString error;
  {
    QMutexLocker lock(&m_mutex);
    const bool ok = attempt(
        [&] {
          page = pdf_load_page(m_ctx, m_doc, entry.page);
          auto annots = pdf_dict_get(m_ctx, page->obj, PDF_NAME(Annots));
          entry.before.annots = pdf_copy_array(m_ctx, annots);
          for (auto annot = pdf_first_annot(m_ctx, page); annot;) {
            auto next = pdf_next_annot(m_ctx, annot);
            if (ids.contains(annotId(m_ctx, annot))) {
              auto object = pdf_annot_obj(m_ctx, annot);
              entry.before.objects.insert(
                  pdf_to_num(m_ctx, object),
                  pdf_deep_copy_obj(m_ctx,
                                    pdf_resolve_indirect(m_ctx, object)));
              pdf_delete_annot(m_ctx, page, annot);
            }
            annot = next;
          }
          annots = pdf_dict_get(m_ctx, page->obj, PDF_NAME(Annots));
          entry.after.annots = annots ? pdf_copy_array(m_ctx, annots)
                                      : pdf_new_array(m_ctx, m_doc, 0);
        },
        &error);
    fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
    if (!ok) {
      if (entry.before.annots)
        attempt([&] { restorePage(entry.page, entry.before); });
      freeState(entry.before);
      freeState(entry.after);
    } else if (m_eraseHistory == m_index - 1 && m_eraseHistory >= 0 &&
               m_index == m_steps && m_savedIndex != m_index) {
      auto &gesture = m_history[m_eraseHistory];
      gesture.before.objects.insert(entry.before.objects);
      entry.before.objects.clear();
      freeState(entry.before);
      freeState(gesture.after);
      gesture.after = entry.after;
    } else {
      record(entry);
      m_eraseHistory = m_index - 1;
    }
  }
  if (!error.isEmpty()) {
    fail(error);
    return;
  }
  m_eraseMarks.removeIf(
      [&ids](const Mark &mark) { return ids.contains(mark.id); });
  ++m_revision;
  m_status = tr("Unsaved changes");
  emit changed();
  requestEditedPage(m_erasePage);
}
void Backend::editTextAt(double x, double y) {
  auto all = marks(m_page);
  for (auto it = all.crbegin(); it != all.crend(); ++it)
    if (it->kind == PDF_ANNOT_FREE_TEXT && it->rect.contains({x, y}) &&
        !(it->flags & (PDF_ANNOT_IS_LOCKED | PDF_ANNOT_IS_READ_ONLY))) {
      emit textRequested(it->rect.x(), it->rect.y(), it->text, it->id,
                         it->textColor, it->font.pointSizeF());
      return;
    }
  emit textRequested(x, y, {}, {}, QColor(), 0);
}
const Frame &Backend::frame(int number) const {
  auto f = m_frames.object(number);
  return f ? *f : m_frame;
}
QSizeF Backend::pageSizeAt(int n) const {
  return n >= 0 && n < m_sizes.size() ? m_sizes[n] : QSizeF(595, 842);
}
void Backend::requestRender(double scale) {
  m_scale = scale;
  requestPage(m_page, scale);
}
void Backend::requestEditedPage(int page) {
  const auto desired =
      m_pageViews.value(page, Request{m_scale, QRectF(0, 0, 1, 1)});
  requestPage(page, desired.scale, desired.region);
}
void Backend::requestPage(int number, double scale, QRectF region) {
  if (!m_doc || number < 0 || number >= m_pages)
    return;
  scale = qBound(.1, scale, 64.);
  m_pageViews[number] = {scale, region};
  auto existing = m_frames.object(number);
  if (existing && existing->revision == m_revision &&
      qAbs(existing->scale - scale) < .01 && existing->region == region) {
    m_requests.remove(number);
    return;
  }
  if (m_activePage == number && m_activeRevision == m_revision &&
      qAbs(m_activeRequest.scale - scale) < .01 &&
      m_activeRequest.region == region) {
    m_requests.remove(number);
    return;
  }
  m_requests[number] = {scale, region};
  if (!m_worker.isRunning() && !m_renderTimer.isActive())
    m_renderTimer.start(0);
}
void Backend::clearPageCaches() {
  ++m_renderGeneration;
  cancelSearch();
  m_selection.clear();
  m_selectionText.clear();
  m_selectionPage = -1;
  m_frames.clear();
  m_pageViews.clear();
  m_rasters.clear();
  m_displayLists.clear();
  m_textPages.clear();
}

QImage Backend::renderPage(int pageNumber, double scale, QString *message,
                           QRectF region, quint64 *inlineSession) {
  pdf_page *page = nullptr;
  fz_device *device = nullptr;
  fz_display_list *contents = nullptr, *annotations = nullptr;
  fz_pixmap *previous = nullptr, *base = nullptr, *annotated = nullptr;
  fz_context *drawContext = nullptr;
  fz_irect bounds{};
  quint64 generation = 0;
  bool dark = false, supportsBands = true;
  QString drawError;
  QColor foreground, background;
  QImage image;
  {
    QMutexLocker lock(&m_mutex);
    if (!m_doc || pageNumber < 0 || pageNumber >= m_pages)
      return {};
    const bool editingFreeText = m_textActive && !m_inlineSticky &&
                                 m_inlinePage == pageNumber;
    if (inlineSession && editingFreeText)
      *inlineSession = m_inlineSession;
    generation = m_renderGeneration;
    dark = m_dark;
    foreground = m_customForeground;
    background = m_customBackground;
    const auto size = pageSizeAt(pageNumber);
    bounds = fz_round_rect({float(region.x() * size.width() * scale),
                            float(region.y() * size.height() * scale),
                            float(region.right() * size.width() * scale),
                            float(region.bottom() * size.height() * scale)});
    const bool ok = attempt(
        [&] {
          page = pdf_load_page(m_ctx, m_doc, pageNumber);
          auto cached = m_rasters.object(pageNumber);
          if (cached && cached->scale == scale) {
            previous = fz_keep_pixmap(m_ctx, cached->pixmap);
            auto old = fz_pixmap_bbox(m_ctx, previous);
            if (old.x0 == bounds.x0 && old.y0 == bounds.y0 &&
                old.x1 == bounds.x1 && old.y1 == bounds.y1)
              base = fz_keep_pixmap(m_ctx, previous);
          }
          if (!base) {
            auto display = m_displayLists.object(pageNumber);
            if (display) {
              contents = fz_keep_display_list(m_ctx, display->list);
              supportsBands = display->supportsBands;
            } else {
              contents = fz_new_display_list(
                  m_ctx, pdf_bound_page(m_ctx, page, FZ_CROP_BOX));
              device = fz_new_list_device(m_ctx, contents);
              pdf_run_page_contents(m_ctx, page, device, fz_identity, nullptr);
              fz_close_device(m_ctx, device);
              fz_drop_device(m_ctx, std::exchange(device, nullptr));
              supportsBands = supportsRasterBands(m_ctx, contents);
              m_displayLists.insert(
                  pageNumber, new DisplayList{m_ctx, fz_keep_display_list(
                                                         m_ctx, contents),
                                               supportsBands});
            }
          }
          if (pdf_first_annot(m_ctx, page) || pdf_first_widget(m_ctx, page)) {
            annotations = fz_new_display_list(
                m_ctx, pdf_bound_page(m_ctx, page, FZ_CROP_BOX));
            device = fz_new_list_device(m_ctx, annotations);
            if (editingFreeText && !m_inlineId.isEmpty()) {
              const int editingId = m_inlineId.toInt();
              for (auto annot = pdf_first_annot(m_ctx, page); annot;
                   annot = pdf_next_annot(m_ctx, annot)) {
                if (pdf_to_num(m_ctx, pdf_annot_obj(m_ctx, annot)) != editingId)
                  pdf_run_annot(m_ctx, annot, device, fz_identity, nullptr);
              }
            } else {
              pdf_run_page_annots(m_ctx, page, device, fz_identity, nullptr);
            }
            pdf_run_page_widgets(m_ctx, page, device, fz_identity, nullptr);
            fz_close_device(m_ctx, device);
          }
          drawContext = fz_clone_context(m_ctx);
        },
        message);
    fz_drop_device(m_ctx, std::exchange(device, nullptr));
    fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
    if (!ok || !drawContext) {
      fz_drop_display_list(m_ctx, contents);
      fz_drop_display_list(m_ctx, annotations);
      fz_drop_pixmap(m_ctx, previous);
      fz_drop_pixmap(m_ctx, base);
      fz_drop_context(drawContext);
      return {};
    }
  }
  // Display lists own immutable drawing data. Rasterization uses its own
  // context so editing and pointer input do not wait for image compositing.
  fz_var(base);
  fz_var(annotated);
  fz_var(device);
  fz_try(drawContext) {
    const auto matrix = fz_scale(scale, scale);
    if (!base) {
      base = fz_new_pixmap_with_bbox(drawContext, fz_device_rgb(drawContext),
                                     bounds, nullptr, 0);
      fz_clear_pixmap_with_value(drawContext, base, 255);
      fz_irect overlap = fz_empty_irect;
      if (previous) {
        const auto old = fz_pixmap_bbox(drawContext, previous);
        overlap = fz_intersect_irect(old, bounds);
        if (!fz_is_empty_irect(overlap)) {
          const int targetStride = fz_pixmap_stride(drawContext, base);
          const int sourceStride = fz_pixmap_stride(drawContext, previous);
          auto target = fz_pixmap_samples(drawContext, base) +
                        (overlap.y0 - bounds.y0) * targetStride +
                        (overlap.x0 - bounds.x0) * 3;
          auto source = fz_pixmap_samples(drawContext, previous) +
                        (overlap.y0 - old.y0) * sourceStride +
                        (overlap.x0 - old.x0) * 3;
          for (int y = overlap.y0; y < overlap.y1; ++y) {
            std::memcpy(target, source, size_t(overlap.x1 - overlap.x0) * 3);
            target += targetStride;
            source += sourceStride;
          }
        }
      }
      auto draw = [&](fz_irect clip) {
        if (fz_is_empty_irect(clip))
          return;
        drawError = drawContents(drawContext, contents, base, matrix, clip,
                                  m_rasterPool, supportsBands);
        if (!drawError.isEmpty())
          fz_throw(drawContext, FZ_ERROR_GENERIC, "%s", qPrintable(drawError));
      };
      if (fz_is_empty_irect(overlap))
        draw(bounds);
      else {
        draw({bounds.x0, bounds.y0, bounds.x1, overlap.y0});
        draw({bounds.x0, overlap.y1, bounds.x1, bounds.y1});
        draw({bounds.x0, overlap.y0, overlap.x0, overlap.y1});
        draw({overlap.x1, overlap.y0, bounds.x1, overlap.y1});
      }
    }
    if (annotations) {
      annotated = fz_new_pixmap_with_bbox(
          drawContext, fz_device_rgb(drawContext), bounds, nullptr, 0);
      std::memcpy(fz_pixmap_samples(drawContext, annotated),
                  fz_pixmap_samples(drawContext, base),
                  size_t(fz_pixmap_stride(drawContext, base)) *
                      fz_pixmap_height(drawContext, base));
      device = fz_new_draw_device(drawContext, fz_identity, annotated);
      fz_run_display_list(drawContext, annotations, device, matrix,
                          fz_rect_from_irect(bounds), nullptr);
      fz_close_device(drawContext, device);
    }
    auto pixmap = annotated ? annotated : base;
    image = QImage(fz_pixmap_samples(drawContext, pixmap),
                   fz_pixmap_width(drawContext, pixmap),
                   fz_pixmap_height(drawContext, pixmap),
                   fz_pixmap_stride(drawContext, pixmap), QImage::Format_RGB888)
                .copy();
  }
  fz_catch(drawContext) {
    if (message)
      *message = QString::fromUtf8(fz_caught_message(drawContext));
  }
  if (!image.isNull()) {
    QMutexLocker lock(&m_mutex);
    if (generation == m_renderGeneration) {
      const int cost = fz_pixmap_stride(drawContext, base) *
                       fz_pixmap_height(drawContext, base) / 1024;
      m_rasters.insert(pageNumber,
                       new Raster{m_ctx, fz_keep_pixmap(m_ctx, base), scale},
                       qMax(1, cost));
    }
  }
  if (!image.isNull() && (dark || foreground.isValid())) {
    const auto fg = foreground.isValid() ? foreground : QColor("#e4e5e9");
    const auto bg = background.isValid() ? background : QColor("#171a20");
    for (int y = 0; y < image.height(); ++y) {
      auto row = image.scanLine(y);
      for (int x = 0; x < image.width(); ++x) {
        auto pixel = row + x * 3;
        const double t =
            (.2126 * pixel[0] + .7152 * pixel[1] + .0722 * pixel[2]) / 255.;
        pixel[0] = qRound(fg.red() + (bg.red() - fg.red()) * t);
        pixel[1] = qRound(fg.green() + (bg.green() - fg.green()) * t);
        pixel[2] = qRound(fg.blue() + (bg.blue() - fg.blue()) * t);
      }
    }
  }
  fz_drop_device(drawContext, device);
  fz_drop_display_list(drawContext, contents);
  fz_drop_display_list(drawContext, annotations);
  fz_drop_pixmap(drawContext, previous);
  fz_drop_pixmap(drawContext, annotated);
  fz_drop_pixmap(drawContext, base);
  fz_drop_context(drawContext);
  return image;
}
void Backend::startRender() {
  if (!m_doc || m_activePage >= 0 || m_requests.isEmpty())
    return;
  auto it = m_requests.begin();
  for (auto candidate = m_requests.begin(); candidate != m_requests.end();
       ++candidate)
    if (qAbs(candidate.key() - m_page) < qAbs(it.key() - m_page))
      it = candidate;
  const int page = it.key();
  const auto request = it.value();
  const double scale = request.scale;
  const auto region = request.region;
  m_requests.erase(it);
  const auto revision = m_revision;
  m_activePage = page;
  m_activeRequest = request;
  m_activeRevision = revision;
  m_worker.setFuture(QtConcurrent::run([this, page, revision, scale, region] {
    Frame frame;
    frame.region = region;
    frame.scale = scale;
    frame.page = page;
    frame.revision = revision;
    frame.image = renderPage(page, scale, &frame.error, region, &frame.inlineSession);
    return frame;
  }));
  emit busyChanged();
}
QImage Backend::renderSync(double scale) {
  return m_doc ? renderPage(m_page, scale, nullptr) : QImage();
}

fz_stext_page *Backend::textPage(int number) {
  if (auto *cached = m_textPages.object(number))
    return cached->page;
  pdf_page *page = nullptr;
  fz_stext_page *text = nullptr;
  fz_device *device = nullptr;
  const bool ok = attempt([&] {
    page = pdf_load_page(m_ctx, m_doc, number);
    text = fz_new_stext_page(m_ctx, pdf_bound_page(m_ctx, page, FZ_CROP_BOX));
    device = fz_new_stext_device(m_ctx, text, nullptr);
    pdf_run_page_contents(m_ctx, page, device, fz_identity, nullptr);
    fz_close_device(m_ctx, device);
  });
  fz_drop_device(m_ctx, device);
  fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
  if (!ok) {
    fz_drop_stext_page(m_ctx, text);
    return nullptr;
  }
  m_textPages.insert(number, new TextPage{m_ctx, text});
  return text;
}

QVariantList Backend::selectText(int number, QPointF a, QPointF b,
                                 bool wholeWords) {
  QVariantList rectangles;
  if (!m_doc || number < 0 || number >= m_pages)
    return rectangles;
  QMutexLocker lock(&m_mutex);
  auto text = textPage(number);
  char *copy = nullptr;
  QString message;
  m_selectionPage = number;
  m_selection.clear();
  m_selectionText.clear();
  attempt(
      [&] {
        if (!text)
          return;
        auto size = pageSizeAt(number);
        fz_point start = {float(a.x() * size.width()),
                          float(a.y() * size.height())},
                 end = {float(b.x() * size.width()),
                        float(b.y() * size.height())};
        if (wholeWords)
          fz_snap_selection(m_ctx, text, &start, &end, FZ_SELECT_WORDS);
        m_selection.resize(4096);
        int count = fz_highlight_selection(
            m_ctx, text, start, end, m_selection.data(), m_selection.size());
        m_selection.resize(count);
        copy = fz_copy_selection(m_ctx, text, start, end, 0);
        m_selectionText = QString::fromUtf8(copy);
        for (auto q : m_selection) {
          auto r = fz_rect_from_quad(q);
          rectangles.append(QRectF(r.x0 / size.width(), r.y0 / size.height(),
                                   (r.x1 - r.x0) / size.width(),
                                   (r.y1 - r.y0) / size.height()));
        }
      },
      &message);
  fz_free(m_ctx, copy);
  return rectangles;
}
QVariantList Backend::selectWord(int number, QPointF point) {
  auto rectangles = selectText(number, point, point, true);
  for (const auto &value : rectangles)
    if (value.toRectF().adjusted(-.001, -.001, .001, .001).contains(point))
      return rectangles;
  m_selection.clear();
  m_selectionText.clear();
  return {};
}
QVariantList Backend::selectedTextQuads(int page) const {
  QVariantList quads;
  if (page != m_selectionPage)
    return quads;
  const auto size = pageSizeAt(page);
  const auto normalize = [size](fz_point point) {
    return QPointF(point.x / size.width(), point.y / size.height());
  };
  for (const auto &quad : m_selection)
    quads.append(QVariantMap{{"topLeft", normalize(quad.ul)},
                             {"topRight", normalize(quad.ur)},
                             {"bottomLeft", normalize(quad.ll)},
                             {"bottomRight", normalize(quad.lr)}});
  return quads;
}
bool Backend::textSelectionContains(int page, QPointF point) const {
  if (page != m_selectionPage || m_selection.isEmpty() ||
      m_selectionText.trimmed().isEmpty())
    return false;
  const QSizeF size = pageSizeAt(page);
  const fz_point onPage{float(point.x() * size.width()),
                        float(point.y() * size.height())};
  return std::any_of(m_selection.cbegin(), m_selection.cend(),
                     [onPage](fz_quad quad) {
                       return fz_is_point_inside_quad(onPage, quad);
                     });
}
void Backend::clearTextSelection() {
  m_selectionPage = -1;
  m_selection.clear();
  m_selectionText.clear();
}
void Backend::copySelection() {
  QGuiApplication::clipboard()->setText(m_selectionText);
}
void Backend::underlineSelection(const QColor &color) {
  if (m_selection.isEmpty())
    return;
  setPage(m_selectionPage);
  pdf_annot *created = nullptr;
  float rgb[] = {float(color.redF()), float(color.greenF()),
                 float(color.blueF())};
  edit(tr("Underline"), [&](pdf_page *page) {
    created = pdf_create_annot(m_ctx, page, PDF_ANNOT_UNDERLINE);
    pdf_set_annot_quad_points(m_ctx, created, m_selection.size(),
                              m_selection.constData());
    pdf_set_annot_color(m_ctx, created, 3, rgb);
    pdf_set_annot_contents(m_ctx, created,
                           m_selectionText.toUtf8().constData());
    pdf_set_annot_flags(m_ctx, created, PDF_ANNOT_IS_PRINT);
    pdf_update_annot(m_ctx, created);
  });
  pdf_drop_annot(m_ctx, created);
}

QVariantList Backend::searchPage(int number, const QByteArray &query) {
  struct Matches {
    QVariantList values;
    QSizeF size;
    int page;
    fz_stext_page *text;
    QString query;
  };
  auto *text = textPage(number);
  if (!text)
    return {};
  Matches matches{
      {}, pageSizeAt(number), number, text, QString::fromUtf8(query)};
  attempt([&] {
    fz_search_stext_page_cb(
        m_ctx, text, query.constData(),
        [](fz_context *ctx, void *opaque, int count, fz_quad *quads) -> int {
          auto &matches = *static_cast<Matches *>(opaque);
          QVariantList rects, shapes;
          QRectF bounds;
          QStringList words;
          for (int i = 0; i < count; ++i) {
            const auto r = fz_rect_from_quad(quads[i]);
            auto normalize = [&matches](fz_point point) {
              return QPointF(point.x / matches.size.width(),
                             point.y / matches.size.height());
            };
            const QRectF rect(normalize({r.x0, r.y0}), normalize({r.x1, r.y1}));
            rects.append(rect);
            const auto q = quads[i];
            shapes.append(
                QVariant(QVariantList{normalize(q.ul), normalize(q.ur),
                                      normalize(q.lr), normalize(q.ll)}));
            bounds = bounds.united(rect);
            char *copy = fz_copy_rectangle(ctx, matches.text, r, 0);
            words.append(QString::fromUtf8(copy).simplified());
            fz_free(ctx, copy);
          }
          const auto label = words.join(' ').simplified();
          matches.values.append(
              QVariantMap{{"page", matches.page},
                          {"y", bounds.y()},
                          {"x", bounds.x()},
                          {"width", bounds.width()},
                          {"height", bounds.height()},
                          {"rects", rects},
                          {"quads", shapes},
                          {"text", label.isEmpty() ? matches.query : label}});
          return 0;
        },
        &matches);
  });
  return matches.values;
}
QVariantList Backend::searchText(const QString &query, int first, int last) {
  QVariantList results;
  const auto utf8 = query.trimmed().toUtf8();
  if (!m_doc || utf8.isEmpty())
    return results;
  QMutexLocker lock(&m_mutex);
  const int end = last < 0 ? m_pages - 1 : qMin(last, m_pages - 1);
  for (int n = qMax(0, first); n <= end; ++n)
    results.append(searchPage(n, utf8));
  return results;
}
void Backend::searchDocument(const QString &query, int first, int last) {
  cancelSearch();
  m_searchQuery = query.trimmed().toUtf8();
  m_searchPage = qMax(0, first);
  m_searchEnd = qMin(last, m_pages - 1);
  if (!m_doc || m_searchQuery.isEmpty() || m_searchPage > m_searchEnd) {
    emit searchFinished({});
    return;
  }
  m_searchTimer.start(0);
}
void Backend::cancelSearch() {
  m_searchTimer.stop();
  m_searchResults.clear();
}
