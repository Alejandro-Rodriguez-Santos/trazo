#include "backend.h"
#include <utility>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QPainter>
#include <QPainterPath>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

QString Backend::noteHtml(const QString &markdown) const {
  QStringList paragraphs;
  const QRegularExpression heading("^(#{1,3}) +(.+)$");
  const QRegularExpression bold("\\*\\*(.+?)\\*\\*");
  for (const auto &line : markdown.split('\n')) {
    auto match = heading.match(line);
    QString content =
        (match.hasMatch() ? match.captured(2) : line).toHtmlEscaped();
    content.replace(bold, "<b>\\1</b>");
    if (match.hasMatch()) {
      const auto level = QString::number(match.captured(1).size());
      paragraphs.append("<h" + level + ">" + content + "</h" + level + ">");
    } else if (content.trimmed().isEmpty()) {
      paragraphs.append("<br>");
    } else {
      paragraphs.append("<p>" + content + "</p>");
    }
  }
  return "<html><head><style>p {margin:3px 0} h1 {font-size:150%;margin:8px 0 "
         "4px}"
         "h2 {font-size:125%;margin:7px 0 3px} h3 {font-size:110%;margin:6px 0 "
         "3px}"
         "</style></head><body>" +
         paragraphs.join("") + "</body></html>";
}

