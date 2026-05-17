#include "widgets/SessionSwimLanesWidget.h"
#include "Theme.h"

#include <QDateTime>
#include <QJsonArray>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <QtMath>

namespace {

double timestampToScalar(const QJsonObject &object)
{
    const QString timestamp = object.value(QStringLiteral("timestamp")).toString(
        object.value(QStringLiteral("created_at")).toString(
            object.value(QStringLiteral("updated_at")).toString()));
    QDateTime parsed = QDateTime::fromString(timestamp, Qt::ISODateWithMs);
    if (!parsed.isValid())
        parsed = QDateTime::fromString(timestamp, Qt::ISODate);
    if (parsed.isValid())
        return static_cast<double>(parsed.toMSecsSinceEpoch());
    return object.value(QStringLiteral("timestamp_offset")).toDouble();
}

}

SessionSwimLanesWidget::SessionSwimLanesWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(200, 140);
}

void SessionSwimLanesWidget::setSessions(const QJsonObject &data)
{
    lanes_.clear();
    const QJsonArray sessions = data.value(QStringLiteral("sessions")).toArray();
    for (const QJsonValue &v : sessions) {
        const QJsonObject s = v.toObject();
        SessionLane lane;
        lane.id = v.isString() ? v.toString() : s.value(QStringLiteral("session_id")).toString();
        lane.label = lane.id;
        if (lane.label.length() > 12) lane.label = lane.label.left(10) + QStringLiteral("..");
        lane.start = timestampToScalar(s);
        lane.end = lane.start + 1;
        lane.episodeCount = s.value(QStringLiteral("event_count")).toInt(
            s.value(QStringLiteral("episode_count")).toInt(0));
        lanes_.append(lane);
    }
    rebuildLanes();
    update();
}

void SessionSwimLanesWidget::setEvents(const QJsonObject &data)
{
    segments_.clear();
    const QJsonArray events = data.value(QStringLiteral("events")).toArray();
    for (const QJsonValue &v : events) {
        const QJsonObject e = v.toObject();
        EventSegment seg;
        seg.sessionId = e.value(QStringLiteral("session_id")).toString();
        seg.kind = e.value(QStringLiteral("kind")).toString(
            e.value(QStringLiteral("event_kind")).toString());
        seg.emotion = e.value(QStringLiteral("emotion")).toString(
            e.value(QStringLiteral("primary_emotion")).toString());
        seg.start = timestampToScalar(e);
        seg.end = seg.start + e.value(QStringLiteral("duration")).toDouble(0.1);
        segments_.append(seg);
    }
    rebuildLanes();
    update();
}

int SessionSwimLanesWidget::laneCountForTest() const
{
    return lanes_.size();
}

int SessionSwimLanesWidget::segmentCountForTest() const
{
    return segments_.size();
}

QString SessionSwimLanesWidget::laneLabelForTest(int index) const
{
    return index >= 0 && index < lanes_.size() ? lanes_[index].label : QString();
}

void SessionSwimLanesWidget::rebuildLanes()
{
    if (lanes_.isEmpty() && !segments_.isEmpty()) {
        QSet<QString> seenIds;
        for (const auto &seg : segments_) {
            if (!seenIds.contains(seg.sessionId)) {
                seenIds.insert(seg.sessionId);
                SessionLane lane;
                lane.id = seg.sessionId;
                lane.label = lane.id;
                if (lane.label.length() > 12) lane.label = lane.label.left(10) + QStringLiteral("..");
                lane.start = seg.start;
                lane.end = seg.end;
                lane.episodeCount = 1;
                lanes_.append(lane);
            }
        }
    }

    for (auto &lane : lanes_) {
        bool hasSegment = false;
        double start = 0.0;
        double end = 1.0;
        for (const auto &seg : segments_) {
            if (seg.sessionId != lane.id)
                continue;
            if (!hasSegment) {
                start = seg.start;
                end = seg.end;
                hasSegment = true;
            } else {
                start = qMin(start, seg.start);
                end = qMax(end, seg.end);
            }
        }
        if (hasSegment) {
            lane.start = start;
            lane.end = end;
        }
    }

    double globalMin = 0, globalMax = 1;
    for (const auto &lane : lanes_) {
        globalMin = qMin(globalMin, lane.start);
        globalMax = qMax(globalMax, lane.end);
    }
    for (const auto &seg : segments_) {
        globalMin = qMin(globalMin, seg.start);
        globalMax = qMax(globalMax, seg.end);
    }
    const double span = globalMax - globalMin;
    if (span > 0.001) {
        for (auto &lane : lanes_) {
            lane.start = (lane.start - globalMin) / span;
            lane.end = (lane.end - globalMin) / span;
        }
        for (auto &seg : segments_) {
            seg.start = (seg.start - globalMin) / span;
            seg.end = (seg.end - globalMin) / span;
        }
    }
}

void SessionSwimLanesWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(Theme::panel));

    QFont titleFont = font();
    titleFont.setPointSize(qMax(7, titleFont.pointSize() - 2));
    titleFont.setBold(true);
    p.setFont(titleFont);
    p.setPen(QColor(Theme::muted));
    p.drawText(QRectF(4, 4, width() - 8, 16), Qt::AlignLeft, QStringLiteral("Session Swim Lanes"));

    if (lanes_.isEmpty()) {
        p.setPen(QColor(Theme::muted));
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("No session data"));
        return;
    }

    const double leftM = 70;
    const double topM = 24;
    const double bottomM = 8;
    const double rightM = 10;
    const double chartW = (width() - leftM - rightM) * xScale_;
    const double laneH = qMin(24.0, (height() - topM - bottomM) / lanes_.size());

    // Lane backgrounds and labels
    QFont smallFont = font();
    smallFont.setPointSize(qMax(6, smallFont.pointSize() - 2));
    p.setFont(smallFont);

    for (int i = 0; i < lanes_.size(); ++i) {
        const double y = topM + i * laneH;

        // Alternating row background
        if (i % 2 == 0) {
            p.fillRect(QRectF(leftM, y, width() - leftM - rightM, laneH - 1),
                       QColor(Theme::panelAlt));
        }

        // Lane label
        p.setPen(QColor(Theme::muted));
        p.drawText(QRectF(4, y, leftM - 8, laneH), Qt::AlignRight | Qt::AlignVCenter,
                   lanes_[i].label);

        // Session bar
        QColor barCol(Theme::blue);
        barCol.setAlpha(120);
        p.setPen(Qt::NoPen);
        p.setBrush(barCol);
        const double bx = leftM + lanes_[i].start * chartW + xScroll_;
        const double bw = qMax(2.0, (lanes_[i].end - lanes_[i].start) * chartW);
        p.drawRoundedRect(QRectF(bx, y + 3, bw, laneH - 7), 2, 2);
    }

    // Event segments overlay
    for (const auto &seg : segments_) {
        int laneIdx = -1;
        for (int i = 0; i < lanes_.size(); ++i) {
            if (lanes_[i].id == seg.sessionId) { laneIdx = i; break; }
        }
        if (laneIdx < 0) continue;

        const double y = topM + laneIdx * laneH;
        const double sx = leftM + seg.start * chartW + xScroll_;
        const double ex = leftM + seg.end * chartW + xScroll_;

        QColor segCol;
        if (seg.emotion.contains(QStringLiteral("curious"))) segCol = QColor(0x22, 0xd3, 0xee);
        else if (seg.emotion.contains(QStringLiteral("concerned"))) segCol = QColor(0xff, 0x6b, 0x9d);
        else if (seg.emotion.contains(QStringLiteral("satisfied"))) segCol = QColor(0x00, 0xd4, 0xaa);
        else if (seg.kind.contains(QStringLiteral("action"))) segCol = QColor(Theme::amber);
        else if (seg.kind.contains(QStringLiteral("observation"))) segCol = QColor(Theme::green);
        else segCol = QColor(Theme::blue);
        segCol.setAlpha(180);

        p.setPen(Qt::NoPen);
        p.setBrush(segCol);
        p.drawRoundedRect(QRectF(sx, y + 4, qMax(3.0, ex - sx), laneH - 9), 2, 2);
    }

    // Stats
    p.setPen(QColor(Theme::muted));
    smallFont.setPointSize(qMax(6, smallFont.pointSize()));
    p.setFont(smallFont);
    p.drawText(QRectF(4, height() - 16, width() - 8, 12), Qt::AlignRight,
               QStringLiteral("%1 sessions, %2 events").arg(lanes_.size()).arg(segments_.size()));
}

void SessionSwimLanesWidget::wheelEvent(QWheelEvent *event)
{
    const double step = event->angleDelta().y() > 0 ? 1.15 : 0.87;
    xScale_ = qBound(1.0, xScale_ * step, 10.0);
    update();
}

void SessionSwimLanesWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) { panning_ = true; lastMouse_ = event->pos(); }
}

void SessionSwimLanesWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (panning_) { xScroll_ += event->pos().x() - lastMouse_.x(); lastMouse_ = event->pos(); update(); }
}

void SessionSwimLanesWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) panning_ = false;
}
