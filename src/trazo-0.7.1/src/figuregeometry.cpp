// Arrow geometry adapted from Omasnap (MIT, copyright 2026 Tobi Lütke).
// See THIRD_PARTY.md and runtime/licenses/Omasnap-MIT.txt.
#include "figuregeometry.h"
#include <QFont>
#include <QFontMetricsF>
#include <QLineF>
#include <algorithm>
#include <array>
#include <cmath>
namespace Figures {
namespace {
constexpr std::array<qreal, 6> kArrowLineWidths{1.5, 3.0, 5.0, 7.0, 11.0, 16.0};
constexpr std::array<qreal, 6> kStandardBodyWidths{5.5,  7.0,  11.5,
                                                   14.5, 19.5, 29.5};
constexpr std::array<qreal, 6> kStandardBackWidths{1.5, 2.5, 3.5,
                                                   4.5, 6.0, 8.5};
constexpr std::array<qreal, 6> kStandardHeadLengths{15.0, 20.0, 31.5,
                                                    38.0, 52.0, 78.5};
constexpr std::array<qreal, 6> kStandardHeadHeights{14.0, 18.5, 29.0,
                                                    36.0, 49.0, 75.0};
constexpr std::array<qreal, 6> kPointyBodyWidths{8.0,  10.0, 16.0,
                                                 20.0, 27.0, 41.0};
constexpr std::array<qreal, 6> kPointyBackWidths{1.5, 1.5, 1.75, 2.0, 2.5, 3.5};
constexpr std::array<qreal, 6> kPointyHeadLengths{15.5, 22.0, 34.5,
                                                  43.0, 59.0, 89.5};
constexpr std::array<qreal, 6> kPointyHeadHeights{15.5, 22.0, 33.0,
                                                  41.5, 56.5, 85.5};
constexpr std::array<qreal, 6> kCurvedHeadSides{9.0,  9.0,  15.0,
                                                19.0, 26.0, 40.0};
constexpr std::array<qreal, 6> kCurvedShaftWidths{3.0, 3.0,  6.0,
                                                  7.5, 11.5, 18.5};
constexpr qreal kStandardShoulderRatio = 0.05;
constexpr qreal kPointyWingBackRatio = 0.22;
constexpr qreal kPointyWingHeightRatio = 0.22;
constexpr qreal kCurveAmount = 0.25;
constexpr qreal kOpenHeadHalfAngle = 3.14159265358979323846 / 4.0;

qreal arrowMetric(qreal lineWidth, const std::array<qreal, 6> &values) {
  const qreal width = std::max<qreal>(0.01, lineWidth);
  if (width <= kArrowLineWidths.front())
    return values.front() * width / kArrowLineWidths.front();
  if (width >= kArrowLineWidths.back())
    return values.back() * width / kArrowLineWidths.back();
  const auto upper =
      std::upper_bound(kArrowLineWidths.begin(), kArrowLineWidths.end(), width);
  const auto high =
      static_cast<std::size_t>(std::distance(kArrowLineWidths.begin(), upper));
  const auto low = high - 1;
  const qreal amount = (width - kArrowLineWidths.at(low)) /
                       (kArrowLineWidths.at(high) - kArrowLineWidths.at(low));
  return (values.at(low) + (values.at(high) - values.at(low)) * amount);
}

struct ArrowGeometry {
  QPainterPath fill;
  QPainterPath stroke;
  qreal strokeWidth = 0.0;
};

QPointF arrowPoint(const QPointF &origin, const QPointF &along,
                   const QPointF &across, qreal x, qreal y) {
  return origin + along * x + across * y;
}

QPointF defaultCurveControl(const FigureSpec &annotation) {
  const QPointF chord = annotation.end - annotation.start;
  return (annotation.start + annotation.end) / 2.0 +
         QPointF(chord.y(), -chord.x()) * kCurveAmount;
}

QPointF curveControl(const FigureSpec &annotation) {
  return annotation.curveControl.value_or(defaultCurveControl(annotation));
}

void addOpenArrowHead(QPainterPath &path, const QPointF &tip,
                      const QPointF &direction, qreal sideLength) {
  const qreal length = QLineF(QPointF(), direction).length();
  if (length < 0.001)
    return;
  const QPointF along = direction / length;
  const QPointF across(-along.y(), along.x());
  const qreal back = sideLength * std::cos(kOpenHeadHalfAngle);
  const qreal side = sideLength * std::sin(kOpenHeadHalfAngle);
  const QPointF root = tip - along * back;
  path.moveTo(root + across * side);
  path.lineTo(tip);
  path.lineTo(root - across * side);
}

ArrowGeometry makeArrowGeometry(const FigureSpec &annotation,
                                qreal displayScale = 1.0) {
  ArrowGeometry geometry;
  const QPointF chord = annotation.end - annotation.start;
  const qreal length = QLineF(QPointF(), chord).length();
  if (length < 1.0)
    return geometry;
  const QPointF along = chord / length;
  const QPointF across(-along.y(), along.x());

  if (annotation.arrowStyle == ArrowStyle::Curved ||
      annotation.arrowStyle == ArrowStyle::Double) {
    const QPointF control = curveControl(annotation);
    geometry.stroke.moveTo(annotation.start);
    geometry.stroke.quadTo(control, annotation.end);
    const qreal headSide = arrowMetric(annotation.size, kCurvedHeadSides);
    const auto tangentOrChord = [&](const QPointF &tangent,
                                    const QPointF &fallback) {
      return QLineF(QPointF(), tangent).length() < 0.001 ? fallback : tangent;
    };
    addOpenArrowHead(geometry.stroke, annotation.end,
                     tangentOrChord(annotation.end - control, chord), headSide);
    if (annotation.arrowStyle == ArrowStyle::Double)
      addOpenArrowHead(geometry.stroke, annotation.start,
                       tangentOrChord(annotation.start - control, -chord),
                       headSide);
    geometry.strokeWidth = arrowMetric(annotation.size, kCurvedShaftWidths);
    return geometry;
  }

  const bool pointy = annotation.arrowStyle == ArrowStyle::Pointy;
  const qreal bodyWidth = arrowMetric(
      annotation.size, pointy ? kPointyBodyWidths : kStandardBodyWidths);
  const qreal naturalBackWidth = arrowMetric(
      annotation.size, pointy ? kPointyBackWidths : kStandardBackWidths);
  // Keep the tail at its 1:1 screen width while zoomed out.
  // The cap keeps an extreme fit from widening it past the body; at and above
  // 1:1 this is exactly the calibrated natural geometry.
  const qreal backWidth = std::min(
      naturalBackWidth / std::clamp(displayScale, qreal(0.0001), qreal(1.0)),
      bodyWidth);
  qreal headLength = arrowMetric(
      annotation.size, pointy ? kPointyHeadLengths : kStandardHeadLengths);
  const qreal headHalfHeight =
      arrowMetric(annotation.size,
                  pointy ? kPointyHeadHeights : kStandardHeadHeights) /
      2.0;
  headLength = std::min(headLength, length * 0.95);
  const qreal outerX = length - headLength;
  const qreal innerX =
      outerX + (pointy ? 0.0 : headLength * kStandardShoulderRatio);
  const qreal wingX =
      pointy ? outerX - headLength * kPointyWingBackRatio : outerX;
  const qreal wingHalfHeight =
      pointy ? headHalfHeight * (1.0 + kPointyWingHeightRatio) : headHalfHeight;
  // Standard gets a same-color rounded outline. Inset its body path so the
  // visible width after that outline matches the calibrated body width.
  const qreal bodyHalf =
      std::max<qreal>(0.0, bodyWidth - (pointy ? 0.0 : backWidth)) / 2.0;
  const qreal backHalf = pointy ? backWidth / 2.0 : 0.0;

  geometry.fill.moveTo(
      arrowPoint(annotation.start, along, across, 0.0, backHalf));
  geometry.fill.lineTo(
      arrowPoint(annotation.start, along, across, innerX, bodyHalf));
  geometry.fill.lineTo(
      arrowPoint(annotation.start, along, across, wingX, wingHalfHeight));
  geometry.fill.lineTo(annotation.end);
  geometry.fill.lineTo(
      arrowPoint(annotation.start, along, across, wingX, -wingHalfHeight));
  geometry.fill.lineTo(
      arrowPoint(annotation.start, along, across, innerX, -bodyHalf));
  geometry.fill.lineTo(
      arrowPoint(annotation.start, along, across, 0.0, -backHalf));
  geometry.fill.closeSubpath();
  if (!pointy) {
    geometry.stroke = geometry.fill;
    geometry.strokeWidth = backWidth;
  }
  return geometry;
}

} // namespace

Geometry geometry(const QString &kind, QPointF start, QPointF end, double width,
                  int style, bool fill) {
  Geometry g;
  QRectF rect = QRectF(start, end).normalized();
  if (kind == "arrow") {
    FigureSpec spec;
    spec.start = start;
    spec.end = end;
    spec.size = width;
    spec.arrowStyle = ArrowStyle(style % 4);
    auto a = makeArrowGeometry(spec);
    g.fill = a.fill;
    g.stroke = a.stroke;
    g.strokeWidth = a.strokeWidth;
  } else if (kind == "line") {
    g.stroke.moveTo(start);
    g.stroke.lineTo(end);
    g.strokeWidth = width;
  } else if (kind == "marker") {
    double radius = qMax(9., width * 5);
    QPainterPath circle;
    circle.addEllipse(start, radius, radius);
    g.fill = circle;
    QFont font("Sans");
    font.setPixelSize(qRound(radius * 1.4));
    QPainterPath number;
    number.addText(0, 0, font, QString::number(qMax(1, style)));
    auto bounds = number.boundingRect();
    number.translate(start.x() - bounds.center().x(),
                     start.y() - bounds.center().y());
    g.fill = g.fill.subtracted(number);
  } else {
    QPainterPath path;
    if (kind == "ellipse" || kind == "circle")
      path.addEllipse(rect);
    else if (kind == "rounded")
      path.addRoundedRect(rect, 8, 8);
    else
      path.addRect(rect);
    if (fill || kind == "whiteout")
      g.fill = path;
    else {
      g.stroke = path;
      g.strokeWidth = width;
    }
  }
  return g;
}
QPointF constrain(const QString &kind, QPointF start, QPointF end) {
  const auto delta = end - start;
  if (kind == "rectangle" || kind == "ellipse" || kind == "circle" || kind == "rounded" ||
      kind == "whiteout") {
    const qreal extent = std::max(std::abs(delta.x()), std::abs(delta.y()));
    if (qFuzzyIsNull(extent))
      return end;
    return start + QPointF(delta.x() < 0 ? -extent : extent,
                           delta.y() < 0 ? -extent : extent);
  }
  if (kind == "arrow" || kind == "line") {
    const qreal length = QLineF(start, end).length();
    if (qFuzzyIsNull(length))
      return end;
    constexpr qreal step = 3.14159265358979323846 / 4.;
    qreal angle = std::round(std::atan2(delta.y(), delta.x()) / step) * step;
    return start + QPointF(std::cos(angle) * length, std::sin(angle) * length);
  }
  return end;
}
} // namespace Figures
