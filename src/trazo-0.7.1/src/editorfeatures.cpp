#include "backend.h"
#include "figuregeometry.h"
#include <QFontMetricsF>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineF>
#include <QPainterPath>
#include <QRegularExpression>
#include <cmath>

static void stickyAppearance(fz_context *ctx, pdf_document *doc,
                             pdf_annot *annot) {
  static const char program[] =
      "q 1 .95 .69 rg .72 .53 .12 RG 1.1 w 1 J 1 j 5 2 m 19 2 l 21 2 21 4 21 4 "
      "c 21 16 l 15 22 l 5 22 l 3 22 3 20 3 20 c 3 4 l 3 2 5 2 5 2 c B 1 .88 "
      ".39 rg 15 22 m 15 18 l 15 16 17 16 17 16 c 21 16 l B .57 .43 .13 RG .9 "
      "w 7 12 m 17 12 l S 7 8 m 15 8 l S Q";
  fz_buffer *buffer = nullptr;
  pdf_obj *resources = nullptr;
  fz_var(buffer);
  fz_var(resources);
  fz_try(ctx) {
    buffer = fz_new_buffer_from_copied_data(
        ctx, reinterpret_cast<const unsigned char *>(program),
        sizeof(program) - 1);
    resources = pdf_new_dict(ctx, doc, 0);
    pdf_dict_puts_drop(ctx, pdf_annot_obj(ctx, annot), "TrazoSticky", PDF_TRUE);
    pdf_set_annot_appearance(ctx, annot, "N", nullptr, fz_identity,
                             {0, 0, 24, 24}, resources, buffer);
  }
  fz_always(ctx) {
    pdf_drop_obj(ctx, resources);
    fz_drop_buffer(ctx, buffer);
  }
  fz_catch(ctx) { fz_rethrow(ctx); }
}
static QString idOf(fz_context *ctx, pdf_annot *a) {
  return QString::number(pdf_to_num(ctx, pdf_annot_obj(ctx, a)));
}
static pdf_annot *findAnnot(fz_context *ctx, pdf_page *page,
                            const QString &id) {
  for (auto a = pdf_first_annot(ctx, page); a; a = pdf_next_annot(ctx, a))
    if (idOf(ctx, a) == id)
      return a;
  return nullptr;
}
static QRectF normalizedRect(fz_rect r, QSizeF size) {
  return {r.x0 / size.width(), r.y0 / size.height(),
          (r.x1 - r.x0) / size.width(), (r.y1 - r.y0) / size.height()};
}
static fz_rect pageRect(QRectF r, QSizeF s) {
  return {float(r.x() * s.width()), float(r.y() * s.height()),
          float(r.right() * s.width()), float(r.bottom() * s.height())};
}

static QString highlightMode(fz_context *ctx, pdf_annot *annot) {
  const auto kind = pdf_annot_type(ctx, annot);
  auto object = pdf_annot_obj(ctx, annot);
  if (kind == PDF_ANNOT_INK) {
    if (pdf_to_bool(ctx, pdf_dict_gets(ctx, object, "TrazoHandHighlighter")) ||
        qAbs(pdf_annot_opacity(ctx, annot) - .28) < .001)
      return QStringLiteral("handwritten");
  } else if (kind == PDF_ANNOT_HIGHLIGHT) {
    const auto type = pdf_to_text_string(
        ctx, pdf_dict_gets(ctx, object, "TrazoHighlightType"));
    return type && *type ? QStringLiteral("sioyek") : QStringLiteral("cursor");
  } else if (kind == PDF_ANNOT_UNDERLINE) {
    return QStringLiteral("underline");
  }
  return {};
}

static pdf_obj *highlightSource(fz_context *ctx, pdf_annot *annot) {
  return pdf_dict_gets(ctx, pdf_annot_obj(ctx, annot), "TrazoHighlightText");
}

static bool canEditHighlightComment(fz_context *ctx, pdf_annot *annot) {
  return highlightMode(ctx, annot) == QStringLiteral("cursor") &&
         !(pdf_annot_flags(ctx, annot) &
           (PDF_ANNOT_IS_READ_ONLY | PDF_ANNOT_IS_LOCKED |
            PDF_ANNOT_IS_LOCKED_CONTENTS));
}

static QString highlightComment(fz_context *ctx, pdf_annot *annot) {
  return highlightSource(ctx, annot)
             ? QString::fromUtf8(pdf_annot_contents(ctx, annot))
             : QString();
}

static QString annotationText(fz_context *ctx, pdf_annot *annot) {
  if (auto *source = highlightSource(ctx, annot))
    return QString::fromUtf8(pdf_to_text_string(ctx, source));
  return QString::fromUtf8(pdf_annot_contents(ctx, annot));
}

