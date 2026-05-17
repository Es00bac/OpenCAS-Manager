#include "widgets/MetricCardWidget.h"

#include "Theme.h"

#include <QPainter>
#include <QPaintEvent>

MetricCardWidget::MetricCardWidget(QWidget *parent)
    : QWidget(parent), accent_(QColor(Theme::green))
{
    setMinimumSize(150, 92);
}

void MetricCardWidget::setMetric(const QString &title,
                                 const QString &value,
                                 const QString &subtitle,
                                 const QColor &accent)
{
    title_ = title;
    value_ = value;
    subtitle_ = subtitle;
    accent_ = accent.isValid() ? accent : QColor(Theme::green);
    update();
}

QString MetricCardWidget::titleForTest() const
{
    return title_;
}

QString MetricCardWidget::valueForTest() const
{
    return value_;
}

void MetricCardWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF box = rect().adjusted(0, 0, -1, -1);
    painter.setPen(QColor(Theme::line));
    painter.setBrush(QColor(Theme::panel));
    painter.drawRoundedRect(box, 7, 7);

    QColor rail = accent_;
    rail.setAlpha(230);
    painter.setPen(Qt::NoPen);
    painter.setBrush(rail);
    painter.drawRoundedRect(QRectF(box.left() + 1, box.top() + 1, 5, box.height() - 2), 3, 3);

    QFont labelFont = font();
    labelFont.setPointSize(qMax(8, labelFont.pointSize() - 1));
    painter.setFont(labelFont);
    painter.setPen(QColor(Theme::muted));
    painter.drawText(QRectF(15, 9, width() - 24, 20), Qt::AlignLeft | Qt::AlignVCenter, title_);

    QFont valueFont = font();
    valueFont.setBold(true);
    valueFont.setPointSize(qMax(15, valueFont.pointSize() + 7));
    painter.setFont(valueFont);
    painter.setPen(QColor(Theme::fg));
    painter.drawText(QRectF(15, 31, width() - 24, 32), Qt::AlignLeft | Qt::AlignVCenter, value_);

    painter.setFont(labelFont);
    painter.setPen(accent_.lighter(115));
    painter.drawText(QRectF(15, 64, width() - 24, 20), Qt::AlignLeft | Qt::AlignVCenter, subtitle_);
}

