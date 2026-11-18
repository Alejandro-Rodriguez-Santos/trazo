#pragma once
#include "backend.h"
#include <QQuickItem>

// The page texture moves with the scene graph. Pen and selection overlays are
// painted separately so scrolling does not copy the PDF into a new texture.
class PdfRaster : public QQuickItem {
  Q_OBJECT
  Q_PROPERTY(
      Backend *backend READ backend WRITE setBackend NOTIFY backendChanged)
  Q_PROPERTY(int pageIndex MEMBER m_pageIndex NOTIFY viewportChanged)
  Q_PROPERTY(QSizeF pagePixels MEMBER m_pagePixels NOTIFY viewportChanged)
  Q_PROPERTY(QPointF viewOffset MEMBER m_viewOffset NOTIFY viewportChanged)
  Q_PROPERTY(quint64 inlineSession READ inlineSession NOTIFY inlineSessionChanged)
public:
  explicit PdfRaster(QQuickItem *parent = nullptr);
  quint64 inlineSession() const { return m_frame.inlineSession; }
  Backend *backend() const { return m_backend; }
  void setBackend(Backend *backend);
signals:
  void backendChanged();
  void inlineSessionChanged();
  void viewportChanged();

protected:
  QSGNode *updatePaintNode(QSGNode *node, UpdatePaintNodeData *) override;

private:
  void receiveFrame();
  Backend *m_backend = nullptr;
  int m_pageIndex = 0;
  QSizeF m_pagePixels;
  QPointF m_viewOffset;
  Frame m_frame;
};