void Backend::record(HistoryEntry entry) {
  while (m_history.size() > m_index) {
    auto e = m_history.takeLast();
    freeState(e.before);
    freeState(e.after);
    pdf_drop_obj(m_ctx, e.insertedPage);
    pdf_drop_obj(m_ctx, e.pageDictionaryBefore);
    pdf_drop_obj(m_ctx, e.pageDictionaryAfter);
  }
  if (m_savedIndex > m_index)
    m_savedIndex = -1;
  m_history.append(entry);
  ++m_index;
  m_steps = m_history.size();
}
QVariantMap Backend::annotationAt(int number, QPointF point,
                                  bool commentableHighlightOnly) {
  QVariantMap result;
  if (!m_doc || number < 0 || number >= m_pages)
    return result;
  QMutexLocker lock(&m_mutex);
  pdf_page *page = nullptr;
  attempt([&] {
    page = pdf_load_page(m_ctx, m_doc, number);
    auto size = pageSizeAt(number);
    for (auto a = pdf_first_annot(m_ctx, page); a;
         a = pdf_next_annot(m_ctx, a)) {
      auto type = pdf_annot_type(m_ctx, a);
      if (commentableHighlightOnly && !canEditHighlightComment(m_ctx, a))
        continue;
      auto rect = normalizedRect(pdf_bound_annot(m_ctx, a), size);
      if (!rect.adjusted(-.004, -.004, .004, .004).contains(point))
        continue;
      if (pdf_annot_flags(m_ctx, a) &
          (PDF_ANNOT_IS_READ_ONLY | PDF_ANNOT_IS_LOCKED))
        continue;
      if (commentableHighlightOnly) {
        const fz_point onPage{float(point.x() * size.width()),
                              float(point.y() * size.height())};
        bool hit = false;
        const int count = pdf_annot_quad_point_count(m_ctx, a);
        for (int i = 0; i < count && !hit; ++i)
          hit = fz_is_point_inside_quad(onPage, pdf_annot_quad_point(m_ctx, a, i));
        if (count && !hit)
          continue;
      }
      QColor color = Qt::black;
      double fontSize = 15;
      if (type == PDF_ANNOT_FREE_TEXT) {
        const char *font = nullptr;
        float fontSizeValue = 15;
        int n = 0;
        float c[4] = {};
        pdf_annot_default_appearance(m_ctx, a, &font, &fontSizeValue, &n, c);
        fontSize = fontSizeValue;
        if (n == 3)
          color = QColor::fromRgbF(c[0], c[1], c[2]);
        rect = normalizedRect(pdf_annot_rect(m_ctx, a), size);
      }
      result = {{"id", idOf(m_ctx, a)},
                {"page", number},
                {"kind", int(type)},
                {"rect", rect},
                {"text", annotationText(m_ctx, a)},
                {"comment", highlightComment(m_ctx, a)},
                {"commentEditable", canEditHighlightComment(m_ctx, a)},
                {"highlightMode", highlightMode(m_ctx, a)},
                {"highlightType",
                 QString::fromUtf8(pdf_to_text_string(
                     m_ctx, pdf_dict_gets(m_ctx, pdf_annot_obj(m_ctx, a),
                                          "TrazoHighlightType")))},
                {"color", color},
                {"size", fontSize}};
    }
  });
  fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
  return result;
}
QVariantList Backend::annotationList(int kind) {
  return annotations(kind, false);
}
static QRectF highlightMarker(fz_context *ctx, pdf_annot *annot, QSizeF size) {
  const int count = pdf_annot_quad_point_count(ctx, annot);
  for (int i = 0; i < count; ++i) {
    const auto quad = pdf_annot_quad_point(ctx, annot, i);
    const QPointF corners[] = {{quad.ul.x, quad.ul.y}, {quad.ur.x, quad.ur.y},
                               {quad.lr.x, quad.lr.y}, {quad.ll.x, quad.ll.y}};
    const auto start = (corners[0] + corners[3]) / 2;
    const auto end = (corners[1] + corners[2]) / 2;
    const double width = QLineF(start, end).length();
    const double height = QLineF(corners[1], corners[2]).length();
    if (width <= 0 || height <= 0)
      continue;
    const auto center = end + (start - end) * qMin(.5, height / (2 * width));
    double halfSide = 3;
    // Keep the upright square within this quad, even for rotated text.
    for (int edge = 0; edge < 4; ++edge) {
      const auto delta = corners[(edge + 1) % 4] - corners[edge];
      const auto relative = center - corners[edge];
      const double normal = qAbs(delta.x()) + qAbs(delta.y());
      if (normal <= 0) {
        halfSide = 0;
        break;
      }
      const double cross = delta.x() * relative.y() - delta.y() * relative.x();
      halfSide = qMin(halfSide, .75 * qAbs(cross) / normal);
    }
    if (halfSide > 0)
      return {(center.x() - halfSide) / size.width(),
              (center.y() - halfSide) / size.height(),
              2 * halfSide / size.width(), 2 * halfSide / size.height()};
  }
  return {};
}

