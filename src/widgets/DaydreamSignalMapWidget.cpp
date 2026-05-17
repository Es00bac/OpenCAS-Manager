#include "widgets/DaydreamSignalMapWidget.h"
#include "Theme.h"

#include <QJsonArray>
#include <QPainter>
#include <QTimer>
#include <QtMath>

namespace {

QColor colorForSignalType(const QString &type)
{
    const QString t = type.toLower();
    if (t.contains(QStringLiteral("reflection")) || t.contains(QStringLiteral("reflect")))
        return QColor(0x00, 0xd4, 0xaa);
    if (t.contains(QStringLiteral("conflict")) || t.contains(QStringLiteral("contradiction")))
        return QColor(0xff, 0x6b, 0x9d);
    if (t.contains(QStringLiteral("spark")))
        return QColor(0xff, 0xaa, 0x00);
    if (t.contains(QStringLiteral("initiative")) || t.contains(QStringLiteral("promotion")))
        return QColor(0x7c, 0x83, 0xff);
    return QColor(0x58, 0xd7, 0xff);
}

}

DaydreamSignalMapWidget::DaydreamSignalMapWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(200, 200);

    animTimer_ = new QTimer(this);
    animTimer_->setInterval(30);
    connect(animTimer_, &QTimer::timeout, this, &DaydreamSignalMapWidget::animateTick);
    animTimer_->start();
}

void DaydreamSignalMapWidget::setData(const QJsonObject &signalsData)
{
    signals_.clear();
    QJsonArray sigs = signalsData.value(QStringLiteral("signals")).toArray();
    if (sigs.isEmpty())
        sigs = signalsData.value(QStringLiteral("items")).toArray();
    for (int i = 0; i < sigs.size(); ++i) {
        const QJsonObject s = sigs[i].toObject();
        Signal sig;
        sig.type = s.value(QStringLiteral("signal_type")).toString(
            s.value(QStringLiteral("type")).toString(
                s.value(QStringLiteral("source_mode")).toString(
                    s.value(QStringLiteral("suggested_route")).toString())));
        sig.strength = s.value(QStringLiteral("strength")).toDouble(
            s.value(QStringLiteral("usefulness")).toDouble(
                s.value(QStringLiteral("confidence")).toDouble(0.5)));
        sig.angle = (i * 2.39996) + s.value(QStringLiteral("angle_offset")).toDouble(0);
        sig.radius = 0;
        sig.age = 0;
        sig.label = s.value(QStringLiteral("label")).toString(
            s.value(QStringLiteral("summary")).toString(
                s.value(QStringLiteral("bridge")).toString()));
        if (sig.label.length() > 30) sig.label = sig.label.left(27) + QStringLiteral("...");
        signals_.append(sig);
    }
    update();
}

void DaydreamSignalMapWidget::setSummary(const QJsonObject &summary)
{
    const QJsonValue recentValue = summary.value(QStringLiteral("recent_signals"));
    const int recent = recentValue.isArray() ? recentValue.toArray().size() : recentValue.toInt();
    if (recent > 0 && signals_.isEmpty()) {
        const QStringList types = {
            QStringLiteral("reflection"), QStringLiteral("spark"),
            QStringLiteral("conflict"), QStringLiteral("initiative"),
        };
        for (int i = 0; i < qMin(recent, 12); ++i) {
            Signal sig;
            sig.type = types[i % types.size()];
            sig.strength = 0.3 + (i % 5) * 0.15;
            sig.angle = i * 2.39996;
            sig.radius = 0;
            sig.age = 0;
            signals_.append(sig);
        }
    }
    update();
}

int DaydreamSignalMapWidget::signalCountForTest() const
{
    return signals_.size();
}

void DaydreamSignalMapWidget::animateTick()
{
    animPhase_ += 0.02;
    if (animPhase_ > 1.0) animPhase_ -= 1.0;

    for (auto &sig : signals_) {
        sig.age += 0.008;
        sig.radius += 0.006 * sig.strength;
        if (sig.radius > 1.0) {
            sig.radius = 0;
            sig.age = 0;
        }
    }
    update();
}

void DaydreamSignalMapWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(Theme::panel));

    const double cx = width() / 2.0;
    const double cy = height() / 2.0;
    const double maxR = qMin(width(), height()) * 0.42;

    // Title
    QFont titleFont = font();
    titleFont.setPointSize(qMax(7, titleFont.pointSize() - 2));
    titleFont.setBold(true);
    p.setFont(titleFont);
    p.setPen(QColor(Theme::muted));
    p.drawText(QRectF(4, 4, width() - 8, 16), Qt::AlignLeft, QStringLiteral("Daydream Signals"));

    if (signals_.isEmpty()) {
        p.setPen(QColor(Theme::muted));
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("No daydream signals"));
        return;
    }

    // Central hub - pulsing mind node
    const double hubPulse = 1.0 + 0.08 * qSin(animPhase_ * M_PI * 2.0);
    QColor hubColor(Theme::blue);
    hubColor.setAlpha(60);
    p.setPen(Qt::NoPen);
    p.setBrush(hubColor);
    p.drawEllipse(QPointF(cx, cy), 20 * hubPulse, 20 * hubPulse);
    hubColor.setAlpha(160);
    p.setBrush(hubColor);
    p.drawEllipse(QPointF(cx, cy), 10 * hubPulse, 10 * hubPulse);

    // Range rings (sonar style)
    p.setPen(QPen(QColor(Theme::line), 0.5, Qt::DotLine));
    p.setBrush(Qt::NoBrush);
    for (int ring = 1; ring <= 4; ++ring) {
        p.drawEllipse(QPointF(cx, cy), maxR * ring / 4.0, maxR * ring / 4.0);
    }

    // Signals as expanding rings
    QFont smallFont = font();
    smallFont.setPointSize(qMax(6, smallFont.pointSize() - 2));
    p.setFont(smallFont);

    for (const auto &sig : signals_) {
        const QColor base = colorForSignalType(sig.type);
        const double r = sig.radius * maxR;
        const double angle = sig.angle;

        // Expanding ring
        QColor ringCol = base;
        const double alpha = qMax(0.0, 1.0 - sig.age) * sig.strength;
        ringCol.setAlphaF(alpha * 0.7);
        p.setPen(QPen(ringCol, 2.0 + sig.strength * 2.0));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(cx, cy), r, r);

        // Signal dot at ring edge
        const QPointF dotPt(cx + std::cos(angle) * r, cy + std::sin(angle) * r);
        ringCol.setAlphaF(alpha);
        p.setPen(Qt::NoPen);
        p.setBrush(ringCol);
        p.drawEllipse(dotPt, 3 + sig.strength * 3, 3 + sig.strength * 3);

        // Label near the dot (only for fresh signals)
        if (sig.age < 0.5 && !sig.label.isEmpty()) {
            p.setPen(QColor(Theme::fg));
            p.drawText(QRectF(dotPt.x() - 40, dotPt.y() - 16, 80, 14),
                       Qt::AlignCenter, sig.label);
        }
    }

    // Signal count badge
    p.setPen(QColor(Theme::muted));
    p.drawText(QRectF(4, height() - 16, width() - 8, 12), Qt::AlignRight,
               QStringLiteral("%1 signals").arg(signals_.size()));
}
