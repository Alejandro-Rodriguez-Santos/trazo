#include "pdfraster.h"
#include <QQuickWindow>
#include <QSGSimpleTextureNode>

namespace {
class PageTexture : public QSGSimpleTextureNode {
public:
  ~PageTexture() override { delete texture(); }
  qint64 imageKey = 0;
};
} // namespace
PdfRaster::PdfRaster(QQuickItem *parent) : QQuickItem(parent) {
  setFlag(ItemHasContents, true);
  connect(this, &PdfRaster::viewportChanged, this, [this] {
    receiveFrame();
    update();
  });
}
void PdfRaster::setBackend(Backend *backend) {
  if (m_backend)
    disconnect(m_backend, nullptr, this, nullptr);
  m_backend = backend;
  if (backend) {
    connect(backend, &Backend::rendered, this, [this](int page) {
      if (page < 0 || page == m_pageIndex) {
        receiveFrame();
        update();
      }
    });
    connect(backend, &Backend::opened, this, [this] {
      const bool hadInlineSession = m_frame.inlineSession != 0;
      m_frame = {};
      if (hadInlineSession)
        emit inlineSessionChanged();
      update();
    });
  }
  receiveFrame();
  emit backendChanged();
}
void PdfRaster::receiveFrame() {
  if (!m_backend)
    return;
  const auto &frame = m_backend->frame(m_pageIndex);
  if (frame.page == m_pageIndex) {
    const bool changedSession = m_frame.inlineSession != frame.inlineSession;
    m_frame = frame;
    if (changedSession)
      emit inlineSessionChanged();
  }
}
QSGNode *PdfRaster::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) {
  auto node = static_cast<PageTexture *>(oldNode);
  if (!window() || m_frame.image.isNull() || m_frame.page != m_pageIndex) {
    delete node;
    return nullptr;
  }
  if (!node) {
    node = new PageTexture;
    node->setFiltering(QSGTexture::Linear);
  }
  if (node->imageKey != m_frame.image.cacheKey()) {
    auto texture = window()->createTextureFromImage(
        m_frame.image, QQuickWindow::TextureIsOpaque);
    if (!texture) {
      delete node;
      return nullptr;
    }
    auto previous = node->texture();
    node->setTexture(texture);
    delete previous;
    node->imageKey = m_frame.image.cacheKey();
  }
  const auto region = m_frame.region;
  node->setRect(region.x() * m_pagePixels.width() - m_viewOffset.x(),
                region.y() * m_pagePixels.height() - m_viewOffset.y(),
                region.width() * m_pagePixels.width(),
                region.height() * m_pagePixels.height());
  return node;
}