QVariantList Backend::stickyNotes(int number, bool includeHighlights) {
  QVariantList notes;
  QMutexLocker lock(&m_mutex);
  if (!m_doc || number < 0 || number >= m_pages)
    return notes;
  pdf_page *page = nullptr;
  attempt([&] {
    page = pdf_load_page(m_ctx, m_doc, number);
    for (auto annot = pdf_first_annot(m_ctx, page); annot;
         annot = pdf_next_annot(m_ctx, annot)) {
      const auto flags = pdf_annot_flags(m_ctx, annot);
      if (flags & (PDF_ANNOT_IS_INVISIBLE | PDF_ANNOT_IS_HIDDEN | PDF_ANNOT_IS_NO_VIEW))
        continue;
      const auto kind = pdf_annot_type(m_ctx, annot);
      const bool isHighlight = includeHighlights && kind == PDF_ANNOT_HIGHLIGHT &&
                               highlightMode(m_ctx, annot) == QStringLiteral("cursor");
      if (kind != PDF_ANNOT_TEXT && !isHighlight)
        continue;
      const auto text = isHighlight ? highlightComment(m_ctx, annot)
                                    : QString::fromUtf8(pdf_annot_contents(m_ctx, annot));
      if (text.trimmed().isEmpty())
        continue;
      const auto size = pageSizeAt(number);
      const auto rect = isHighlight ? highlightMarker(m_ctx, annot, size)
                                    : normalizedRect(pdf_bound_annot(m_ctx, annot), size);
      if (isHighlight && rect.isEmpty())
        continue;
      notes.append(QVariantMap{{"id", idOf(m_ctx, annot)},
                               {"text", text},
                               {"rect", rect},
                               {"highlight", isHighlight}});
    }
  });
  fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
  return notes;
}
QVariantList Backend::highlightList() { return annotations(-1, true); }
QVariantList Backend::annotations(int kind, bool highlightsOnly) {
  QVariantList result;
  if (!m_doc)
    return result;
  QMutexLocker lock(&m_mutex);
  for (int n = 0; n < m_pages; ++n) {
    pdf_page *page = nullptr;
    attempt([&] {
      page = pdf_load_page(m_ctx, m_doc, n);
      for (auto a = pdf_first_annot(m_ctx, page); a;
           a = pdf_next_annot(m_ctx, a)) {
        int type = pdf_annot_type(m_ctx, a);
        if (kind >= 0 && type != kind)
          continue;
        const auto mode = highlightMode(m_ctx, a);
        if (highlightsOnly && mode.isEmpty())
          continue;
        QString label = annotationText(m_ctx, a).simplified();
        if (label.isEmpty() &&
            (type == PDF_ANNOT_HIGHLIGHT || type == PDF_ANNOT_UNDERLINE)) {
          if (auto *text = textPage(n)) {
            QStringList lines;
            const int count = pdf_annot_quad_point_count(m_ctx, a);
            for (int i = 0; i < count; ++i) {
              auto quad = pdf_annot_quad_point(m_ctx, a, i);
              char *copy =
                  fz_copy_rectangle(m_ctx, text, fz_rect_from_quad(quad), 0);
              lines.append(QString::fromUtf8(copy).simplified());
              fz_free(m_ctx, copy);
            }
            label = lines.join(' ').simplified();
          }
        }
        auto rect = normalizedRect(pdf_bound_annot(m_ctx, a), pageSizeAt(n));
        result.append(QVariantMap{
            {"page", n},
            {"id", idOf(m_ctx, a)},
            {"kind", type},
            {"y", rect.y()},
            {"rect", rect},
            {"text", label},
            {"comment", highlightComment(m_ctx, a)},
            {"highlightMode", mode},
            {"highlightType",
             QString::fromUtf8(pdf_to_text_string(
                 m_ctx, pdf_dict_gets(m_ctx, pdf_annot_obj(m_ctx, a),
                                      "TrazoHighlightType")))}});
      }
    });
    fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
  }
  return result;
}
void Backend::deleteAnnotation(int number, const QString &id) {
  finishInline();
  setPage(number);
  edit(tr("Delete"), [&](pdf_page *page) {
    if (auto a = findAnnot(m_ctx, page, id))
      pdf_delete_annot(m_ctx, page, a);
  });
}
QVariantList Backend::selectAnnotations(int number, const QVariantList &points,
                                bool rectangular) {
  if (points.size() < 2)
    return {};
  QPainterPath area;
  const auto first = points.first().toPointF();
  if (rectangular) {
    area.addRect(QRectF(first, points.last().toPointF()).normalized());
  } else {
    area.moveTo(first);
    for (const auto &point : points)
      area.lineTo(point.toPointF());
    area.closeSubpath();
  }
  QVariantList selected;
  for (const auto &mark : marks(number)) {
    if ((mark.flags & (PDF_ANNOT_IS_LOCKED | PDF_ANNOT_IS_READ_ONLY)))
      continue;
    bool contained = area.contains(mark.rect);
    if (mark.ink) {
      contained = !mark.paths.isEmpty();
      for (const auto &path : mark.paths)
        for (const auto &point : path)
          contained = contained && area.contains(point);
    }
    if (contained)
      selected.append(QVariantMap{{"id", mark.id}, {"rect", mark.rect}});
  }
  return selected;
}
static void translateInk(fz_context *ctx, pdf_annot *annot, QPointF delta,
                         QSizeF size) {
  QVector<fz_point> points;
  QVector<int> counts;
  for (int i = 0; i < pdf_annot_ink_list_count(ctx, annot); ++i) {
    const int count = pdf_annot_ink_list_stroke_count(ctx, annot, i);
    counts.append(count);
    for (int j = 0; j < count; ++j) {
      auto point = pdf_annot_ink_list_stroke_vertex(ctx, annot, i, j);
      point.x += delta.x() * size.width();
      point.y += delta.y() * size.height();
      points.append(point);
    }
  }
  pdf_set_annot_ink_list(ctx, annot, counts.size(), counts.constData(),
                         points.constData());
}
// Geometry changes must retain custom appearance streams. Asking MuPDF to
// synthesize a Stamp again replaces a drawn figure with its default Draft icon.
static void transformAnnotation(fz_context *ctx, pdf_annot *annot,
                                QRectF rect, QSizeF size) {
  if (pdf_annot_flags(ctx, annot) &
      (PDF_ANNOT_IS_LOCKED | PDF_ANNOT_IS_READ_ONLY))
    return;
  const auto type = pdf_annot_type(ctx, annot);
  const auto old = normalizedRect(type == PDF_ANNOT_FREE_TEXT
                                      ? pdf_annot_rect(ctx, annot)
                                      : pdf_bound_annot(ctx, annot), size);
  const auto delta = rect.topLeft() - old.topLeft();
  if (type == PDF_ANNOT_INK) {
    translateInk(ctx, annot, delta, size);
  } else if (pdf_annot_has_quad_points(ctx, annot)) {
    QVector<fz_quad> quads;
    auto shift = [&](fz_point &point) {
      point.x += delta.x() * size.width();
      point.y += delta.y() * size.height();
    };
    for (int i = 0; i < pdf_annot_quad_point_count(ctx, annot); ++i) {
      auto quad = pdf_annot_quad_point(ctx, annot, i);
      shift(quad.ul); shift(quad.ur); shift(quad.ll); shift(quad.lr);
      quads.append(quad);
    }
    pdf_set_annot_quad_points(ctx, annot, quads.size(), quads.constData());
  } else if (type == PDF_ANNOT_LINE) {
    fz_point a, b;
    pdf_annot_line(ctx, annot, &a, &b);
    a.x += delta.x()*size.width(); a.y += delta.y()*size.height();
    b.x += delta.x()*size.width(); b.y += delta.y()*size.height();
    pdf_set_annot_line(ctx, annot, a, b);
  } else if (pdf_annot_has_vertices(ctx, annot)) {
    QVector<fz_point> vertices;
    for (int i=0; i<pdf_annot_vertex_count(ctx, annot); ++i) {
      auto point=pdf_annot_vertex(ctx, annot, i);
      point.x += delta.x()*size.width();
      point.y += delta.y()*size.height();
      vertices.append(point);
    }
    pdf_set_annot_vertices(ctx, annot, vertices.size(), vertices.constData());
  } else {
    if(type==PDF_ANNOT_FREE_TEXT &&
       (qAbs(rect.width()-old.width())>.00001 || qAbs(rect.height()-old.height())>.00001))
      pdf_dict_puts_drop(ctx,pdf_annot_obj(ctx,annot),"TrazoAutoFit",PDF_FALSE);
    pdf_set_annot_rect(ctx, annot, pageRect(rect, size));
    if ((type == PDF_ANNOT_STAMP || type == PDF_ANNOT_TEXT) &&
        pdf_dict_get(ctx, pdf_annot_obj(ctx, annot), PDF_NAME(AP)))
      pdf_set_annot_resynthesised(ctx, annot);
  }
  pdf_update_annot(ctx, annot);
}
void Backend::moveAnnotations(int number, const QStringList &ids, QPointF delta) {
  if (!m_doc || number < 0 || number >= m_pages || ids.isEmpty() ||
      delta.isNull())
    return;
  finishInline();
  setPage(number);
  const QSet<QString> selected(ids.begin(), ids.end());
  edit(tr("Move annotations"), [&](pdf_page *page) {
    for (auto annot = pdf_first_annot(m_ctx, page); annot;
         annot = pdf_next_annot(m_ctx, annot)) {
      if (!selected.contains(idOf(m_ctx, annot)))
        continue;
      const auto rect = normalizedRect(
          pdf_annot_type(m_ctx, annot) == PDF_ANNOT_FREE_TEXT
              ? pdf_annot_rect(m_ctx, annot) : pdf_bound_annot(m_ctx, annot), m_size);
      transformAnnotation(m_ctx, annot, rect.translated(delta), m_size);
    }
  });
}
void Backend::deleteAnnotations(int number, const QStringList &ids) {
  if (!m_doc || number < 0 || number >= m_pages || ids.isEmpty())
    return;
  finishInline();
  setPage(number);
  const QSet<QString> selected(ids.begin(), ids.end());
  edit(tr("Delete annotations"), [&](pdf_page *page) {
    for (auto annot = pdf_first_annot(m_ctx, page); annot;) {
      auto next = pdf_next_annot(m_ctx, annot);
      if (selected.contains(idOf(m_ctx, annot)) &&
          !(pdf_annot_flags(m_ctx, annot) &
            (PDF_ANNOT_IS_LOCKED | PDF_ANNOT_IS_READ_ONLY)))
        pdf_delete_annot(m_ctx, page, annot);
      annot = next;
    }
  });
}
void Backend::moveAnnotation(int number, const QString &id, QRectF rect) {
  finishInline();
  setPage(number);
  edit(tr("Move annotation"), [&](pdf_page *page) {
    if (auto annot = findAnnot(m_ctx, page, id))
      transformAnnotation(m_ctx, annot, rect, m_size);
  });
}
static QColor pdfColor(fz_context *ctx, int components, const float values[4],
                       QColor fallback) {
  if (components == 1)
    return QColor::fromRgbF(values[0], values[0], values[0]);
  if (components == 3)
    return QColor::fromRgbF(values[0], values[1], values[2]);
  if (components == 4) {
    float rgb[3];
    fz_convert_color(ctx, fz_device_cmyk(ctx), values, fz_device_rgb(ctx),
                     rgb, nullptr, fz_default_color_params);
    return QColor::fromRgbF(rgb[0], rgb[1], rgb[2]);
  }
  return fallback;
}

