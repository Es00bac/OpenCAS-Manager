#include "widgets/TrendChartWidget.h"

#include "Theme.h"

#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <algorithm>

TrendChartWidget::TrendChartWidget(QWidget *parent)
    : QWidget(parent), accent_(QColor(Theme::blue))
{
    setMinimumSize(240, 160);
}

void TrendChartWidget::setTitle(const QString &title)
{
    title_ = title;
    update();
}

void TrendChartWidget::setSeries(const QStringList &labels, const QVector<double> &values, const QColor &accent)
{
    labels_ = labels;
    values_ = values;
    accent_ = accent.isValid() ? accent : QColor(Theme::blue);
    update();
}

int TrendChartWidget::pointCountForTest() const
{
    return values_.size();
}

void TrendChartWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), QColor(Theme::panel));
    painter.setPen(QColor(Theme::line));
    painter.drawRoundedRect(rect().adjusted(0, 0, -1, -1), 7, 7);

    QFont titleFont = font();
    titleFont.setBold(true);
    painter.setFont(titleFont);
    painter.setPen(QColor(Theme::fg));
    painter.drawText(QRectF(12, 8, width() - 24, 22), Qt::AlignLeft | Qt::AlignVCenter, title_);

    const QRectF plot(36, 42, width() - 54, height() - 72);
    painter.setPen(QPen(QColor(Theme::line), 1, Qt::DotLine));
    for (int i = 0; i < 4; ++i) {
        const double y = plot.top() + plot.height() * i / 3.0;
        painter.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
    }
    if (values_.isEmpty()) {
        painter.setPen(QColor(Theme::muted));
        painter.drawText(plot, Qt::AlignCenter, QStringLiteral("No trend data"));
        return;
    }

    const double maxValue = std::max(1.0, *std::max_element(values_.begin(), values_.end()));
    QPolygonF area;
    QPainterPath linePath;
    for (int i = 0; i < values_.size(); ++i) {
        const double x = values_.size() == 1
            ? plot.center().x()
            : plot.left() + plot.width() * i / double(values_.size() - 1);
        const double y = plot.bottom() - plot.height() * qBound(0.0, values_.at(i) / maxValue, 1.0);
        const QPointF point(x, y);
        if (i == 0)
            linePath.moveTo(point);
        else
            linePath.lineTo(point);
        area << point;
    }
    QPolygonF fill = area;
    fill.prepend(QPointF(area.first().x(), plot.bottom()));
    fill.append(QPointF(area.last().x(), plot.bottom()));
    QColor fillColor = accent_;
    fillColor.setAlpha(55);
    painter.setBrush(fillColor);
    painter.setPen(Qt::NoPen);
    painter.drawPolygon(fill);

    painter.setPen(QPen(accent_, 2.4));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(linePath);

    painter.setPen(Qt::NoPen);
    painter.setBrush(accent_.lighter(130));
    for (const QPointF &point : area)
        painter.drawEllipse(point, 3.8, 3.8);

    painter.setPen(QColor(Theme::muted));
    painter.drawText(QRectF(plot.left(), plot.bottom() + 6, plot.width(), 20),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     QStringLiteral("max %1").arg(maxValue, 0, 'g', 4));
}
