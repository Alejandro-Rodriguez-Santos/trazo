#pragma once
#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>

class TrackpadInput : public QObject {
  Q_OBJECT
  Q_PROPERTY(
      QQuickItem *surface READ surface WRITE setSurface NOTIFY surfaceChanged)
  Q_PROPERTY(QQuickItem *excludedItem READ excludedItem WRITE setExcludedItem
                 NOTIFY excludedItemChanged)
  Q_PROPERTY(bool enabled MEMBER m_enabled NOTIFY enabledChanged)
public:
  explicit TrackpadInput(QObject *parent = nullptr) : QObject(parent) {
    connect(this, &TrackpadInput::enabledChanged, this, [this] {
      if (!m_enabled) {
        finishZoom();
        m_samples.clear();
        m_pendingScroll = {};
        m_scrollActive = false;
        m_panScrolling = false;
        emit scrollStarted();
      }
    });
  }
  QQuickItem *surface() const { return m_surface; }
  void setSurface(QQuickItem *surface);
  QQuickItem *excludedItem() const { return m_excludedItem; }
  void setExcludedItem(QQuickItem *item) {
    if (m_excludedItem == item)
      return;
    m_excludedItem = item;
    emit excludedItemChanged();
  }
signals:
  void surfaceChanged();
  void excludedItemChanged();
  void enabledChanged();
  void zoomStarted(QPointF point);
  void zoomed(double factor, QPointF point);
  void zoomEnded();
  void scrolled(QPointF delta, bool precise);
  void scrollStarted();
  void scrollEnded(QPointF velocity);

protected:
  bool eventFilter(QObject *, QEvent *) override;

private:
  void attachWindow(QQuickWindow *window);
  bool contains(QPointF point) const;
  void finishZoom();
  void queueScroll(QPointF delta);
  void queueZoom(double factor, QPointF point);
  void flushInput();
  void flushZoom();
  void beginScroll();
  void sampleScroll(QPointF delta);
  void endScroll();
  QPointer<QQuickItem> m_surface;
  QPointer<QQuickItem> m_excludedItem;
  QPointer<QQuickWindow> m_window;
  QPointer<QQuickItem> m_framePump;
  QPointF m_pendingScroll, m_zoomPoint;
  double m_pendingZoom = 1;
  bool m_enabled = true;
  bool m_nativeZoom = false, m_wheelZoom = false;
  QElapsedTimer m_afterZoom, m_scrollClock;
  QList<QPair<qint64, QPointF>> m_samples;
  bool m_systemMomentum = false, m_panScrolling = false, m_scrollActive = false;
};