static void setFreeTextColor(fz_context *ctx, pdf_annot *annot,
                             const QColor &color) {
  char font[256] = {};
  float size = 15;
  int components = 0;
  float values[4] = {};
  pdf_annot_default_appearance_unmapped(ctx, annot, font, sizeof(font),
                                        &size, &components, values);
  const float rgb[] = {float(color.redF()), float(color.greenF()),
                       float(color.blueF())};
  pdf_set_annot_default_appearance(ctx, annot, *font ? font : "Helv", size, 3, rgb);
}

void Backend::recolorFreeText(int number, const QString &id, const QColor &color) {
  if (!m_doc || number < 0 || number >= m_pages || id.isEmpty() || !color.isValid())
    return;
  if (m_textActive && !m_inlineSticky && m_inlinePage == number && m_inlineId == id) {
    recolorInline(color);
    return;
  }
  finishInline();
  setPage(number);
  edit(tr("Change text color"), [&](pdf_page *page) {
    auto annot = findAnnot(m_ctx, page, id);
    if (annot && pdf_annot_type(m_ctx, annot) == PDF_ANNOT_FREE_TEXT &&
        !(pdf_annot_flags(m_ctx, annot) & (PDF_ANNOT_IS_LOCKED | PDF_ANNOT_IS_READ_ONLY)))
      setFreeTextColor(m_ctx, annot, color);
  });
}

void Backend::recolorInline(const QColor &color) {
  if (!m_textActive || m_inlineSticky || !color.isValid() ||
      m_inlineState.value("color").value<QColor>() == color)
    return;
  QMutexLocker lock(&m_mutex);
  QString error;
  pdf_page *page = nullptr;
  const bool ok = attempt([&] {
    if (!m_inlineId.isEmpty()) {
      page = pdf_load_page(m_ctx, m_doc, m_inlinePage);
      if (auto annot = findAnnot(m_ctx, page, m_inlineId)) {
        setFreeTextColor(m_ctx, annot, color);
        pdf_update_page(m_ctx, page);
        m_inlineModified = true;
      }
    }
    m_inlineState["color"] = color;
  }, &error);
  fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
  lock.unlock();
  if (!ok) {
    fail(error);
    return;
  }
  emit inlineChanged();
  emit changed();
}

