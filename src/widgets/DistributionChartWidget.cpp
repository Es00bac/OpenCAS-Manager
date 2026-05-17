#include "widgets/DistributionChartWidget.h"

#include "Theme.h"

#include <QFontMetrics>
#include <QJsonValue>
#include <QPainter>
#include <QPaintEvent>
#include <algorithm>

namespace {

QVector<QColor> chartPalette()
{
    return {
        QColor(QStringLiteral("#00d4aa")),
        QColor(QStringLiteral("#7c83ff")),
        QColor(QStringLiteral("#ff6b9d")),
        QColor(QStringLiteral("#ffaa00")),
        QColor(QStringLiteral("#58d7ff")),
        QColor(QStringLiteral("#9be564")),
        QColor(QStringLiteral("#d6a7ff")),
        QColor(QStringLiteral("#f28f3b")),
    };
}

double numericValue(const QJsonValue &value)
{
    if (value.isDouble())
        return value.toDouble();
    if (value.isString())
        return value.toString().toDouble();
    return 0.0;
}

} // namespace

DistributionChartWidget::DistributionChartWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(180, 140);
}

void DistributionChartWidget::setTitle(const QString &title)
{
    title_ = title;
    update();
}

void DistributionChartWidget::setDistribution(const QJsonObject &distribution)
{
    entries_.clear();
    total_ = 0.0;

    int index = 0;
    for (auto it = distribution.begin(); it != distribution.end(); ++it) {
        const double value = numericValue(it.value());
        if (value <= 0.0)
            continue;
        entries_.append(Entry{it.key(), value, colorForLabel(it.key(), index)});
        total_ += value;
        ++index;
    }
    std::sort(entries_.begin(), entries_.end(), [](const Entry &a, const Entry &b) {
        if (!qFuzzyCompare(a.value, b.value))
            return a.value > b.value;
        return a.label < b.label;
    });
    update();
}

void DistributionChartWidget::setMode(ChartMode mode)
{
    mode_ = mode;
    update();
}

void DistributionChartWidget::setEmptyText(const QString &text)
{
    emptyText_ = text;
    update();
}

int DistributionChartWidget::barCountForTest() const
{
    return entries_.size();
}

double DistributionChartWidget::totalValueForTest() const
{
    return total_;
}

QString DistributionChartWidget::titleForTest() const
{
    return title_;
}

DistributionChartWidget::ChartMode DistributionChartWidget::modeForTest() const
{
    return mode_;
}

void DistributionChartWidget::paintEvent(QPaintEvent *event)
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

    const QRectF area(12, 38, width() - 24, height() - 50);
    if (entries_.isEmpty() || total_ <= 0.0) {
        painter.setPen(QColor(Theme::muted));
        painter.drawText(area, Qt::AlignCenter, emptyText_);
        return;
    }

    if (mode_ == Donut)
        paintDonut(painter, area);
    else
        paintBars(painter, area);
}

