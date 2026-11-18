#pragma once
#include "backend.h"
#include <QQuickPaintedItem>

class PdfCanvas : public QQuickPaintedItem {
  Q_OBJECT
  Q_PROPERTY(
      Backend *backend READ backend WRITE setBackend NOTIFY backendChanged)
  Q_PROPERTY(int pageIndex MEMBER m_pageIndex NOTIFY backendChanged)
  Q_PROPERTY(QSizeF pagePixels MEMBER m_pagePixels NOTIFY viewportChanged)
  Q_PROPERTY(QPointF viewOffset MEMBER m_viewOffset NOTIFY viewportChanged)
  Q_PROPERTY(QRectF exclusion MEMBER m_exclusion NOTIFY viewportChanged)
  Q_PROPERTY(int figureStyle MEMBER m_figureStyle NOTIFY toolChanged)
  Q_PROPERTY(bool figureFilled MEMBER m_figureFilled NOTIFY toolChanged)
  Q_PROPERTY(QString tool MEMBER m_tool NOTIFY toolChanged)
  Q_PROPERTY(QColor inkColor MEMBER m_color NOTIFY toolChanged)
  Q_PROPERTY(double penWidth MEMBER m_width NOTIFY toolChanged)
  Q_PROPERTY(bool stylusOnly MEMBER m_stylusOnly NOTIFY toolChanged)
  Q_PROPERTY(bool drawBackground MEMBER m_drawBackground NOTIFY viewportChanged)
public:
  explicit PdfCanvas(QQuickItem *parent = nullptr);
  Backend *backend() const { return m_backend; }
  void setBackend(Backend *backend);
  void paint(QPainter *painter) override;
  Q_INVOKABLE void flush();
  Q_INVOKABLE void cancelStroke();
  Q_INVOKABLE void clearSelection();
  Q_INVOKABLE void cancelQuerySelection();
  Q_INVOKABLE void deleteSelection();
signals:
  void backendChanged();
  void toolChanged();
  void viewportChanged();
  void textSelected();
  void querySelected(const QVariantMap &selection);
  void figureCreated();
  void annotationSelected(const QVariantMap &item);
  void highlightCommentRequested(const QVariantMap &item);
  void inlineRequested(int page, QPointF point, const QString &id, bool sticky);
  void selectionMenuRequested(QPointF position);
  void referenceRequested(int page, QPointF point, bool overview);
  void documentPressed();
  void inkSelected(int count);

protected:
  void mousePressEvent(QMouseEvent *) override;
  void mouseDoubleClickEvent(QMouseEvent *) override;
  void mouseMoveEvent(QMouseEvent *) override;
  void mouseReleaseEvent(QMouseEvent *) override;
  void mouseUngrabEvent() override;
  bool eventFilter(QObject *, QEvent *) override;
  void componentComplete() override;
  void geometryChange(const QRectF &, const QRectF &) override;

private:
  void begin(QPointF pos, bool eraser = false);
  void move(QPointF pos);
  void end();
  void endQuerySelection();
  QPointF normalized(QPointF p) const;
  void render();
  struct Stroke {
    QVector<QPointF> points;
    QColor color;
    double width = 2, opacity = 1;
    quint64 revision = 0;
  };
  QRectF m_exclusion;
  QSizeF m_pagePixels;
  QPointF m_viewOffset;
  double paperWidth() const {
    return m_pagePixels.width() > 0 ? m_pagePixels.width() : width();
  }
  double paperHeight() const {
    return m_pagePixels.height() > 0 ? m_pagePixels.height() : height();
  }
  QPointF onPaper(QPointF n) const {
    return {n.x() * paperWidth() - m_viewOffset.x(),
            n.y() * paperHeight() - m_viewOffset.y()};
  }
  Backend *m_backend = nullptr;
  QString m_tool = "pen";
  QColor m_color = "#000000";
  double m_width = 2;
  bool m_stylusOnly = false, m_drawing = false, m_erasing = false,
       m_tablet = false;
  bool m_drawBackground = true;
  Stroke m_current;
  QList<Stroke> m_pending;
  int m_page = -1, m_pageIndex = 0;
  QPointF m_selectionStart;
  QVariantList m_selectionRects;
  bool m_selecting = false;
  int m_queryPage = -1;
  QRectF m_queryBounds;
  bool m_queryText = false;
  bool isQueryTool() const {
    return m_tool == "query_text" || m_tool == "query_region";
  }
  bool m_figureDrawing = false, m_dragSelected = false;
  int m_figureStyle = 0;
  bool m_figureFilled = false;
  QPointF m_shapeStart, m_shapeEnd, m_shapeAnchor, m_dragStart;
  QVariantMap m_selected;
  QRectF m_dragOriginal;
  bool m_dragMoved = false, m_inkSelecting = false, m_inkDragging = false;
  QVector<QPointF> m_lasso;
  QStringList m_selectedInk;
  QList<Stroke> m_inkStrokes;
  QList<QRectF> m_groupRects;
  QRectF m_inkBounds;
  QPointF m_inkDelta;
  Qt::KeyboardModifiers m_modifiers;
  bool isFigure() const {
    return QStringList{"arrow", "rectangle", "circle"}.contains(m_tool);
  }
};