QVariantMap Backend::beginInline(int number, QPointF point, const QString &id,
                                 bool sticky, const QColor &chosenColor,
                                 double chosenSize) {
  finishInline();
  if (!m_doc)
    return {};
  setPage(number);
  QMutexLocker lock(&m_mutex);
  pdf_page *page = nullptr;
  QString error;
  bool ok = attempt(
      [&] {
        page = pdf_load_page(m_ctx, m_doc, number);
        m_inlineBefore = capturePage(page);
        m_inlinePage = number;
        m_inlineSticky = sticky;
        m_inlineModified = false;
        m_inlineId = id;
        m_inlineOriginal.clear();
        auto a = id.isEmpty() ? nullptr : findAnnot(m_ctx, page, id);
        double size = qBound(2., chosenSize, 144.);
        QRectF rect(point.x(), point.y(), qMin((size * .6 + 8) / m_size.width(), 1 - point.x()),
                    qMin((size * 1.35 + 6) / m_size.height(), 1 - point.y()));
        QColor color = chosenColor.isValid() ? chosenColor : QColor(Qt::black);
        QColor background = Qt::transparent;
        QString fontName = QStringLiteral("Helv");
        int alignment = 0;
        if (a) {
          auto type = pdf_annot_type(m_ctx, a);
          m_inlineSticky = type == PDF_ANNOT_TEXT;
          m_inlineOriginal = QString::fromUtf8(pdf_annot_contents(m_ctx, a));
          rect = normalizedRect(type == PDF_ANNOT_FREE_TEXT
                                    ? pdf_annot_rect(m_ctx, a)
                                    : pdf_bound_annot(m_ctx, a),
                                m_size);
          if (type == PDF_ANNOT_FREE_TEXT) {
            char font[256] = {};
            float s = 15;
            int n = 0;
            float c[4] = {};
            pdf_annot_default_appearance_unmapped(m_ctx, a, font, sizeof(font), &s, &n, c);
            size = s;
            color = pdfColor(m_ctx, n, c, Qt::black);
            if (*font)
              fontName = QString::fromLatin1(font);
            alignment = pdf_annot_quadding(m_ctx, a);
            pdf_annot_color(m_ctx, a, &n, c);
            background = pdfColor(m_ctx, n, c, Qt::transparent);
          }
        }
        m_inlineState = {{"page", number},
                         {"session", ++m_inlineSession},
                         {"id", id},
                         {"existing", a != nullptr},
                         {"font", fontName},
                         {"alignment", alignment},
                         {"background", background},
                         {"rect", rect},
                         {"text", m_inlineOriginal},
                         {"sticky", m_inlineSticky},
                         {"color", color},
                         {"size", size},
                         {"autoFit", !a || pdf_to_bool(m_ctx, pdf_dict_gets(
                             m_ctx, pdf_annot_obj(m_ctx, a), "TrazoAutoFit"))}};
        m_textActive = true;
      },
      &error);
  fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
  if (!ok) {
    freeState(m_inlineBefore);
    fail(error);
    return {};
  }
  const bool hideExistingText = !m_inlineSticky && m_inlineState.value("existing").toBool();
  lock.unlock();
  if (hideExistingText) {
    ++m_revision;
    requestEditedPage(number);
  }
  emit inlineChanged();
  emit changed();
  return m_inlineState;
}
void Backend::updateInline(const QString &text, QRectF rect,
                           const QColor &color, double size, bool autoFit) {
  if (!m_textActive)
    return;
  size = qBound(2., size, 144.);
  QMutexLocker lock(&m_mutex);
  pdf_page *page = nullptr;
  pdf_annot *created = nullptr;
  QString error;
  bool ok = attempt(
      [&] {
        page = pdf_load_page(m_ctx, m_doc, m_inlinePage);
        auto a =
            m_inlineId.isEmpty() ? nullptr : findAnnot(m_ctx, page, m_inlineId);
        if (!a) {
          created = pdf_create_annot(m_ctx, page,
                                     m_inlineSticky ? PDF_ANNOT_TEXT
                                                    : PDF_ANNOT_FREE_TEXT);
          a = created;
          m_inlineId = idOf(m_ctx, a);
          pdf_set_annot_flags(m_ctx, a, PDF_ANNOT_IS_PRINT);
        }
        float rgb[] = {float(color.redF()), float(color.greenF()),
                       float(color.blueF())};
        if (m_inlineSticky) {
          auto origin = m_inlineState.value("rect").toRectF().topLeft();
          pdf_set_annot_rect(m_ctx, a,
                             {float(origin.x() * m_size.width()),
                              float(origin.y() * m_size.height()),
                              float(origin.x() * m_size.width() + 24),
                              float(origin.y() * m_size.height() + 24)});
          pdf_set_annot_icon_name(m_ctx, a, "Note");
          float yellow[] = {1.f, .82f, .22f};
          pdf_set_annot_color(m_ctx, a, 3, yellow);
        } else {
          pdf_set_annot_rect(m_ctx, a,
                             pageRect(rect, pageSizeAt(m_inlinePage)));
          pdf_dict_puts_drop(m_ctx, pdf_annot_obj(m_ctx, a), "TrazoAutoFit",
                             autoFit ? PDF_TRUE : PDF_FALSE);
          if (created)
            pdf_set_annot_border_width(m_ctx, a, 0);
          const auto font = m_inlineState.value("font").toString().toLatin1();
          pdf_set_annot_default_appearance(m_ctx, a, font.constData(), size, 3, rgb);
        }
        auto utf8 = text.toUtf8();
        pdf_set_annot_contents(m_ctx, a, utf8.constData());
        pdf_update_annot(m_ctx, a);
        pdf_update_page(m_ctx, page);
        if (m_inlineSticky)
          stickyAppearance(m_ctx, m_doc, a);
        m_inlineState["id"] = m_inlineId;
        m_inlineState["text"] = text;
        m_inlineState["rect"] = rect;
        m_inlineState["color"] = color;
        m_inlineState["size"] = size;
        m_inlineModified = true;
      },
      &error);
  pdf_drop_annot(m_ctx, created);
  fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
  if (!ok) {
    fail(error);
    return;
  }
  lock.unlock();
  ++m_revision;
  requestEditedPage(m_inlinePage);
  m_renderTimer.start(20);
  emit changed();
}
void Backend::finishInline(bool commit) {
  if (!m_textActive)
    return;
  QMutexLocker lock(&m_mutex);
  pdf_page *page = nullptr;
  QString error;
  bool keep = commit && !m_inlineId.isEmpty() &&
              (!m_inlineState.value("text").toString().isEmpty() ||
               !m_inlineOriginal.isEmpty());
  attempt(
      [&] {
        if (!m_inlineModified) {
          freeState(m_inlineBefore);
        } else if (!keep) {
          restorePage(m_inlinePage, m_inlineBefore);
          freeState(m_inlineBefore);
        } else {
          page = pdf_load_page(m_ctx, m_doc, m_inlinePage);
          if (m_inlineState.value("text").toString().trimmed().isEmpty()) {
            if (auto a = findAnnot(m_ctx, page, m_inlineId))
              pdf_delete_annot(m_ctx, page, a);
          }
          HistoryEntry entry;
          entry.page = m_inlinePage;
          entry.before = m_inlineBefore;
          m_inlineBefore = {};
          entry.after = capturePage(page);
          record(entry);
        }
      },
      &error);
  fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
  const int editedPage = m_inlinePage;
  m_textActive = false;
  m_inlineState.clear();
  m_inlineId.clear();
  lock.unlock();
  emit inlineChanged();
  historyChanged();
  if (editedPage != m_page)
    requestEditedPage(editedPage);
  if (!error.isEmpty())
    fail(error);
}
void Backend::rebuildGeometry() {
  m_pages = pdf_count_pages(m_ctx, m_doc);
  m_sizes.clear();
  for (int i = 0; i < m_pages; ++i) {
    auto page = pdf_load_page(m_ctx, m_doc, i);
    auto r = pdf_bound_page(m_ctx, page, FZ_CROP_BOX);
    m_sizes.append({r.x1 - r.x0, r.y1 - r.y0});
    fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
  }
  m_page = qBound(0, m_page, qMax(0, m_pages - 1));
  m_size = pageSizeAt(m_page);
  clearPageCaches();
  m_requests.clear();
  ++m_geometryRevision;
  emit structureChanged();
}
void Backend::addTemplate(const QString &kind) {
  finishInline();
  if (kind != "blank" && kind != "grid" && kind != "ruled") {
    fail(tr("Unknown page template"));
    return;
  }
  m_worker.waitForFinished();
  QMutexLocker lock(&m_mutex);
  fz_buffer *buffer = nullptr;
  pdf_obj *resources = nullptr, *pageObj = nullptr;
  QString error;
  bool ok = attempt(
      [&] {
        if (!m_doc) {
          m_doc = pdf_create_document(m_ctx);
          m_path.clear();
          m_diskHash.clear();
          m_pages = 0;
          m_page = 0;
        }
        QByteArray content = "q 1 1 1 rg 0 0 595.276 841.89 re f\n";
        if (kind != "blank") {
          content += "0.86 0.89 0.93 RG 0.35 w\n";
          double spacing = kind == "grid" ? 14.173 : 24.;
          for (double y = 24; y < 820; y += spacing)
            content += QByteArray::number(kind == "grid" ? 0 : 28) + " " +
                       QByteArray::number(y) + " m " +
                       QByteArray::number(kind == "grid" ? 595.276 : 567) +
                       " " + QByteArray::number(y) + " l S\n";
          if (kind == "grid")
            for (double x = 0; x < 595; x += spacing)
              content += QByteArray::number(x) + " 0 m " +
                         QByteArray::number(x) + " 841.89 l S\n";
        }
        content += "Q\n";
        buffer = fz_new_buffer_from_copied_data(
            m_ctx, reinterpret_cast<const unsigned char *>(content.constData()),
            content.size());
        resources = pdf_new_dict(m_ctx, m_doc, 0);
        pageObj = pdf_add_page(m_ctx, m_doc, {0, 0, 595.276f, 841.89f}, 0,
                               resources, buffer);
        int at = m_pages ? m_page + 1 : 0;
        pdf_insert_page(m_ctx, m_doc, at, pageObj);
        HistoryEntry entry;
        entry.page = at;
        entry.insertedPage = pdf_keep_obj(m_ctx, pageObj);
        record(entry);
        m_page = at;
        rebuildGeometry();
      },
      &error);
  pdf_drop_obj(m_ctx, pageObj);
  pdf_drop_obj(m_ctx, resources);
  fz_drop_buffer(m_ctx, buffer);
  if (!ok) {
    fail(error);
    return;
  }
  lock.unlock();
  historyChanged();
  emit pageStructureChanged(m_page, 1);
}
void Backend::rotatePage(int degrees) {
  finishInline();
  if (!m_doc)
    return;
  QMutexLocker lock(&m_mutex);
  pdf_page *page = nullptr;
  HistoryEntry entry;
  entry.page = m_page;
  QString error;
  bool ok = attempt([&] {
    page = pdf_load_page(m_ctx, m_doc, m_page);
    entry.pageDictionaryBefore =
        pdf_deep_copy_obj(m_ctx, pdf_resolve_indirect(m_ctx, page->obj));
    int rotation = pdf_dict_get_int(m_ctx, page->obj, PDF_NAME(Rotate));
    pdf_dict_put_int(m_ctx, page->obj, PDF_NAME(Rotate),
                     (rotation + degrees + 360) % 360);
    entry.pageDictionaryAfter =
        pdf_deep_copy_obj(m_ctx, pdf_resolve_indirect(m_ctx, page->obj));
    record(entry);
  });
  fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
  if (!ok) {
    pdf_drop_obj(m_ctx, entry.pageDictionaryBefore);
    pdf_drop_obj(m_ctx, entry.pageDictionaryAfter);
    fail(error);
    return;
  }
  rebuildGeometry();
  lock.unlock();
  historyChanged();
}
void Backend::highlightSelection(const QColor &color, const QString &type) {
  addSelectionHighlight(color, type, {});
}

