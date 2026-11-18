#pragma once
#include <QColor>
#include <QPainterPath>
#include <QPointF>
#include <optional>
namespace Figures {
enum class ArrowStyle { Standard, Pointy, Curved, Double };
struct FigureSpec {
  QPointF start, end;
  double size = 2;
  ArrowStyle arrowStyle = ArrowStyle::Standard;
  std::optional<QPointF> curveControl;
};
struct Geometry {
  QPainterPath fill, stroke;
  double strokeWidth = 0;
};
Geometry geometry(const QString &kind, QPointF start, QPointF end, double width,
                  int style = 0, bool fill = false);
QPointF constrain(const QString &kind, QPointF start, QPointF end);
} // namespace Figures
