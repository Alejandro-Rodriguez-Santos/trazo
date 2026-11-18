#include "trackpadinput.h"
#include <QNativeGestureEvent>
#include <QWheelEvent>
#include <cmath>
#include <functional>
#include <utility>

namespace {
// Polish runs on the GUI thread before scene synchronization in both the
// basic and threaded render loops, including frames with no animations.
class InputFramePump final : public QQuickItem {
public:
  InputFramePump(QObject *owner, QQuickItem *surface,
                 std::function<void()> flush)
      : m_flush(std::move(flush)) {
    setParent(owner);
    setParentItem(surface);
  }

protected:
  void updatePolish() override { m_flush(); }

private:
  std::function<void()> m_flush;
};
} // namespace

void TrackpadInput::setSurface(QQuickItem *surface) {
  delete m_framePump.data();
  m_framePump = nullptr;
  if (m_surface)
    disconnect(m_surface, nullptr, this, nullptr);
  m_surface = surface;
  if (surface) {
    connect(surface, &QQuickItem::windowChanged, this,
            &TrackpadInput::attachWindow);
    attachWindow(surface->window());
    m_framePump = new InputFramePump(this, surface, [this] { flushInput(); });
  } else
    attachWindow(nullptr);
  emit surfaceChanged();
}
void TrackpadInput::attachWindow(QQuickWindow *window) {
  if (m_window)
    m_window->removeEventFilter(this);
  m_window = window;
  if (window)
    window->installEventFilter(this);
}
bool TrackpadInput::contains(QPointF point) const {
  if (!m_surface || !m_surface->isVisible() || !m_surface->isEnabled() ||
      !m_surface->contains(m_surface->mapFromScene(point)))
    return false;
  if (m_excludedItem && m_excludedItem->isVisible() &&
      m_excludedItem->contains(m_excludedItem->mapFromScene(point)))
    return false;
  for (auto parent = m_surface->parentItem(); parent;
       parent = parent->parentItem())
    if (parent->clip() && !parent->contains(parent->mapFromScene(point)))
      return false;
  return true;
}
// Apply high-frequency packets once, immediately before the next scene sync.
// Keep their exact sum/product instead of adding a smoothing delay.
void TrackpadInput::queueScroll(QPointF delta) {
  m_pendingScroll += delta;
  if (m_framePump && !delta.isNull())
    m_framePump->polish();
}
void TrackpadInput::queueZoom(double factor, QPointF point) {
  m_pendingZoom *= factor;
  m_zoomPoint = point;
  if (m_framePump)
    m_framePump->polish();
}
void TrackpadInput::flushZoom() {
  const auto factor = std::exchange(m_pendingZoom, 1.);
  if (factor != 1)
    emit zoomed(factor, m_zoomPoint);
}
void TrackpadInput::flushInput() {
  const auto delta = std::exchange(m_pendingScroll, QPointF());
  if (!delta.isNull())
    emit scrolled(delta, true);
  flushZoom();
}
void TrackpadInput::finishZoom() {
  if (m_nativeZoom || m_wheelZoom) {
    flushZoom();
    const bool native = m_nativeZoom;
    m_nativeZoom = m_wheelZoom = false;
    if (native)
      m_afterZoom.start();
    emit zoomEnded();
  }
}
void TrackpadInput::beginScroll() {
  m_scrollActive = true;
  m_scrollClock.start();
  m_samples = {{0, QPointF()}};
  m_systemMomentum = false;
  emit scrollStarted();
}
void TrackpadInput::sampleScroll(QPointF delta) {
  if (delta.isNull())
    return;
  if (!m_scrollClock.isValid() || m_samples.isEmpty() ||
      (!m_samples.isEmpty() &&
       m_scrollClock.elapsed() - m_samples.last().first > 100))
    beginScroll();
  const auto now = m_scrollClock.elapsed();
  if (!m_samples.isEmpty() &&
      QPointF::dotProduct(delta, m_samples.last().second) < 0)
    m_samples = {{now, QPointF()}};
  m_samples.append({now, delta});
  while (m_samples.size() > 2 && now - m_samples.first().first > 70)
    m_samples.removeFirst();
}
void TrackpadInput::endScroll() {
  // Zero-delta boundary packets can be delivered twice on Wayland. A second
  // end must not emit a zero velocity and cancel the inertia just started.
  if (!std::exchange(m_scrollActive, false))
    return;
  flushInput();
  QPointF velocity;
  if (!m_systemMomentum && m_samples.size() >= 3 && m_scrollClock.isValid() &&
      m_scrollClock.elapsed() - m_samples.last().first < 65) {
    const auto elapsed = m_samples.last().first - m_samples.first().first;
    if (elapsed >= 8) {
      for (int i = 1; i < m_samples.size(); ++i)
        velocity += m_samples[i].second;
      velocity *= 1000. / elapsed;
      velocity.setX(qBound(-5000., velocity.x(), 5000.));
      velocity.setY(qBound(-5000., velocity.y(), 5000.));
    }
  }
  m_samples.clear();
  emit scrollEnded(velocity);
}
bool TrackpadInput::eventFilter(QObject *, QEvent *event) {
  if (!m_enabled || !m_surface)
    return false;
  if (event->type() == QEvent::NativeGesture) {
    auto gesture = static_cast<QNativeGestureEvent *>(event);
    if (gesture->gestureType() == Qt::EndNativeGesture) {
      const bool active = m_nativeZoom || m_panScrolling;
      finishZoom();
      if (m_panScrolling) {
        m_panScrolling = false;
        endScroll();
      }
      return active;
    }
    if (!contains(gesture->position()))
      return false;
    if (gesture->gestureType() == Qt::ZoomNativeGesture) {
      const auto point = m_surface->mapFromScene(gesture->position());
      if (!m_nativeZoom) {
        m_nativeZoom = true;
        m_panScrolling = false;
        m_scrollActive = false;
        m_samples.clear();
        m_pendingScroll = {};
        emit scrollStarted();
        emit zoomStarted(point);
      }
      queueZoom(std::exp(gesture->value() * .3), point);
      event->accept();
      return true;
    }
    if (gesture->gestureType() == Qt::PanNativeGesture) {
      if (!m_nativeZoom &&
          (!m_afterZoom.isValid() || m_afterZoom.elapsed() >= 75)) {
        if (!m_panScrolling) {
          beginScroll();
          m_panScrolling = true;
        }
        sampleScroll(-gesture->delta());
        queueScroll(-gesture->delta());
      }
      event->accept();
      return true;
    }
    return false;
  }
  if (event->type() != QEvent::Wheel)
    return false;
  auto wheel = static_cast<QWheelEvent *>(event);
  // Finish a captured gesture even if its pointer has left the page.
  if (wheel->phase() == Qt::ScrollEnd && (m_scrollActive || m_wheelZoom)) {
    if (m_wheelZoom)
      finishZoom();
    else
      endScroll();
    event->accept();
    return true;
  }
  if (!contains(wheel->position()))
    return false;
  // A pixel packet is a complete two-dimensional displacement. Mixing in
  // angle deltas for a zero component creates spurious vertical movement.
  // Wayland rounds the continuous delta to integer pixels. Some packets
  // therefore have zero pixels and nonzero angles; they are still touchpad
  // packets, never mouse-wheel steps. Qt carries the fraction to the next one.
  const bool precise =
      !wheel->pixelDelta().isNull() || wheel->phase() != Qt::NoScrollPhase ||
      wheel->source() == Qt::MouseEventSynthesizedBySystem ||
      wheel->pointingDevice()->type() == QInputDevice::DeviceType::TouchPad;
  const QPointF delta = precise ? QPointF(wheel->pixelDelta())
                                : QPointF(wheel->angleDelta()) * 1.5;
  if (!m_nativeZoom && wheel->phase() == Qt::ScrollBegin) {
    m_afterZoom.invalidate();
    beginScroll();
  }
  if (m_nativeZoom || (m_afterZoom.isValid() && m_afterZoom.elapsed() < 75)) {
    event->accept();
    return true;
  }
  if (wheel->modifiers().testFlag(Qt::ControlModifier)) {
    const auto point = m_surface->mapFromScene(wheel->position());
    if (!m_wheelZoom) {
      m_wheelZoom = true;
      m_scrollActive = false;
      m_samples.clear();
      m_pendingScroll = {};
      emit scrollStarted();
      emit zoomStarted(point);
    }
    if (!delta.isNull())
      queueZoom(std::exp(delta.y() * (precise ? .002 : .0007)), point);
    if (wheel->phase() == Qt::ScrollEnd || wheel->phase() == Qt::NoScrollPhase)
      finishZoom();
  } else {
    if (m_wheelZoom)
      finishZoom();
    if (precise) {
      if (wheel->phase() == Qt::ScrollMomentum)
        m_systemMomentum = true;
      if (wheel->phase() != Qt::ScrollEnd)
        sampleScroll(-delta);
    } else
      emit scrollStarted();
    if (!delta.isNull()) {
      if (precise)
        queueScroll(-delta);
      else
        emit scrolled(-delta, false);
    }
    if (precise && wheel->phase() == Qt::ScrollEnd)
      endScroll();
  }
  event->accept();
  return true;
}