void Backend::commentSelection(const QColor &color, const QString &comment) {
  if (!comment.trimmed().isEmpty())
    addSelectionHighlight(color, {}, comment);
}

void Backend::addSelectionHighlight(const QColor &color, const QString &type,
                                    const QString &comment) {
  if (m_selection.isEmpty())
    return;
  setPage(m_selectionPage);
  pdf_annot *created = nullptr;
  float rgb[] = {float(color.redF()), float(color.greenF()),
                 float(color.blueF())};
  edit(tr("Highlight"), [&](pdf_page *page) {
    created = pdf_create_annot(m_ctx, page, PDF_ANNOT_HIGHLIGHT);
    pdf_set_annot_quad_points(m_ctx, created, m_selection.size(),
                              m_selection.constData());
    pdf_set_annot_color(m_ctx, created, 3, rgb);
    pdf_set_annot_opacity(m_ctx, created, .3);
    pdf_set_annot_flags(m_ctx, created, PDF_ANNOT_IS_PRINT);
    if (type.isEmpty()) {
      pdf_dict_puts_drop(m_ctx, pdf_annot_obj(m_ctx, created),
                         "TrazoHighlightText",
                         pdf_new_text_string(m_ctx, m_selectionText.toUtf8().constData()));
      pdf_set_annot_contents(m_ctx, created, comment.toUtf8().constData());
    } else {
      pdf_set_annot_contents(m_ctx, created, m_selectionText.toUtf8().constData());
    }
    if (!type.isEmpty())
      pdf_dict_puts_drop(m_ctx, pdf_annot_obj(m_ctx, created),
                         "TrazoHighlightType",
                         pdf_new_text_string(m_ctx, type.toUtf8().constData()));
    pdf_update_annot(m_ctx, created);
  });
  pdf_drop_annot(m_ctx, created);
}

