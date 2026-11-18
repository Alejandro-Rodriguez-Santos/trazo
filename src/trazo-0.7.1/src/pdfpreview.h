#pragma once
#include "backend.h"
#include <QQuickImageProvider>
class PdfPreviewProvider : public QQuickImageProvider {
public:
  explicit PdfPreviewProvider(Backend *backend)
      : QQuickImageProvider(QQuickImageProvider::Image,
                            ForceAsynchronousImageLoading),
        m_backend(backend) {}
  QImage requestImage(const QString &id, QSize *size,
                      const QSize &requested) override {
    auto width = requested.width() > 0 ? requested.width() : 800;
    QImage image;
    if (id.startsWith("crop/")) {
      image =
          m_backend->previewRegion(id.section('/', 1, 1).toInt(), width,
                                   QRectF(id.section('/', 2, 2).toDouble(),
                                          id.section('/', 3, 3).toDouble(),
                                          id.section('/', 4, 4).toDouble(),
                                          id.section('/', 5, 5).toDouble()));
    } else
      image =
          id.startsWith("ext/")
              ? m_backend->previewExternal(
                    QString::fromUtf8(
                        QByteArray::fromBase64(id.section('/', 1, 1).toLatin1(),
                                               QByteArray::Base64UrlEncoding)),
                    id.section('/', 2, 2).toInt(), width)
              : m_backend->previewPage(id.section('/', 0, 0).toInt(), width);
    if (size)
      *size = image.size();
    return image;
  }

private:
  Backend *m_backend;
};
