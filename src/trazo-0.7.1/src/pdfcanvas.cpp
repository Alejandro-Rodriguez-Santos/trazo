#include "pdfcanvas.h"
#include "figuregeometry.h"
#include <QBuffer>
#include <QCursor>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QQuickWindow>
#include <QTabletEvent>
PdfCanvas::PdfCanvas(QQuickItem *parent) : QQuickPaintedItem(parent) {
  connect(this, &PdfCanvas::viewportChanged, this, [this] {
    render();
    if (m_drawBackground || m_drawing || m_figureDrawing || m_inkSelecting ||
        !m_pending.isEmpty() || !m_selectionRects.isEmpty() ||
        !m_selectedInk.isEmpty() || !m_queryContour.isEmpty())
      update();
  });
  setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton | Qt::MiddleButton);
  setAcceptHoverEvents(true);
  connect(this, &PdfCanvas::toolChanged, this, [this] {
    clearSelection();
    setCursor(QCursor(m_tool == "cursor" || m_tool == "select" ||
                              m_tool == "text" || m_tool == "text_highlight" ||
                              m_tool == "query_text"
                          ? Qt::IBeamCursor
                      : m_tool == "hand" ? Qt::OpenHandCursor
                                         : Qt::CrossCursor));
  });
  connect(this, &PdfCanvas::backendChanged, this, [this] {
    if (m_queryPage != m_pageIndex)
      cancelQuerySelection();
  });
  setAntialiasing(true);
  connect(this, &QQuickItem::windowChanged, this, [this](QQuickWindow *w) {
    if (w)
      w->installEventFilter(this);
  });
}
void PdfCanvas::componentComplete() {
  QQuickPaintedItem::componentComplete();
  if (window())
    window()->installEventFilter(this);
}
void PdfCanvas::setBackend(Backend *b) {
  cancelQuerySelection();
  if (m_backend)
    disconnect(m_backend, nullptr, this, nullptr);
  m_backend = b;
  if (b) {
    connect(b, &Backend::rendered, this, [this](int page) {
      if (page >= 0 && page != m_pageIndex)
        return;
      const bool pending = !m_pending.isEmpty();
      if (m_backend->frame(m_pageIndex).page == m_pageIndex) {
        const auto rev = m_backend->frame(m_pageIndex).revision;
        m_pending.removeIf(
            [rev](const Stroke &s) { return s.revision <= rev; });
      }
      if (m_drawBackground || pending)
        update();
    });
    connect(b, &Backend::changed, this, [this] {
      if (m_page != m_pageIndex || m_backend->frame(m_pageIndex).page < 0) {
        // A new page cannot inherit coordinates or pending strokes.
        if (m_page != m_pageIndex) {
          cancelStroke();
          m_pending.clear();
        }
        m_page = m_pageIndex;
        render();
      }
    });
  }
  emit backendChanged();
  render();
}
void PdfCanvas::render() {
  if (m_backend && width() > 0 && height() > 0 && m_backend->loaded())
    m_backend->requestPage(
        m_pageIndex,
        paperWidth() / m_backend->pageSizeAt(m_pageIndex).width() *
            (window() ? window()->devicePixelRatio() : 1),
        QRectF(m_viewOffset.x() / paperWidth(),
               m_viewOffset.y() / paperHeight(), width() / paperWidth(),
               height() / paperHeight()));
}
void PdfCanvas::geometryChange(const QRectF &n, const QRectF &o) {
  QQuickPaintedItem::geometryChange(n, o);
  if (n.size() != o.size())
    render();
}
QPointF PdfCanvas::normalized(QPointF p) const {
  return {qBound(0., (p.x() + m_viewOffset.x()) / paperWidth(), 1.),
          qBound(0., (p.y() + m_viewOffset.y()) / paperHeight(), 1.)};
}
void PdfCanvas::paint(QPainter *p) {
  p->setRenderHint(QPainter::SmoothPixmapTransform);
  if (m_drawBackground)
    p->fillRect(boundingRect(), Qt::white);
  if (!m_backend)
    return;
  const auto &frame = m_backend->frame(m_pageIndex);
  if (m_drawBackground && frame.page == m_pageIndex && !frame.image.isNull())
    p->drawImage(QRectF(frame.region.x() * paperWidth() - m_viewOffset.x(),
                        frame.region.y() * paperHeight() - m_viewOffset.y(),
                        frame.region.width() * paperWidth(),
                        frame.region.height() * paperHeight()),
                 frame.image);
  p->setRenderHint(QPainter::Antialiasing);
  auto draw = [&](const Stroke &s) {
    if (s.points.isEmpty())
      return;
    QPainterPath path;
    path.moveTo(onPaper(s.points[0]));
    for (int i = 1; i < s.points.size(); ++i)
      path.lineTo(onPaper(s.points[i]));
    p->setOpacity(s.opacity);
    p->setPen(QPen(s.color,
                   s.width * paperWidth() /
                       m_backend->pageSizeAt(m_pageIndex).width(),
                   Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (s.points.size() == 1)
      p->drawPoint(path.currentPosition());
    else
      p->drawPath(path);
    p->setOpacity(1);
  };
  for (const auto &s : m_pending)
    draw(s);
  if (m_drawing)
    draw(m_current);
  if (m_inkDragging) {
    for (auto stroke : m_inkStrokes) {
      for (auto &point : stroke.points)
        point += m_inkDelta;
      draw(stroke);
    }
  }
  if (m_figureDrawing) {
    auto size = m_backend->pageSizeAt(m_pageIndex);
    QPointF a(m_shapeStart.x() * size.width(),
              m_shapeStart.y() * size.height()),
        b(m_shapeEnd.x() * size.width(), m_shapeEnd.y() * size.height());
    auto g =
        Figures::geometry(m_tool, a, b, m_width, m_figureStyle, m_figureFilled);
    p->save();
    p->translate(-m_viewOffset);
    p->scale(paperWidth() / size.width(), paperHeight() / size.height());
    auto color = m_tool == "whiteout" ? QColor(Qt::white) : m_color;
    p->setPen(Qt::NoPen);
    p->setBrush(color);
    p->drawPath(g.fill);
    p->setBrush(Qt::NoBrush);
    p->setPen(
        QPen(color, g.strokeWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p->drawPath(g.stroke);
    p->restore();
  }

  p->setBrush(QColor(50, 120, 240, 20));
  p->setPen(QPen(QColor("#4c8de8"), 1.5, Qt::DashLine));
  if (m_inkSelecting && !m_lasso.isEmpty()) {
    if (m_tool == "box_select") {
      p->drawRect(QRectF(onPaper(m_lasso.first()), onPaper(m_lasso.last()))
                      .normalized());
    } else {
      QPainterPath path;
      path.moveTo(onPaper(m_lasso.first()));
      for (const auto &point : m_lasso)
        path.lineTo(onPaper(point));
      p->drawPath(path);
    }
  }
  if (m_queryContour.size() > 1) {
    QPainterPath path;
    path.moveTo(onPaper(m_queryContour.first()));
    for (qsizetype i = 1; i < m_queryContour.size(); ++i)
      path.lineTo(onPaper(m_queryContour[i]));
    p->drawPath(path);
  }
  if (!m_selectedInk.isEmpty()) {
    const auto rect = m_inkBounds.translated(m_inkDelta);
    p->drawRect(
        QRectF(onPaper(rect.topLeft()), QSizeF(rect.width() * paperWidth(),
                                               rect.height() * paperHeight())));
    if(m_inkDragging) {
      for(auto bounds:m_groupRects) {
        bounds.translate(m_inkDelta);
        p->drawRect(QRectF(onPaper(bounds.topLeft()),
            QSizeF(bounds.width()*paperWidth(),bounds.height()*paperHeight())));
      }
    }
  }
  for (const auto &value : m_selectionRects) {
    auto r = value.toRectF();
    p->fillRect(
        QRectF(onPaper(r.topLeft()),
               QSizeF(r.width() * paperWidth(), r.height() * paperHeight())),
        QColor(50, 120, 240, 70));
  }
}
void PdfCanvas::begin(QPointF p, bool eraser) {
  if (!m_backend || !m_backend->loaded())
    return;
  const auto n = normalized(p);
  if (isQueryTool()) {
    if (eraser)
      return;
    cancelQuerySelection();
    emit documentPressed();
    if (!isQueryTool())
      return;
    m_queryPage = m_pageIndex;
    m_selectionStart = n;
    if (m_tool == "query_text") {
      m_backend->clearTextSelection();
      m_selectionRects.clear();
    } else {
      m_queryContour = QPolygonF{n};
    }
    update();
    return;
  }
  m_backend->setPage(m_pageIndex);
  emit documentPressed();
  if ((m_tool == "lasso" || m_tool == "box_select") && !eraser) {
    if (!m_selectedInk.isEmpty() && m_inkBounds.contains(n)) {
      m_inkDragging = true;
      m_dragStart = n;
      m_inkDelta = {};
    } else {
      m_selectedInk.clear();
      m_lasso = {n};
      m_inkSelecting = true;
      emit inkSelected(0);
    }
    update();
    return;
  }
  m_erasing = eraser || m_tool == "eraser";
  if (m_erasing) {
    m_backend->beginErase(m_pageIndex);
    m_backend->eraseTo(n, 7 * m_backend->pageSizeAt(m_pageIndex).width() /
                              paperWidth());
    return;
  }
  if (m_tool == "cursor") {
    m_selected = m_backend->annotationAt(m_pageIndex, n);
    emit annotationSelected(m_selected);
    if (!m_selected.isEmpty()) {
      m_dragStart = n;
      m_dragOriginal = m_selected.value("rect").toRectF();
      m_dragSelected = true;
      m_dragMoved = false;
      return;
    }
  }
  if (m_tool == "select" || m_tool == "cursor" || m_tool == "text_highlight") {
    m_backend->clearTextSelection();
    m_selectionStart = n;
    m_selecting = true;
    m_selectionRects.clear();
    return;
  }
  if ((m_tool == "text" || m_tool == "sticky") && !eraser) {
    auto hit = m_backend->annotationAt(m_pageIndex, n);
    bool sticky = m_tool == "sticky";
    QString id;
    if (hit.value("kind").toInt() ==
        (sticky ? PDF_ANNOT_TEXT : PDF_ANNOT_FREE_TEXT))
      id = hit.value("id").toString();
    emit inlineRequested(m_pageIndex, n, id, sticky);
    return;
  }
  if (isFigure() && !eraser) {
    m_shapeAnchor = m_shapeStart = m_shapeEnd = n;
    m_figureDrawing = true;
    update();
    return;
  }
  m_current = {};
  m_current.color = m_tool == "whiteout" ? QColor(Qt::white) : m_color;
  m_current.width =
      (m_tool == "highlight" || m_tool == "whiteout") ? m_width * 6 : m_width;
  m_current.opacity = m_tool == "highlight" ? .28 : 1.;
  m_current.points.append(n);
  m_drawing = true;
  update();
}
void PdfCanvas::move(QPointF p) {
  if (!m_backend)
    return;
  auto n = normalized(p);
  if (m_queryPage == m_pageIndex && m_tool == "query_region") {
    constexpr qsizetype maximumPoints = 8192;
    if (QLineF(onPaper(m_queryContour.last()), onPaper(n)).length() >= 1) {
      if (m_queryContour.size() == maximumPoints)
        m_queryContour.last() = n;
      else
        m_queryContour.append(n);
      update();
    }
    return;
  }
  if (m_inkSelecting) {
    m_lasso.append(n);
    update();
    return;
  }
  if (m_inkDragging) {
    m_inkDelta = n - m_dragStart;
    m_inkDelta.setX(qBound(qMin(-m_inkBounds.left(), 1 - m_inkBounds.right()),
                           m_inkDelta.x(),
                           qMax(-m_inkBounds.left(), 1 - m_inkBounds.right())));
    m_inkDelta.setY(qBound(qMin(-m_inkBounds.top(), 1 - m_inkBounds.bottom()),
                           m_inkDelta.y(),
                           qMax(-m_inkBounds.top(), 1 - m_inkBounds.bottom())));
    update();
    return;
  }
  if (m_dragSelected) {
    auto delta = n - m_dragStart;
    if (!m_dragMoved && QLineF(onPaper(n), onPaper(m_dragStart)).length() < 4)
      return;
    m_dragMoved = true;
    delta.setX(qBound(
        qMin(-m_dragOriginal.left(), 1 - m_dragOriginal.right()), delta.x(),
        qMax(-m_dragOriginal.left(), 1 - m_dragOriginal.right())));
    delta.setY(qBound(
        qMin(-m_dragOriginal.top(), 1 - m_dragOriginal.bottom()), delta.y(),
        qMax(-m_dragOriginal.top(), 1 - m_dragOriginal.bottom())));
    auto rect = m_dragOriginal.translated(delta);
    m_selected["rect"] = rect;
    emit annotationSelected(m_selected);
    return;
  }
  if (m_figureDrawing) {
    auto size = m_backend->pageSizeAt(m_pageIndex);
    QPointF a(m_shapeAnchor.x() * size.width(),
              m_shapeAnchor.y() * size.height()),
        b(n.x() * size.width(), n.y() * size.height());
    if ((m_modifiers & Qt::ShiftModifier) || m_tool == "circle")
      b = Figures::constrain(m_tool, a, b);
    auto origin = (m_modifiers & Qt::AltModifier) ? a * 2 - b : a;
    m_shapeStart = {origin.x() / size.width(), origin.y() / size.height()};
    m_shapeEnd = {b.x() / size.width(), b.y() / size.height()};
    update();
    return;
  }
  if (m_queryPage == m_pageIndex && m_tool == "query_text" &&
      QLineF(onPaper(m_selectionStart), onPaper(n)).length() < 2) {
    m_backend->clearTextSelection();
    m_selectionRects.clear();
    update();
    return;
  }
  if (m_selecting || (m_queryPage == m_pageIndex && m_tool == "query_text")) {
    m_selectionRects =
        m_backend->selectText(m_pageIndex, m_selectionStart, n, true);
    update();
    return;
  }
  if (m_erasing) {
    m_backend->eraseTo(n, 7 * m_backend->pageSizeAt(m_pageIndex).width() /
                              paperWidth());
    return;
  }
  if (m_drawing && QLineF(m_current.points.last(), n).length() > .00025) {
    auto old = m_current.points.last();
    m_current.points.append(n);
    QRectF dirty(onPaper(old), onPaper(n));
    double pad = m_current.width * paperWidth() /
                     m_backend->pageSizeAt(m_pageIndex).width() +
                 3;
    update(dirty.normalized().adjusted(-pad, -pad, pad, pad).toAlignedRect());
  }
}
void PdfCanvas::endQuerySelection() {
  if (m_queryPage < 0)
    return;
  QVariantMap selection;
  if (m_backend && m_backend->loaded() && m_queryPage == m_pageIndex) {
    if (m_tool == "query_text") {
      const auto text = m_backend->selectedText();
      const auto quads = m_backend->selectedTextQuads(m_queryPage);
      if (!text.trimmed().isEmpty() && !quads.isEmpty())
        selection = {{"page", m_queryPage}, {"kind", "text"},
                     {"text", text}, {"quads", quads}};
    } else if (m_tool == "query_region") {
      const auto bounds = m_queryContour.boundingRect();
      if (bounds.width() * paperWidth() >= 3 &&
          bounds.height() * paperHeight() >= 3) {
        const auto image = m_backend->previewContour(m_queryPage, m_queryContour);
        QByteArray png;
        QBuffer buffer(&png);
        if (!image.isNull() && buffer.open(QIODevice::WriteOnly) &&
            image.save(&buffer, "PNG")) {
          selection = {{"page", m_queryPage}, {"kind", "region"},
                       {"image", QStringLiteral("data:image/png;base64,") +
                                     QString::fromLatin1(png.toBase64())}};
        }
      }
    }
  }
  cancelQuerySelection();
  if (!selection.isEmpty())
    emit querySelected(selection);
}
void PdfCanvas::end() {
  if (m_queryPage >= 0) {
    endQuerySelection();
    return;
  }
  if (m_inkSelecting) {
    m_inkSelecting = false;
    QVariantList points;
    for (const auto &point : m_lasso)
      points.append(point);
    auto selected =
        m_backend->selectAnnotations(m_pageIndex, points, m_tool == "box_select");
    m_selectedInk.clear();
    m_inkBounds = {};
    for (const auto &value : selected) {
      const auto mark = value.toMap();
      m_selectedInk.append(mark.value("id").toString());
      m_inkBounds = m_inkBounds.united(mark.value("rect").toRectF());
    }
    m_inkStrokes.clear();
    m_groupRects.clear();
    for (const auto &mark : m_backend->marks(m_pageIndex)) {
      if (!m_selectedInk.contains(mark.id))
        continue;
      if(!mark.ink)m_groupRects.append(mark.rect);
      for (const auto &path : mark.paths) {
        Stroke stroke;
        stroke.points = path;
        stroke.color = mark.style.color();
        stroke.width = mark.style.width();
        stroke.opacity = mark.style.opacity();
        m_inkStrokes.append(stroke);
      }
    }
    emit inkSelected(m_selectedInk.size());
  }
  if (m_inkDragging) {
    m_inkDragging = false;
    m_backend->moveAnnotations(m_pageIndex, m_selectedInk, m_inkDelta);
    for (auto &stroke : m_inkStrokes)
      for (auto &point : stroke.points)
        point += m_inkDelta;
    for(auto &bounds:m_groupRects)bounds.translate(m_inkDelta);
    m_inkBounds.translate(m_inkDelta);
    m_inkDelta = {};
  }
  if (m_dragSelected) {
    m_dragSelected = false;
    auto rect = m_selected.value("rect").toRectF();
    if (m_dragMoved)
      m_backend->moveAnnotation(m_pageIndex, m_selected.value("id").toString(),
                                rect);
    else if (m_selected.value("kind").toInt() == PDF_ANNOT_TEXT)
      emit inlineRequested(m_pageIndex, m_dragStart,
                           m_selected.value("id").toString(), true);
  }
  if (m_figureDrawing) {
    m_figureDrawing = false;
    m_backend->addFigure(m_tool, m_shapeStart, m_shapeEnd, m_color, m_width,
                         m_figureStyle, m_figureFilled);
    emit figureCreated();
  }
  if (m_selecting && !m_selectionRects.isEmpty()) {
    if (m_tool == "text_highlight") {
      m_backend->highlightSelection(m_color);
      m_selectionRects.clear();
    } else {
      emit textSelected();
    }
  }
  m_selecting = false;
  if (m_drawing && m_backend) {
    m_current.revision =
        m_backend->addInk(m_current.points, m_current.color, m_current.width,
                          m_current.opacity, m_tool == "highlight");
    m_pending.append(m_current);
  }
  m_drawing = false;
  if (m_erasing && m_backend)
    m_backend->endErase();
  m_erasing = false;
  update();
}
void PdfCanvas::flush() {
  cancelQuerySelection();
  end();
}
void PdfCanvas::cancelQuerySelection() {
  if (m_queryPage < 0)
    return;
  m_queryPage = -1;
  if (m_queryContour.isEmpty()) {
    if (m_backend)
      m_backend->clearTextSelection();
    m_selectionRects.clear();
  }
  m_queryContour.clear();
  setKeepMouseGrab(false);
  update();
}
void PdfCanvas::clearSelection() {
  cancelQuerySelection();
  m_selectedInk.clear();
  m_inkStrokes.clear();
  m_groupRects.clear();
  m_selectionRects.clear();
  m_inkSelecting = m_inkDragging = false;
  update();
}
void PdfCanvas::deleteSelection() {
  if (m_backend)
    m_backend->deleteAnnotations(m_pageIndex, m_selectedInk);
  clearSelection();
}
void PdfCanvas::cancelStroke() {
  cancelQuerySelection();
  m_drawing = false;
  if (m_erasing && m_backend)
    m_backend->endErase();
  m_erasing = false;
  m_figureDrawing = false;
  m_dragSelected = false;
  m_selecting = false;
  update();
}
void PdfCanvas::mousePressEvent(QMouseEvent *e) {
  m_modifiers = e->modifiers();
  if (isQueryTool() && e->button() != Qt::LeftButton) {
    e->accept();
    return;
  }
  if (e->button() == Qt::RightButton || e->button() == Qt::MiddleButton) {
    if (m_backend && m_backend->loaded()) {
      const bool right = e->button() == Qt::RightButton;
      const auto point = normalized(e->position());
      if (right && m_tool == "cursor" && !m_selectionRects.isEmpty() &&
          m_backend->textSelectionContains(m_pageIndex, point))
        emit selectionMenuRequested(e->position());
      else
        emit referenceRequested(m_pageIndex, point, right);
    }
    e->accept();
    return;
  }
  const bool drawing = m_tool == "pen" || m_tool == "highlight" ||
                       m_tool == "eraser" || m_tool == "whiteout" || isFigure();
  if (m_tool == "hand" || (m_stylusOnly && drawing) || m_tablet) {
    emit documentPressed();
    e->ignore();
    return;
  }
  forceActiveFocus();
  setKeepMouseGrab(true);
  begin(e->position());
  e->accept();
}
void PdfCanvas::mouseDoubleClickEvent(QMouseEvent *e) {
  if (e->button() != Qt::LeftButton) {
    mousePressEvent(e);
    return;
  }
  if (e->button() == Qt::LeftButton && m_backend &&
      (m_tool == "cursor" || m_tool == "select" || m_tool == "text_highlight")) {
    auto point = normalized(e->position());
    auto item = m_backend->annotationAt(m_pageIndex, point);
    if (!item.isEmpty() && item.value("kind").toInt() == PDF_ANNOT_FREE_TEXT) {
      m_dragSelected = false;
      emit inlineRequested(m_pageIndex, point, item.value("id").toString(),
                           false);
      e->accept();
      return;
    }
    if (!item.isEmpty()) {
      const auto highlight = m_backend->annotationAt(m_pageIndex, point, true);
      if (!highlight.isEmpty()) {
        m_dragSelected = false;
        m_selecting = false;
        setKeepMouseGrab(false);
        emit highlightCommentRequested(highlight);
        e->accept();
        return;
      }
    }
    auto word = m_backend->selectWord(m_pageIndex, point);
    if (!word.isEmpty()) {
      m_dragSelected = false;
      m_selectionStart = point;
      m_selectionRects = word;
      m_selecting = true;
      update();
      e->accept();
      return;
    }
    if (!item.isEmpty() && (item.value("kind").toInt() == PDF_ANNOT_FREE_TEXT ||
                            item.value("kind").toInt() == PDF_ANNOT_TEXT)) {
      emit inlineRequested(m_pageIndex, point, item.value("id").toString(),
                           item.value("kind").toInt() == PDF_ANNOT_TEXT);
      e->accept();
      return;
    }
  }
  mousePressEvent(e);
}
void PdfCanvas::mouseMoveEvent(QMouseEvent *e) {
  m_modifiers = e->modifiers();
  move(e->position());
  e->accept();
}
void PdfCanvas::mouseReleaseEvent(QMouseEvent *e) {
  if (isQueryTool() && e->button() != Qt::LeftButton) {
    e->accept();
    return;
  }
  move(e->position());
  end();
  setKeepMouseGrab(false);
  e->accept();
}
void PdfCanvas::mouseUngrabEvent() {
  cancelQuerySelection();
  end();
}
bool PdfCanvas::eventFilter(QObject *, QEvent *event) {
  if (!isVisible() || !isEnabled() || !m_backend || !m_backend->loaded())
    return false;
  if (event->type() != QEvent::TabletPress &&
      event->type() != QEvent::TabletMove &&
      event->type() != QEvent::TabletRelease)
    return false;
  auto e = static_cast<QTabletEvent *>(event);
  m_modifiers = e->modifiers();
  auto pos = mapFromScene(e->position());
  if (event->type() == QEvent::TabletPress) {
    if (m_exclusion.contains(e->position()))
      return false;
    for (auto parent = parentItem(); parent; parent = parent->parentItem())
      if (parent->clip() &&
          !parent->contains(parent->mapFromScene(e->position())))
        return false;
    if (!contains(pos) || m_tool == "hand")
      return false;
    m_tablet = true;
    begin(pos, e->pointerType() == QPointingDevice::PointerType::Eraser ||
                   e->buttons().testFlag(Qt::RightButton));
  } else if (!m_tablet)
    return false;
  else if (event->type() == QEvent::TabletMove)
    move(pos);
  else {
    move(pos);
    end();
    m_tablet = false;
  }
  e->accept();
  return true;
}