static QString statePath() {
  return qEnvironmentVariable("TRAZO_STATE_DIR",
                              QStandardPaths::writableLocation(
                                  QStandardPaths::AppDataLocation)) +
         "/reader.json";
}
void Backend::readReaderData() {
  QFile file(statePath());
  if (file.open(QIODevice::ReadOnly))
    m_readerData =
        QJsonDocument::fromJson(file.readAll()).object().toVariantMap();
}
static QVariantMap loadReaderState() {
  QFile file(statePath());
  return file.open(QIODevice::ReadOnly)
      ? QJsonDocument::fromJson(file.readAll()).object().toVariantMap()
      : QVariantMap{};
}
// Apply only this window's changes to the latest state. A second open window
// must not overwrite reading positions saved by another document.
static QVariantMap mergeReaderState(QVariantMap latest, const QVariantMap &before,
                                    const QVariantMap &after) {
  for (auto it=before.cbegin(); it!=before.cend(); ++it)
    if (!after.contains(it.key())) latest.remove(it.key());
  for (auto it=after.cbegin(); it!=after.cend(); ++it) {
    if (before.contains(it.key()) && before.value(it.key()) == it.value())
      continue;
    if (it.value().metaType().id() == QMetaType::QVariantMap)
      latest[it.key()] = mergeReaderState(latest.value(it.key()).toMap(),
                                          before.value(it.key()).toMap(),
                                          it.value().toMap());
    else
      latest[it.key()] = it.value();
  }
  return latest;
}
QVariantMap Backend::readingPosition(const QString &path) const {
  return loadReaderState().value("positions").toMap().value(path).toMap();
}
void Backend::setReaderData(const QVariantMap &data) {
  QFileInfo info(statePath());
  QDir().mkpath(info.absolutePath());
  QLockFile lock(info.absoluteFilePath()+".lock");
  if (!lock.tryLock(1000)) {
    fail(tr("Could not save reader settings"));
    return;
  }
  const auto merged=mergeReaderState(loadReaderState(),m_readerData,data);
  QSaveFile file(info.absoluteFilePath());
  auto bytes = QJsonDocument(QJsonObject::fromVariantMap(merged)).toJson();
  if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() ||
      !file.commit()) {
    fail(tr("Could not save reader settings"));
    return;
  }
  m_readerData = data;
}
QVariantList Backend::tableOfContents() {
  QVariantList result;
  if (!m_doc)
    return result;
  QMutexLocker lock(&m_mutex);
  fz_outline *outline = nullptr;
  attempt([&] {
    outline = pdf_load_outline(m_ctx, m_doc);
    std::function<void(fz_outline *, int)> visit = [&](fz_outline *item,
                                                       int depth) {
      for (; item; item = item->next) {
        int page = fz_page_number_from_location(
            m_ctx, reinterpret_cast<fz_document *>(m_doc), item->page);
        result.append(QVariantMap{
            {"text", QString::fromUtf8(item->title ? item->title : "")},
            {"page", page},
            {"y", page >= 0 ? item->y / pageSizeAt(page).height() : 0.},
            {"depth", depth}});
        if (item->down)
          visit(item->down, depth + 1);
      }
    };
    visit(outline, 0);
  });
  fz_drop_outline(m_ctx, outline);
  return result;
}
QVariantList Backend::pageLinks(int number) {
  QVariantList result;
  if (!m_doc || number < 0 || number >= m_pages)
    return result;
  QMutexLocker lock(&m_mutex);
  pdf_page *page = nullptr;
  fz_link *links = nullptr;
  attempt([&] {
    page = pdf_load_page(m_ctx, m_doc, number);
    links = pdf_load_links(m_ctx, page);
    auto size = pageSizeAt(number);
    for (auto link = links; link; link = link->next) {
      auto r = link->rect;
      QVariantMap item{
          {"text", QString::fromUtf8(link->uri ? link->uri : "")},
          {"uri", QString::fromUtf8(link->uri ? link->uri : "")},
          {"rect", QRectF(r.x0 / size.width(), r.y0 / size.height(),
                          (r.x1 - r.x0) / size.width(),
                          (r.y1 - r.y0) / size.height())}};
      if (link->uri && !fz_is_external_link(m_ctx, link->uri)) {
        float x = 0, y = 0;
        int destination = pdf_resolve_link(m_ctx, m_doc, link->uri, &x, &y);
        item["page"] = destination;
        item["y"] =
            destination >= 0 ? y / pageSizeAt(destination).height() : 0.;
      }
      result.append(item);
    }
  });
  fz_drop_link(m_ctx, links);
  fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
  return result;
}
QVariantMap Backend::resolveReference(int number, QPointF point) {
  for (const auto &v : pageLinks(number)) {
    auto item = v.toMap();
    if (item.value("rect").toRectF().contains(point))
      return item;
  }
  auto size = pageSizeAt(number);
  auto savedSelection = std::move(m_selection);
  auto savedText = std::move(m_selectionText);
  const auto savedPage = m_selectionPage;
  selectText(number, {qMax(0., point.x() - 55 / size.width()), point.y()},
             {qMin(1., point.x() + 100 / size.width()),
              point.y() + 3 / size.height()});
  const auto text = std::exchange(m_selectionText, std::move(savedText));
  m_selection = std::move(savedSelection);
  m_selectionPage = savedPage;
  auto match =
      QRegularExpression("(?:Fig(?:ure)?\\.?|Table|Eq(?:uation)?\\.?|Section|"
                         "Figura|Tabla|\\[)\\s*[0-9]+(?:\\.[0-9]+)*\\]?",
                         QRegularExpression::CaseInsensitiveOption)
          .match(text);
  if (!match.hasMatch())
    return {};
  auto results = searchText(match.captured());
  QVariantMap fallback;
  const QRegularExpression caption(
      "^" + QRegularExpression::escape(match.captured()) + "(?![0-9])",
      QRegularExpression::CaseInsensitiveOption);
  for (const auto &value : results) {
    auto hit = value.toMap();
    const int destination = hit.value("page").toInt();
    for (const auto &lineValue : pageLines(destination)) {
      const auto line = lineValue.toMap();
      if (caption.match(line.value("text").toString().trimmed()).hasMatch() &&
          qAbs(line.value("rect").toRectF().y() - hit.value("y").toDouble()) <
              .015) {
        hit["heuristic"] = true;
        return hit;
      }
    }
    if (fallback.isEmpty() && destination != number) {
      fallback = hit;
      fallback["heuristic"] = true;
    }
  }
  return fallback;
}
QRectF Backend::previewBounds(int number, double y) {
  if (!m_doc || number < 0 || number >= m_pages)
    return {0, 0, 1, 1};
  const auto size = pageSizeAt(number);
  QRectF caption;
  double closest = .2;
  const QRegularExpression label(
      "^(?:Fig(?:ure)?\\.?|Figura|Table|Tabla) +[0-9]",
      QRegularExpression::CaseInsensitiveOption);
  for (const auto &value : pageLines(number)) {
    const auto line = value.toMap();
    const auto rect = line.value("rect").toRectF();
    const double distance = qAbs(rect.center().y() - y);
    if (distance < closest &&
        label.match(line.value("text").toString().trimmed()).hasMatch()) {
      caption = rect;
      closest = distance;
    }
  }
  if (caption.isEmpty())
    return QRectF(0, qBound(0., y - .25, .4), 1, .6);

  QMutexLocker lock(&m_mutex);
  pdf_page *page = nullptr;
  fz_stext_page *text = nullptr;
  QList<QRectF> graphics;
  attempt([&] {
    page = pdf_load_page(m_ctx, m_doc, number);
    fz_stext_options options{};
    options.flags = FZ_STEXT_PRESERVE_IMAGES | FZ_STEXT_COLLECT_VECTORS;
    text = fz_new_stext_page_from_page(m_ctx, reinterpret_cast<fz_page *>(page),
                                       &options);
    for (auto block = text->first_block; block; block = block->next) {
      if (block->type != FZ_STEXT_BLOCK_IMAGE &&
          block->type != FZ_STEXT_BLOCK_VECTOR)
        continue;
      auto r = block->bbox;
      QRectF rect(r.x0 / size.width(), r.y0 / size.height(),
                  (r.x1 - r.x0) / size.width(), (r.y1 - r.y0) / size.height());
      if (rect.width() > .005 && rect.height() > .005 &&
          rect.width() * rect.height() < .8 &&
          rect.bottom() <= caption.top() + .02 &&
          rect.bottom() > caption.top() - .5)
        graphics.append(rect);
    }
  });
  fz_drop_stext_page(m_ctx, text);
  fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
  QRectF result = caption;
  // Grow from the caption into touching image and vector blocks above it.
  for (int pass = 0; pass < graphics.size(); ++pass) {
    const auto before = result;
    for (const auto &rect : graphics)
      if (result.adjusted(-.07, -.07, .07, .07).intersects(rect))
        result = result.united(rect);
    if (result == before)
      break;
  }
  if (result.height() < .04)
    result = result.united(
        QRectF(caption.x(), qMax(0., caption.y() - .4), caption.width(), .4));
  return result.adjusted(-.025, -.025, .025, .025)
      .intersected(QRectF(0, 0, 1, 1));
}
QUrl Backend::syncTexLocation(int number, QPointF point) {
  if (QStandardPaths::findExecutable("synctex").isEmpty()) {
    fail(tr("SyncTeX is not installed"));
    return {};
  }
  QProcess process;
  auto size = pageSizeAt(number);
  process.start("synctex", {"edit", "-o",
                            QString("%1:%2:%3:%4")
                                .arg(number + 1)
                                .arg(point.x() * size.width())
                                .arg(point.y() * size.height())
                                .arg(m_path)});
  if (!process.waitForFinished(5000)) {
    process.kill();
    fail(tr("SyncTeX timed out"));
    return {};
  }
  auto output = QString::fromUtf8(process.readAllStandardOutput());
  auto file = QRegularExpression("Input:(.*)").match(output);
  auto line = QRegularExpression("Line:([0-9]+)").match(output);
  if (!file.hasMatch()) {
    fail(tr("No SyncTeX source found"));
    return {};
  }
  auto url = QUrl::fromLocalFile(file.captured(1).trimmed());
  if (line.hasMatch())
    url.setFragment("L" + line.captured(1));
  return url;
}