void Backend::setHighlightComment(int number, const QString &id,
                                  const QString &comment) {
  if (!m_doc || number < 0 || number >= m_pages || id.isEmpty())
    return;
  bool editable = false;
  {
    QMutexLocker lock(&m_mutex);
    pdf_page *page = nullptr;
    const bool ok = attempt([&] {
      page = pdf_load_page(m_ctx, m_doc, number);
      auto *annot = findAnnot(m_ctx, page, id);
      editable = annot && canEditHighlightComment(m_ctx, annot) &&
                 highlightComment(m_ctx, annot) != comment;
    });
    fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
    if (!ok || !editable)
      return;
  }
  setPage(number);
  edit(tr("Highlight comment"), [&](pdf_page *page) {
    auto *annot = findAnnot(m_ctx, page, id);
    if (!highlightSource(m_ctx, annot)) {
      pdf_dict_puts_drop(m_ctx, pdf_annot_obj(m_ctx, annot),
                         "TrazoHighlightText",
                         pdf_new_text_string(m_ctx, pdf_annot_contents(m_ctx, annot)));
    }
    pdf_set_annot_contents(m_ctx, annot, comment.toUtf8().constData());
    pdf_update_annot(m_ctx, annot);
  });
}

static void emitPath(QByteArray &content, const QPainterPath &path,
                     double pageHeight) {
  auto number = [](double n) { return QByteArray::number(n, 'f', 4); };
  for (int i = 0; i < path.elementCount(); ++i) {
    auto e = path.elementAt(i);
    auto point = [&](QPainterPath::Element p) {
      return number(p.x) + " " + number(pageHeight - p.y);
    };
    if (e.isMoveTo())
      content += point(e) + " m\n";
    else if (e.isLineTo())
      content += point(e) + " l\n";
    else if (e.type == QPainterPath::CurveToElement &&
             i + 2 < path.elementCount()) {
      content += point(e) + " " + point(path.elementAt(i + 1)) + " " +
                 point(path.elementAt(i + 2)) + " c\n";
      i += 2;
    }
  }
}
void Backend::addFigure(const QString &kind, QPointF a, QPointF b,
                        const QColor &color, double width, int style,
                        bool fill) {
  if (!m_doc)
    return;
  QPointF start(a.x() * m_size.width(), a.y() * m_size.height()),
      end(b.x() * m_size.width(), b.y() * m_size.height());
  auto geometry = Figures::geometry(kind, start, end, width, style, fill);
  auto bounds =
      geometry.fill.boundingRect()
          .united(geometry.stroke.boundingRect())
          .adjusted(-geometry.strokeWidth - 1, -geometry.strokeWidth - 1,
                    geometry.strokeWidth + 1, geometry.strokeWidth + 1);
  if (bounds.width() < .1 || bounds.height() < .1)
    return;
  QColor actual = kind == "whiteout" ? QColor(Qt::white) : color;
  QByteArray rgb = QByteArray::number(actual.redF()) + " " +
                   QByteArray::number(actual.greenF()) + " " +
                   QByteArray::number(actual.blueF());
  QByteArray content = "q\n" + rgb + " rg\n" + rgb + " RG\n1 J 1 j\n";
  if (!geometry.fill.isEmpty()) {
    emitPath(content, geometry.fill, m_size.height());
    content += "f*\n";
  }
  if (!geometry.stroke.isEmpty()) {
    content += QByteArray::number(geometry.strokeWidth) + " w\n";
    emitPath(content, geometry.stroke, m_size.height());
    content += "S\n";
  }
  content += "Q\n";
  pdf_annot *created = nullptr;
  fz_buffer *buffer = nullptr;
  pdf_obj *resources = nullptr;
  edit(tr("Figure"), [&](pdf_page *page) {
    created = pdf_create_annot(m_ctx, page, PDF_ANNOT_STAMP);
    pdf_set_annot_flags(m_ctx, created, PDF_ANNOT_IS_PRINT);
    pdf_set_annot_rect(m_ctx, created,
                       {float(bounds.left()), float(bounds.top()),
                        float(bounds.right()), float(bounds.bottom())});
    auto obj = pdf_annot_obj(m_ctx, created);
    pdf_dict_puts_drop(m_ctx, obj, "TrazoFigure",
                       pdf_new_text_string(m_ctx, kind.toUtf8().constData()));
    buffer = fz_new_buffer_from_copied_data(
        m_ctx, reinterpret_cast<const unsigned char *>(content.constData()),
        content.size());
    resources = pdf_new_dict(m_ctx, m_doc, 0);
    // Appearance coordinates are PDF coordinates; the display paths above use
    // document coordinates, so their Y values are reflected once at export.
    fz_rect bbox = {
        float(bounds.left()), float(m_size.height() - bounds.bottom()),
        float(bounds.right()), float(m_size.height() - bounds.top())};
    pdf_set_annot_appearance(m_ctx, created, "N", nullptr, fz_identity, bbox,
                             resources, buffer);
  });
  pdf_drop_obj(m_ctx, resources);
  fz_drop_buffer(m_ctx, buffer);
  pdf_drop_annot(m_ctx, created);
}

