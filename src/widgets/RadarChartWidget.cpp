#include "widgets/RadarChartWidget.h"

#include "Theme.h"

#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>

#include <algorithm>
#include <cmath>

namespace {

constexpr double kPi = 3.14159265358979323846;

QString normalizedLabel(QString value)
{
    return value.trimmed().toLower();
}

} // namespace

RadarChartWidget::RadarChartWidget(QWidget *parent)
    : QWidget(parent), accent_(QColor(Theme::blue))
{
    setMinimumSize(220, 190);
}

void RadarChartWidget::setTitle(const QString &title)
{
    title_ = title;
    update();
}

void RadarChartWidget::setAxes(const QVector<Axis> &axes)
{
    axes_.clear();
    axes_.reserve(axes.size());
    for (const Axis &axis : axes) {
        if (axis.label.trimmed().isEmpty())
            continue;
        axes_.append(Axis{axis.label.trimmed(), clampedValue(axis.value)});
    }
    update();
}

void RadarChartWidget::setAxes(std::initializer_list<Axis> axes)
{
    setAxes(QVector<Axis>(axes.begin(), axes.end()));
}

void RadarChartWidget::setEmptyText(const QString &text)
{
    emptyText_ = text;
    update();
}

void RadarChartWidget::setAccent(const QColor &accent)
{
    accent_ = accent.isValid() ? accent : QColor(Theme::blue);
    update();
}

QString RadarChartWidget::titleForTest() const
{
    return title_;
}

int RadarChartWidget::axisCountForTest() const
{
    return axes_.size();
}

double RadarChartWidget::valueForTest(const QString &label) const
{
    const QString key = normalizedLabel(label);
    for (const Axis &axis : axes_) {
        if (normalizedLabel(axis.label) == key)
            return axis.value;
    }
    return 0.0;
}

void RadarChartWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), QColor(Theme::panel));

    painter.setPen(QColor(Theme::line));
    painter.drawRoundedRect(rect().adjusted(0, 0, -1, -1), 6, 6);

    QFont titleFont = font();
    titleFont.setBold(true);
    painter.setFont(titleFont);
    painter.setPen(QColor(Theme::fg));
    painter.drawText(QRectF(12, 8, width() - 24, 22), Qt::AlignLeft | Qt::AlignVCenter, title_);

    const QRectF plot(18, 40, width() - 36, height() - 56);
    if (axes_.size() < 3) {
        painter.setPen(QColor(Theme::muted));
        painter.drawText(plot, Qt::AlignCenter, emptyText_);
        return;
    }

    const QPointF center = plot.center();
    const double radius = qMax(24.0, qMin(plot.width(), plot.height()) * 0.33);

    painter.setPen(QPen(QColor(Theme::line), 1));
    for (int ring = 1; ring <= 4; ++ring) {
        const double ringRadius = radius * ring / 4.0;
        painter.drawPolygon(QPolygonF(polygonForRadius(center, ringRadius)));
    }

    QFont labelFont = font();
    labelFont.setPointSize(qMax(8, labelFont.pointSize() - 1));
    painter.setFont(labelFont);
    QFontMetrics fm(labelFont);

    for (int i = 0; i < axes_.size(); ++i) {
        const QPointF edge = pointForAxis(center, radius, i);
        painter.setPen(QPen(QColor(Theme::line), 1));
        painter.drawLine(center, edge);

        const QPointF labelPoint = pointForAxis(center, radius + 24.0, i);
        const QSize labelSize = fm.size(Qt::TextSingleLine, axes_.at(i).label);
        QRectF labelRect(labelPoint.x() - labelSize.width() / 2.0,
                         labelPoint.y() - labelSize.height() / 2.0,
                         labelSize.width() + 4.0,
                         labelSize.height());
        labelRect = labelRect.intersected(plot.adjusted(-8, -10, 8, 10));
        painter.setPen(QColor(Theme::muted));
        painter.drawText(labelRect, Qt::AlignCenter, axes_.at(i).label);
    }

    QPolygonF values;
    for (int i = 0; i < axes_.size(); ++i)
        values << pointForAxis(center, radius, i, axes_.at(i).value);

    QColor fill = accent_;
    fill.setAlpha(72);
    painter.setBrush(fill);
    painter.setPen(QPen(accent_, 2.2));
    painter.drawPolygon(values);

    painter.setBrush(accent_.lighter(130));
    painter.setPen(Qt::NoPen);
    for (const QPointF &point : values)
        painter.drawEllipse(point, 3.8, 3.8);
}

QVector<QPointF> RadarChartWidget::polygonForRadius(const QPointF &center, double radius) const
{
    QVector<QPointF> points;
    points.reserve(axes_.size());
    for (int i = 0; i < axes_.size(); ++i)
        points.append(pointForAxis(center, radius, i));
    return points;
}

QPointF RadarChartWidget::pointForAxis(const QPointF &center, double radius, int index, double scale) const
{
    const double angle = -kPi / 2.0 + (2.0 * kPi * index / qMax(1, axes_.size()));
    const double distance = radius * clampedValue(scale);
    return QPointF(center.x() + std::cos(angle) * distance,
                   center.y() + std::sin(angle) * distance);
}

double RadarChartWidget::clampedValue(double value) const
{
    return std::max(0.0, std::min(1.0, value));
}