#include <QCoreApplication>
#include <QDesktopServices>
#include <QFileInfo>
#include <QJsonArray>

QImage Backend::previewPage(int page, int width) {
  return previewRegion(page, width, QRectF(0, 0, 1, 1));
}
QImage Backend::previewRegion(int page, int width, QRectF region,
                              int maximumEdge,
                              QTransform *normalizedToImage) {
  QSizeF size;
  {
    QMutexLocker lock(&m_mutex);
    if (!m_doc || page < 0 || page >= m_pages)
      return {};
    size = pageSizeAt(page);
  }
  region = region.intersected(QRectF(0, 0, 1, 1));
  if (region.isEmpty())
    return {};
  const double pageWidth = size.width() * region.width();
  const double pageHeight = size.height() * region.height();
  double scale = qBound(.1, width / pageWidth, 16.);
  if (maximumEdge > 2) {
    // Reserve two pixels for the outward rounding of the raster bounds.
    scale = qMin(scale, (maximumEdge - 2.) / qMax(pageWidth, pageHeight));
  }
  if (normalizedToImage) {
    const double xScale = size.width() * scale;
    const double yScale = size.height() * scale;
    const auto bounds = fz_round_rect({float(region.left() * xScale),
                                       float(region.top() * yScale),
                                       float(region.right() * xScale),
                                       float(region.bottom() * yScale)});
    *normalizedToImage = QTransform(xScale, 0, 0, yScale,
                                    -bounds.x0, -bounds.y0);
  }
  return renderPage(page, scale, nullptr, region);
}
QImage Backend::previewContour(int page, const QPolygonF &contour) {
  if (contour.size() < 3)
    return {};
  const QRectF bounds = contour.boundingRect();
  if (bounds.isEmpty() || !QRectF(0, 0, 1, 1).contains(bounds))
    return {};
  constexpr int maximumEdge = 1200;
  QTransform toImage;
  const auto raster = previewRegion(page, maximumEdge, bounds, maximumEdge,
                                    &toImage);
  if (raster.isNull())
    return {};
  QImage masked(raster.size(), QImage::Format_ARGB32_Premultiplied);
  masked.fill(Qt::transparent);
  QPainterPath path;
  path.addPolygon(toImage.map(contour));
  path.closeSubpath();
  QPainter painter(&masked);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.fillPath(path, Qt::black);
  painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
  painter.drawImage(0, 0, raster);
  painter.end();
  for (int y = 0; y < masked.height(); ++y) {
    const auto *row = reinterpret_cast<const QRgb *>(masked.constScanLine(y));
    for (int x = 0; x < masked.width(); ++x)
      if (qAlpha(row[x]) != 0)
        return masked;
  }
  return {};
}
QVariantList Backend::pageLines(int number) {
  QVariantList result;
  if (!m_doc)
    return result;
  QMutexLocker lock(&m_mutex);
  pdf_page *page = nullptr;
  fz_stext_page *text = nullptr;
  attempt([&] {
    page = pdf_load_page(m_ctx, m_doc, number);
    text = fz_new_stext_page_from_page(m_ctx, reinterpret_cast<fz_page *>(page),
                                       nullptr);
    auto size = pageSizeAt(number);
    for (auto block = text->first_block; block; block = block->next)
      if (block->type == FZ_STEXT_BLOCK_TEXT)
        for (auto line = block->u.t.first_line; line; line = line->next) {
          auto r = line->bbox;
          QString chars;
          for (auto c = line->first_char; c; c = c->next) {
            char32_t value = c->c;
            chars += QString::fromUcs4(&value, 1);
          }
          result.append(QVariantMap{
              {"text", chars},
              {"rect", QRectF(r.x0 / size.width(), r.y0 / size.height(),
                              (r.x1 - r.x0) / size.width(),
                              (r.y1 - r.y0) / size.height())},
              {"page", number}});
        }
  });
  fz_drop_stext_page(m_ctx, text);
  fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
  return result;
}
QRectF Backend::contentBounds(int page) {
  auto lines = pageLines(page);
  QRectF bounds;
  for (const auto &v : lines) {
    auto r = v.toMap().value("rect").toRectF();
    bounds = bounds.isEmpty() ? r : bounds.united(r);
  }
  return bounds.isEmpty() ? QRectF(0, 0, 1, 1)
                          : bounds.adjusted(-.02, -.02, .02, .02)
                                .intersected(QRectF(0, 0, 1, 1));
}
QVariantList Backend::listDirectory(const QString &input) {
  auto directory = QDir(input.isEmpty() ? QDir::homePath() : input);
  QVariantList entries;
  auto parent = directory;
  parent.cdUp();
  entries.append(
      QVariantMap{{"text", QString("..  — %1").arg(parent.absolutePath())},
                  {"path", parent.absolutePath()},
                  {"directory", true}});
  for (const auto &info :
       directory.entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot,
                               QDir::DirsFirst | QDir::Name)) {
    if (!info.isDir() && info.suffix().compare("pdf", Qt::CaseInsensitive) != 0)
      continue;
    entries.append(
        QVariantMap{{"text", info.fileName() + (info.isDir() ? "/" : "")},
                    {"path", info.absoluteFilePath()},
                    {"directory", info.isDir()}});
  }
  return entries;
}
void Backend::newWindow() {
  if (!QProcess::startDetached(QCoreApplication::applicationFilePath(),
                               m_path.isEmpty() ? QStringList{}
                                                : QStringList{"open", m_path}))
    fail(tr("Could not open another window"));
}
QVariantList Backend::windowList() {
  QVariantList result;
  if (QStandardPaths::findExecutable("hyprctl").isEmpty()) {
    fail(tr("Window switching requires Hyprland on this installation"));
    return result;
  }
  QProcess process;
  process.start("hyprctl", {"-j", "clients"});
  if (!process.waitForFinished(2000)) {
    process.kill();
    return result;
  }
  for (const auto &v :
       QJsonDocument::fromJson(process.readAllStandardOutput()).array()) {
    auto obj = v.toObject();
    if (obj.value("class").toString() == "trazo")
      result.append(QVariantMap{{"text", obj.value("title").toString()},
                                {"address", obj.value("address").toString()}});
  }
  return result;
}
void Backend::activateWindow(const QString &address) {
  if (!QRegularExpression("^0x[0-9a-fA-F]+$").match(address).hasMatch())
    return;
  QProcess process;
  process.start("hyprctl", {"dispatch", "focuswindow", "address:" + address});
  if (!process.waitForFinished(2000))
    process.kill();
}
bool Backend::exportReader(const QString &path) {
  QSaveFile file(path);
  auto bytes =
      QJsonDocument(QJsonObject::fromVariantMap([&] {
        QVariantMap portable;
        for (const auto &key : QStringList{"marks", "bookmarks", "portals",
                                           "highlights", "recent"})
          if (m_readerData.contains(key))
            portable[key] = m_readerData[key];
        return portable;
      }()))
          .toJson();
  if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() ||
      !file.commit()) {
    fail(tr("Could not export reader data"));
    return false;
  }
  return true;
}
bool Backend::importReader(const QString &path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    fail(tr("Could not import reader data"));
    return false;
  }
  QJsonParseError error;
  auto doc = QJsonDocument::fromJson(file.readAll(), &error);
  if (error.error != QJsonParseError::NoError || !doc.isObject()) {
    fail(tr("Invalid reader data"));
    return false;
  }
  QVariantMap merged = m_readerData;
  for (const auto &key : QStringList{"marks", "bookmarks", "portals",
                                     "highlights", "recent", "positions"})
    if (doc.object().contains(key))
      merged[key] = doc.object().value(key).toVariant();
  setReaderData(merged);
  return true;
}
static QString positionalCommand(QString command) {
  QRegularExpression rx("[\"']?%([123])[\"']?");
  QString output;
  qsizetype offset = 0;
  auto matches = rx.globalMatch(command);
  while (matches.hasNext()) {
    auto match = matches.next();
    output += command.mid(offset, match.capturedStart() - offset);
    output += QString("\"${%1}\"").arg(match.captured(1));
    offset = match.capturedEnd();
  }
  return output + command.mid(offset);
}
void Backend::executeInTerminal(const QString &command) {
  const auto expanded = positionalCommand(command);
  for (const auto &terminal :
       QStringList{"ghostty", "alacritty", "kitty", "foot"}) {
    auto executable = QStandardPaths::findExecutable(terminal);
    if (executable.isEmpty())
      continue;
    QStringList args{"-e",
                     "sh",
                     "-c",
                     expanded + "; printf '\\n'; exec sh",
                     "trazo",
                     m_path,
                     QFileInfo(m_path).fileName(),
                     m_selectionText};
    if (QProcess::startDetached(executable, args))
      return;
  }
  fail(tr("No supported terminal is available"));
}
void Backend::openSyncTexSource(int page, QPointF point) {
  auto url = syncTexLocation(page, point);
  if (url.isEmpty())
    return;
  auto command = m_readerData.value("inverseSearchCommand").toString();
  if (command.isEmpty()) {
    QDesktopServices::openUrl(url);
    return;
  }
  QString line = url.fragment();
  line.remove('L');
  QStringList args{"-c",    positionalCommand(command),
                   "trazo", url.toLocalFile(),
                   line,    QString()};
  if (!QProcess::startDetached("sh", args))
    fail(tr("Could not launch the source editor"));
}
QVariantMap Backend::forwardSyncTex(const QString &source, int line) {
  QVariantMap result;
  if (QStandardPaths::findExecutable("synctex").isEmpty()) {
    fail(tr("SyncTeX is not installed"));
    return result;
  }
  QProcess process;
  process.start(
      "synctex",
      {"view", "-i", QString("%1:0:%2").arg(line).arg(source), "-o", m_path});
  if (!process.waitForFinished(5000)) {
    process.kill();
    fail(tr("SyncTeX timed out"));
    return result;
  }
  auto output = QString::fromUtf8(process.readAllStandardOutput());
  auto p = QRegularExpression("Page:([0-9]+)").match(output);
  auto y = QRegularExpression("y:([0-9.]+)").match(output);
  if (p.hasMatch()) {
    int number = p.captured(1).toInt() - 1;
    result = {{"page", number},
              {"y", y.hasMatch()
                        ? y.captured(1).toDouble() / pageSizeAt(number).height()
                        : 0.},
              {"path", m_path},
              {"zoom", 1.}};
  } else
    fail(tr("No SyncTeX location found"));
  return result;
}
void Backend::setViewColors(bool dark, const QColor &foreground,
                            const QColor &background) {
  QMutexLocker lock(&m_mutex);
  m_dark = dark;
  m_customForeground = foreground;
  m_customBackground = background;
  ++m_revision;
  m_frames.clear();
  lock.unlock();
  emit changed();
}

