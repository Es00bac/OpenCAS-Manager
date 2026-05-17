#include "widgets/ScheduleTimelineWidget.h"

#include "Theme.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>

ScheduleTimelineWidget::ScheduleTimelineWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(360, 220);
}

void ScheduleTimelineWidget::setAgenda(const QJsonObject &agenda)
{
    items_.clear();
    const auto appendItems = [this](const QJsonArray &array, bool due) {
        for (const QJsonValue &value : array) {
            const QJsonObject object = value.toObject();
            Item item;
            item.id = object.value(QStringLiteral("schedule_id")).toString();
            item.title = object.value(QStringLiteral("title")).toString(QStringLiteral("Untitled"));
            item.kind = object.value(QStringLiteral("kind")).toString();
            item.status = object.value(QStringLiteral("status")).toString();
            item.secondsUntil = object.value(QStringLiteral("seconds_until")).toDouble(0.0);
            item.priority = object.value(QStringLiteral("priority")).toDouble(0.0);
            item.due = due || object.value(QStringLiteral("is_due")).toBool(false);
            items_.append(item);
        }
    };
    appendItems(agenda.value(QStringLiteral("due_now")).toArray(), true);
    appendItems(agenda.value(QStringLiteral("upcoming")).toArray(), false);
    update();
}

int ScheduleTimelineWidget::itemCountForTest() const
{
    return items_.size();
}

void ScheduleTimelineWidget::mousePressEvent(QMouseEvent *event)
{
    for (const Item &item : items_) {
        if (item.rect.contains(event->position())) {
            emit scheduleSelected(item.id);
            break;
        }
    }
    QWidget::mousePressEvent(event);
}

void ScheduleTimelineWidget::paintEvent(QPaintEvent *event)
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
    painter.drawText(QRectF(12, 8, width() - 24, 24), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("Temporal Agenda"));

    if (items_.isEmpty()) {
        painter.setPen(QColor(Theme::muted));
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("No scheduled items in this horizon"));
        return;
    }

    const QRectF lane(18, 48, width() - 36, height() - 70);
    painter.setPen(QPen(QColor(Theme::line), 2));
    painter.drawLine(QPointF(lane.left(), lane.center().y()), QPointF(lane.right(), lane.center().y()));
    painter.setPen(QColor(Theme::muted));
    painter.drawText(QRectF(lane.left(), lane.bottom() + 4, 100, 18), Qt::AlignLeft, QStringLiteral("now"));
    painter.drawText(QRectF(lane.right() - 120, lane.bottom() + 4, 120, 18), Qt::AlignRight, QStringLiteral("horizon"));

    double maxSeconds = 1.0;
    for (const Item &item : items_)
        maxSeconds = qMax(maxSeconds, item.secondsUntil);

    for (int i = 0; i < items_.size(); ++i) {
        Item &item = items_[i];
        const double ratio = item.due ? 0.0 : qBound(0.0, item.secondsUntil / maxSeconds, 1.0);
        const double x = lane.left() + lane.width() * ratio;
        const double y = lane.center().y() + ((i % 2 == 0) ? -38 : 24);
        const QSizeF size(qMin(250.0, qMax(150.0, width() * 0.23)), 48.0);
        item.rect = QRectF(QPointF(qBound(lane.left(), x - size.width() / 2.0, lane.right() - size.width()), y), size);

        const QColor color = colorForItem(item);
        painter.setPen(QPen(color, 2));
        painter.drawLine(QPointF(x, lane.center().y()), QPointF(item.rect.center().x(), item.rect.center().y()));
        painter.setPen(QColor(Theme::line));
        painter.setBrush(QColor(Theme::bg));
        painter.drawRoundedRect(item.rect, 6, 6);
        painter.setPen(Qt::NoPen);
        QColor strip = color;
        strip.setAlpha(230);
        painter.setBrush(strip);
        painter.drawRoundedRect(QRectF(item.rect.left(), item.rect.top(), 6, item.rect.height()), 3, 3);

        painter.setPen(QColor(Theme::fg));
        QFont itemFont = font();
        itemFont.setBold(true);
        painter.setFont(itemFont);
        painter.drawText(item.rect.adjusted(12, 4, -8, -24), Qt::AlignLeft | Qt::AlignVCenter, item.title);
        painter.setFont(font());
        painter.setPen(QColor(Theme::muted));
        const QString meta = item.due
            ? QStringLiteral("due now - %1").arg(item.kind)
            : QStringLiteral("%1h - priority %2").arg(item.secondsUntil / 3600.0, 0, 'f', 1).arg(item.priority, 0, 'f', 1);
        painter.drawText(item.rect.adjusted(12, 24, -8, -4), Qt::AlignLeft | Qt::AlignVCenter, meta);
    }
}

QColor ScheduleTimelineWidget::colorForItem(const Item &item) const
{
    if (item.due)
        return QColor(Theme::pink);
    if (item.kind == QStringLiteral("task"))
        return QColor(Theme::green);
    if (item.kind == QStringLiteral("reminder"))
        return QColor(Theme::amber);
    return QColor(Theme::blue);
}