void Backend::embedBookmarks(const QVariantList &bookmarks) {
  finishInline();
  if (!m_doc || bookmarks.isEmpty())
    return;
  QMutexLocker lock(&m_mutex);
  HistoryEntry entry;
  entry.page = -1;
  entry.global = true;
  QString error;
  auto capture = [&] {
    PageState state;
    auto root = pdf_dict_get(m_ctx, pdf_trailer(m_ctx, m_doc), PDF_NAME(Root));
    int rootNum = pdf_to_num(m_ctx, root);
    state.objects[rootNum] =
        pdf_deep_copy_obj(m_ctx, pdf_resolve_indirect(m_ctx, root));
    auto outlines = pdf_dict_get(m_ctx, root, PDF_NAME(Outlines));
    if (outlines) {
      int number = pdf_to_num(m_ctx, outlines);
      if (number)
        state.objects[number] =
            pdf_deep_copy_obj(m_ctx, pdf_resolve_indirect(m_ctx, outlines));
      QSet<int> seen;
      std::function<void(pdf_obj *)> visit = [&](pdf_obj *item) {
        for (; item; item = pdf_dict_get(m_ctx, item, PDF_NAME(Next))) {
          int n = pdf_to_num(m_ctx, item);
          if (!n || seen.contains(n))
            return;
          seen.insert(n);
          state.objects[n] =
              pdf_deep_copy_obj(m_ctx, pdf_resolve_indirect(m_ctx, item));
          visit(pdf_dict_get(m_ctx, item, PDF_NAME(First)));
        }
      };
      visit(pdf_dict_get(m_ctx, outlines, PDF_NAME(First)));
    }
    return state;
  };
  bool ok = attempt(
      [&] {
        entry.before = capture();
        auto root =
            pdf_dict_get(m_ctx, pdf_trailer(m_ctx, m_doc), PDF_NAME(Root));
        auto outlines = pdf_dict_get(m_ctx, root, PDF_NAME(Outlines));
        if (!outlines) {
          auto dict = pdf_new_dict(m_ctx, m_doc, 4);
          pdf_dict_put_name(m_ctx, dict, PDF_NAME(Type), "Outlines");
          auto reference = pdf_add_object(m_ctx, m_doc, dict);
          pdf_dict_put(m_ctx, root, PDF_NAME(Outlines), reference);
          pdf_drop_obj(m_ctx, dict);
          pdf_drop_obj(m_ctx, reference);
          outlines = pdf_dict_get(m_ctx, root, PDF_NAME(Outlines));
        }
        for (const auto &v : bookmarks) {
          auto mark = v.toMap();
          int number = mark.value("page").toInt();
          if (number < 0 || number >= m_pages)
            continue;
          QString key = mark.value("id").toString();
          pdf_obj *node = nullptr;
          for (auto candidate = pdf_dict_get(m_ctx, outlines, PDF_NAME(First));
               candidate;
               candidate = pdf_dict_get(m_ctx, candidate, PDF_NAME(Next)))
            if (QString::fromUtf8(pdf_to_text_string(
                    m_ctx, pdf_dict_gets(m_ctx, candidate,
                                         "TrazoBookmarkId"))) == key &&
                !key.isEmpty()) {
              node = candidate;
              break;
            }
          if (!node) {
            auto dict = pdf_new_dict(m_ctx, m_doc, 6);
            auto reference = pdf_add_object(m_ctx, m_doc, dict);
            pdf_dict_put(m_ctx, dict, PDF_NAME(Parent), outlines);
            auto last = pdf_dict_get(m_ctx, outlines, PDF_NAME(Last));
            if (last) {
              pdf_dict_put(m_ctx, dict, PDF_NAME(Prev), last);
              pdf_dict_put(m_ctx, last, PDF_NAME(Next), reference);
            } else
              pdf_dict_put(m_ctx, outlines, PDF_NAME(First), reference);
            pdf_dict_put(m_ctx, outlines, PDF_NAME(Last), reference);
            pdf_dict_put_int(
                m_ctx, outlines, PDF_NAME(Count),
                pdf_dict_get_int(m_ctx, outlines, PDF_NAME(Count)) + 1);
            pdf_drop_obj(m_ctx, reference);
            pdf_drop_obj(m_ctx, dict);
            node = pdf_dict_get(m_ctx, outlines, PDF_NAME(Last));
          }
          auto text = mark.value("text").toString().toUtf8();
          pdf_dict_put_text_string(m_ctx, node, PDF_NAME(Title),
                                   text.constData());
          pdf_dict_puts_drop(
              m_ctx, node, "TrazoBookmarkId",
              pdf_new_text_string(m_ctx, key.toUtf8().constData()));
          auto page = pdf_load_page(m_ctx, m_doc, number);
          fz_matrix matrix;
          fz_rect box;
          pdf_page_transform(m_ctx, page, &box, &matrix);
          auto point = fz_transform_point(
              {0, float(qMax(0., mark.value("y").toDouble()) *
                        pageSizeAt(number).height())},
              fz_invert_matrix(matrix));
          auto dest = pdf_new_array(m_ctx, m_doc, 5);
          pdf_array_push(m_ctx, dest, page->obj);
          pdf_array_push_name(m_ctx, dest, "XYZ");
          pdf_array_push(m_ctx, dest, PDF_NULL);
          pdf_array_push_real(m_ctx, dest, point.y);
          pdf_array_push(m_ctx, dest, PDF_NULL);
          pdf_dict_put(m_ctx, node, PDF_NAME(Dest), dest);
          pdf_drop_obj(m_ctx, dest);
          fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
        }
        entry.after = capture();
        record(entry);
      },
      &error);
  if (!ok) {
    freeState(entry.before);
    freeState(entry.after);
    fail(error);
    return;
  }
  lock.unlock();
  historyChanged();
  emit structureChanged();
}