QImage Backend::previewExternal(const QString &path, int number, int width) {
  if (path == m_path)
    return previewPage(number, width);
  QMutexLocker lock(&m_mutex);
  pdf_document *doc = nullptr;
  pdf_page *page = nullptr;
  fz_pixmap *pixmap = nullptr;
  QImage image;
  attempt([&] {
    doc = pdf_open_document(m_ctx, path.toUtf8().constData());
    if (pdf_needs_password(m_ctx, doc) || number < 0 ||
        number >= pdf_count_pages(m_ctx, doc))
      return;
    page = pdf_load_page(m_ctx, doc, number);
    auto rect = pdf_bound_page(m_ctx, page, FZ_CROP_BOX);
    double scale = qBound(.25, double(width) / (rect.x1 - rect.x0), 4.);
    pixmap = fz_new_pixmap_from_page(m_ctx, reinterpret_cast<fz_page *>(page),
                                     fz_scale(scale, scale),
                                     fz_device_rgb(m_ctx), 0);
    image =
        QImage(fz_pixmap_samples(m_ctx, pixmap), fz_pixmap_width(m_ctx, pixmap),
               fz_pixmap_height(m_ctx, pixmap), fz_pixmap_stride(m_ctx, pixmap),
               QImage::Format_RGB888)
            .copy();
  });
  fz_drop_pixmap(m_ctx, pixmap);
  fz_drop_page(m_ctx, reinterpret_cast<fz_page *>(page));
  pdf_drop_document(m_ctx, doc);
  return image;
}
