#include "widgets/AffectiveHeatmapWidget.h"
#include "Theme.h"

#include <QJsonArray>
#include <QDateTime>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>
#include <QtMath>

namespace {

QColor emotionToColor(const QString &emotion)
{
    if (emotion.contains(QStringLiteral("curious"))) return QColor(0x22, 0xd3, 0xee);
    if (emotion.contains(QStringLiteral("concerned"))) return QColor(0xff, 0x6b, 0x9d);
    if (emotion.contains(QStringLiteral("satisfied"))) return QColor(0x00, 0xd4, 0xaa);
    if (emotion.contains(QStringLiteral("frustrated"))) return QColor(0xff, 0x5f, 0x57);
    if (emotion.contains(QStringLiteral("excited"))) return QColor(0xff, 0xaa, 0x00);
    if (emotion.contains(QStringLiteral("calm"))) return QColor(0x7c, 0x83, 0xff);
    return QColor(Theme::muted);
}

}

AffectiveHeatmapWidget::AffectiveHeatmapWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(200, 140);
    setMouseTracking(true);
}

void AffectiveHeatmapWidget::setData(const QJsonObject &affectiveTrends)
{
    grid_.clear();
    const QJsonArray trends = affectiveTrends.value(QStringLiteral("trends")).toArray();
    if (trends.isEmpty()) {
        const QJsonArray exams = affectiveTrends.value(QStringLiteral("examinations")).toArray();
        QJsonArray source = exams;
        if (source.isEmpty())
            source = affectiveTrends.value(QStringLiteral("series")).toArray();
        for (const QJsonValue &v : source) {
            const QJsonObject exam = v.toObject();
            QString dayStr = exam.value(QStringLiteral("day")).toString();
            int hour = exam.value(QStringLiteral("hour")).toInt(-1);
            if (dayStr.isEmpty() || hour < 0) {
                QDateTime timestamp = QDateTime::fromString(exam.value(QStringLiteral("timestamp")).toString(), Qt::ISODateWithMs);
                if (!timestamp.isValid())
                    timestamp = QDateTime::fromString(exam.value(QStringLiteral("timestamp")).toString(), Qt::ISODate);
                if (timestamp.isValid()) {
                    timestamp = timestamp.toUTC();
                    const int daysAgo = qBound(0, timestamp.date().daysTo(QDateTime::currentDateTimeUtc().date()), days_ - 1);
                    dayStr = QString::number(daysAgo);
                    hour = timestamp.time().hour();
                }
            }
            if (dayStr.isEmpty() || hour < 0) continue;
            const QString key = QStringLiteral("%1|%2").arg(dayStr).arg(hour);
            Cell &cell = grid_[key];
            cell.intensity = exam.value(QStringLiteral("intensity")).toDouble(
                exam.value(QStringLiteral("risk")).toDouble(
                    exam.value(QStringLiteral("score")).toDouble()));
            cell.dominantEmotion = exam.value(QStringLiteral("dominant_emotion")).toString(
                exam.value(QStringLiteral("primary_emotion")).toString(
                    exam.value(QStringLiteral("somatic_tag")).toString()));
            cell.eventCount = exam.value(QStringLiteral("event_count")).toInt(1);
        }
    } else {
        for (const QJsonValue &v : trends) {
            const QJsonObject t = v.toObject();
            const QString dayStr = t.value(QStringLiteral("date")).toString(
                t.value(QStringLiteral("day")).toString());
            const int hour = t.value(QStringLiteral("hour")).toInt(-1);
            if (dayStr.isEmpty() || hour < 0) continue;
            const QString key = QStringLiteral("%1|%2").arg(dayStr).arg(hour);
            Cell &cell = grid_[key];
            cell.intensity = t.value(QStringLiteral("intensity")).toDouble(
                t.value(QStringLiteral("score")).toDouble());
            cell.dominantEmotion = t.value(QStringLiteral("dominant_emotion")).toString(
                t.value(QStringLiteral("emotion")).toString());
            cell.eventCount = t.value(QStringLiteral("event_count")).toInt(1);
        }
    }
    update();
}

int AffectiveHeatmapWidget::populatedCellCountForTest() const
{
    return grid_.size();
}

void AffectiveHeatmapWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(Theme::panel));

    QFont titleFont = font();
    titleFont.setPointSize(qMax(7, titleFont.pointSize() - 2));
    titleFont.setBold(true);
    p.setFont(titleFont);
    p.setPen(QColor(Theme::muted));
    p.drawText(QRectF(4, 4, width() - 8, 16), Qt::AlignLeft, QStringLiteral("Affective Heatmap"));

    if (grid_.isEmpty()) {
        p.setPen(QColor(Theme::muted));
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("No affective data"));
        return;
    }

    const double leftMargin = 28.0;
    const double topMargin = 24.0;
    const double rightMargin = 8.0;
    const double bottomMargin = 24.0;

    const double gridW = width() - leftMargin - rightMargin;
    const double gridH = height() - topMargin - bottomMargin;
    const double cellW = gridW / days_;
    const double cellH = gridH / hours_;

    // Find max intensity for normalization
    double maxIntensity = 0.01;
    for (auto it = grid_.constBegin(); it != grid_.constEnd(); ++it)
        maxIntensity = qMax(maxIntensity, it.value().intensity);

    // Draw cells
    for (auto it = grid_.constBegin(); it != grid_.constEnd(); ++it) {
        const QStringList parts = it.key().split(QChar('|'));
        if (parts.size() != 2) continue;
        bool okDay = false, okHour = false;
        const int dayIdx = parts[0].toInt(&okDay);
        const int hourIdx = parts[1].toInt(&okHour);
        if (!okDay || !okHour || hourIdx < 0 || hourIdx >= hours_) continue;

        const int col = days_ - 1 - dayIdx;
        const int row = hourIdx;
        if (col < 0 || col >= days_) continue;

        const Cell &cell = it.value();
        const double norm = qBound(0.0, cell.intensity / maxIntensity, 1.0);

        QColor base = emotionToColor(cell.dominantEmotion);
        base.setAlphaF(0.15 + norm * 0.85);

        p.setPen(Qt::NoPen);
        p.setBrush(base);
        p.drawRect(QRectF(leftMargin + col * cellW, topMargin + row * cellH,
                          cellW - 1, cellH - 1));
    }

    // Hour labels (every 6 hours)
    QFont smallFont = font();
    smallFont.setPointSize(qMax(6, smallFont.pointSize() - 3));
    p.setFont(smallFont);
    p.setPen(QColor(Theme::muted));
    for (int h = 0; h < hours_; h += 6) {
        p.drawText(QRectF(0, topMargin + h * cellH - 2, leftMargin - 2, cellH + 4),
                   Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("%1h").arg(h));
    }

    // Day labels
    p.drawText(QRectF(leftMargin, height() - bottomMargin + 2, gridW, bottomMargin - 2),
               Qt::AlignLeft, QStringLiteral("now"));
    p.drawText(QRectF(leftMargin, height() - bottomMargin + 2, gridW, bottomMargin - 2),
               Qt::AlignRight, QStringLiteral("%1d ago").arg(days_));
}

void AffectiveHeatmapWidget::mouseMoveEvent(QMouseEvent *event)
{
    const double leftMargin = 28.0;
    const double topMargin = 24.0;
    const double gridW = width() - leftMargin - 8;
    const double gridH = height() - topMargin - 24.0;
    const double cellW = gridW / days_;
    const double cellH = gridH / hours_;

    const QPointF pos = event->position();
    const int col = static_cast<int>((pos.x() - leftMargin) / cellW);
    const int row = static_cast<int>((pos.y() - topMargin) / cellH);

    if (col >= 0 && col < days_ && row >= 0 && row < hours_) {
        const int dayIdx = days_ - 1 - col;
        const QString key = QStringLiteral("%1|%2").arg(dayIdx).arg(row);
        if (grid_.contains(key)) {
            const Cell &cell = grid_[key];
            QToolTip::showText(event->globalPosition().toPoint(),
                               QStringLiteral("Day %1, %2h\n%3 events\nEmotion: %4\nIntensity: %5")
                                   .arg(dayIdx).arg(row)
                                   .arg(cell.eventCount)
                                   .arg(cell.dominantEmotion.isEmpty() ? QStringLiteral("neutral") : cell.dominantEmotion)
                                   .arg(cell.intensity, 0, 'f', 2));
        }
    }
    QWidget::mouseMoveEvent(event);
}