void DistributionChartWidget::paintBars(QPainter &painter, const QRectF &area)
{
    const int visible = qMin(entries_.size(), 7);
    const double rowHeight = qMax(18.0, area.height() / qMax(1, visible));
    const double labelWidth = qMin(110.0, area.width() * 0.38);
    const double valueWidth = 44.0;
    const double barWidth = qMax(24.0, area.width() - labelWidth - valueWidth - 14.0);
    const double maxValue = entries_.isEmpty() ? 1.0 : entries_.first().value;

    QFont labelFont = font();
    labelFont.setPointSize(qMax(8, labelFont.pointSize() - 1));
    painter.setFont(labelFont);
    QFontMetrics fm(labelFont);

    for (int i = 0; i < visible; ++i) {
        const Entry &entry = entries_.at(i);
        const double y = area.top() + i * rowHeight;
        const QRectF labelRect(area.left(), y, labelWidth, rowHeight - 3);
        painter.setPen(QColor(Theme::fg));
        painter.drawText(labelRect, Qt::AlignLeft | Qt::AlignVCenter, elide(entry.label, labelFont, static_cast<int>(labelWidth)));

        const QRectF track(area.left() + labelWidth + 8, y + 4, barWidth, qMax(8.0, rowHeight - 10));
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(Theme::bg));
        painter.drawRoundedRect(track, 4, 4);

        const double ratio = maxValue <= 0.0 ? 0.0 : qBound(0.0, entry.value / maxValue, 1.0);
        QRectF fill = track;
        fill.setWidth(track.width() * ratio);
        QColor color = entry.color;
        color.setAlpha(220);
        painter.setBrush(color);
        painter.drawRoundedRect(fill, 4, 4);

        painter.setPen(QColor(Theme::muted));
        painter.drawText(QRectF(track.right() + 6, y, valueWidth, rowHeight - 3),
                         Qt::AlignRight | Qt::AlignVCenter,
                         QString::number(entry.value, 'g', 4));
    }
}

void DistributionChartWidget::paintDonut(QPainter &painter, const QRectF &area)
{
    const double side = qMin(area.width() * 0.58, area.height());
    const QRectF donutRect(area.left(), area.top() + (area.height() - side) / 2.0, side, side);
    int startAngle = 90 * 16;
    for (const Entry &entry : entries_) {
        const int span = static_cast<int>(-360.0 * 16.0 * (entry.value / total_));
        painter.setPen(QPen(entry.color, qMax(10.0, side * 0.16), Qt::SolidLine, Qt::RoundCap));
        painter.drawArc(donutRect.adjusted(10, 10, -10, -10), startAngle, span);
        startAngle += span;
    }

    painter.setPen(QColor(Theme::fg));
    QFont centerFont = font();
    centerFont.setBold(true);
    centerFont.setPointSize(qMax(12, centerFont.pointSize() + 4));
    painter.setFont(centerFont);
    painter.drawText(donutRect, Qt::AlignCenter, QString::number(total_, 'g', 4));

    QFont legendFont = font();
    legendFont.setPointSize(qMax(8, legendFont.pointSize() - 1));
    painter.setFont(legendFont);
    const double legendLeft = donutRect.right() + 12;
    const double rowHeight = 20;
    const int visible = qMin(entries_.size(), 6);
    for (int i = 0; i < visible; ++i) {
        const Entry &entry = entries_.at(i);
        const double y = area.top() + i * rowHeight + 4;
        painter.setPen(Qt::NoPen);
        painter.setBrush(entry.color);
        painter.drawRoundedRect(QRectF(legendLeft, y + 5, 10, 10), 3, 3);
        painter.setPen(QColor(Theme::fg));
        painter.drawText(QRectF(legendLeft + 16, y, area.right() - legendLeft - 16, rowHeight),
                         Qt::AlignLeft | Qt::AlignVCenter,
                         QStringLiteral("%1  %2").arg(entry.label).arg(entry.value, 0, 'g', 4));
    }
}

QColor DistributionChartWidget::colorForLabel(const QString &label, int index) const
{
    const QString key = label.trimmed().toLower();
    if (key == QStringLiteral("pass") || key == QStringLiteral("ok") || key == QStringLiteral("episode"))
        return QColor(Theme::green);
    if (key == QStringLiteral("warn") || key == QStringLiteral("warning") || key == QStringLiteral("memory"))
        return QColor(Theme::amber);
    if (key == QStringLiteral("fail") || key == QStringLiteral("error"))
        return QColor(Theme::pink);
    if (key == QStringLiteral("skip"))
        return QColor(Theme::muted);
    const QVector<QColor> colors = chartPalette();
    return colors.at(index % colors.size());
}

QString DistributionChartWidget::elide(const QString &text, const QFont &font, int width) const
{
    return QFontMetrics(font).elidedText(text, Qt::ElideRight, width);
}

