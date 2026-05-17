#include "widgets/SystemHealthWidget.h"
#include "Theme.h"

#include <QJsonArray>
#include <QPainter>
#include <QTimer>
#include <QtMath>

namespace {

QColor colorForStatus(const QString &status)
{
    const QString s = status.toLower();
    if (s.contains(QStringLiteral("healthy")) || s.contains(QStringLiteral("ok")) || s == QStringLiteral("running") || s == QStringLiteral("pass") || s == QStringLiteral("ready"))
        return QColor(0x00, 0xd4, 0xaa);
    if (s.contains(QStringLiteral("degrad")) || s.contains(QStringLiteral("warn")))
        return QColor(0xff, 0xaa, 0x00);
    if (s.contains(QStringLiteral("error")) || s.contains(QStringLiteral("fail")) || s.contains(QStringLiteral("critical")))
        return QColor(0xff, 0x5f, 0x57);
    return QColor(Theme::muted);
}

QString normalizedStatus(const QString &status)
{
    const QString s = status.toLower();
    if (s == QStringLiteral("pass") || s == QStringLiteral("ready") || s == QStringLiteral("ok") || s == QStringLiteral("running") || s == QStringLiteral("available") || s == QStringLiteral("true"))
        return QStringLiteral("healthy");
    if (s.contains(QStringLiteral("warn")) || s.contains(QStringLiteral("degrad")) || s == QStringLiteral("compacting"))
        return QStringLiteral("degraded");
    if (s.contains(QStringLiteral("fail")) || s.contains(QStringLiteral("error")) || s.contains(QStringLiteral("critical")) || s == QStringLiteral("false"))
        return QStringLiteral("error");
    if (s.isEmpty())
        return QStringLiteral("unknown");
    return s;
}

QString subsystemForCheckName(QString name)
{
    name = name.toLower();
    if (name.contains(QStringLiteral("readiness")) || name.contains(QStringLiteral("bootstrap")))
        return QStringLiteral("Runtime");
    if (name.contains(QStringLiteral("sandbox")))
        return QStringLiteral("Sandbox");
    if (name.contains(QStringLiteral("memory")) || name.contains(QStringLiteral("store")))
        return QStringLiteral("Memory");
    if (name.contains(QStringLiteral("identity")) || name.contains(QStringLiteral("continuity")))
        return QStringLiteral("Identity");
    if (name.contains(QStringLiteral("tom")) || name.contains(QStringLiteral("belief")))
        return QStringLiteral("ToM");
    if (name.contains(QStringLiteral("somatic")) || name.contains(QStringLiteral("affect")))
        return QStringLiteral("Somatic");
    if (name.contains(QStringLiteral("embed")) || name.contains(QStringLiteral("qdrant")))
        return QStringLiteral("Embedding");
    if (name.contains(QStringLiteral("baa")) || name.contains(QStringLiteral("assistant")))
        return QStringLiteral("BAA");
    if (name.contains(QStringLiteral("telemetry")) || name.contains(QStringLiteral("trace")))
        return QStringLiteral("Telemetry");
    if (name.contains(QStringLiteral("consolid")))
        return QStringLiteral("Consolidation");
    if (name.contains(QStringLiteral("browser")))
        return QStringLiteral("Browser");
    return {};
}

}

SystemHealthWidget::SystemHealthWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(200, 180);

    // These are the runtime surfaces that the current health/runtime APIs can
    // substantiate. They start unknown, not offline, until a source responds.
    subsystems_ = {
        {QStringLiteral("Runtime"), QStringLiteral("unknown"), QPointF(0.0, -0.55), 0},
        {QStringLiteral("Sandbox"), QStringLiteral("unknown"), QPointF(-0.45, -0.30), 0},
        {QStringLiteral("Memory"), QStringLiteral("unknown"), QPointF(0.0, -0.25), 0},
        {QStringLiteral("Identity"), QStringLiteral("unknown"), QPointF(0.45, -0.30), 0},
        {QStringLiteral("ToM"), QStringLiteral("unknown"), QPointF(0.58, 0.02), 0},
        {QStringLiteral("Somatic"), QStringLiteral("unknown"), QPointF(-0.58, 0.02), 0},
        {QStringLiteral("Embedding"), QStringLiteral("unknown"), QPointF(-0.30, 0.28), 0},
        {QStringLiteral("BAA"), QStringLiteral("unknown"), QPointF(0.30, 0.28), 0},
        {QStringLiteral("Telemetry"), QStringLiteral("unknown"), QPointF(0.0, 0.50), 0},
        {QStringLiteral("Consolidation"), QStringLiteral("unknown"), QPointF(-0.55, 0.48), 0},
        {QStringLiteral("Browser"), QStringLiteral("unknown"), QPointF(0.55, 0.48), 0},
        {QStringLiteral("Activity"), QStringLiteral("unknown"), QPointF(0.0, 0.10), 0},
    };
    for (int i = 0; i < subsystems_.size(); ++i)
        subsystemIndex_[subsystems_[i].name] = i;

    // Pre-defined data flows between subsystems
    flows_ = {
        {QStringLiteral("Runtime"), QStringLiteral("Memory"), 0.7, false},
        {QStringLiteral("Runtime"), QStringLiteral("Sandbox"), 0.4, false},
        {QStringLiteral("Memory"), QStringLiteral("Identity"), 0.6, false},
        {QStringLiteral("Memory"), QStringLiteral("ToM"), 0.5, false},
        {QStringLiteral("Memory"), QStringLiteral("Embedding"), 0.8, false},
        {QStringLiteral("Identity"), QStringLiteral("ToM"), 0.4, false},
        {QStringLiteral("Somatic"), QStringLiteral("Identity"), 0.3, false},
        {QStringLiteral("Embedding"), QStringLiteral("Memory"), 0.7, false},
        {QStringLiteral("BAA"), QStringLiteral("Memory"), 0.5, false},
        {QStringLiteral("Activity"), QStringLiteral("BAA"), 0.4, false},
        {QStringLiteral("Consolidation"), QStringLiteral("Memory"), 0.6, false},
        {QStringLiteral("Telemetry"), QStringLiteral("Memory"), 0.4, false},
        {QStringLiteral("Browser"), QStringLiteral("Runtime"), 0.3, false},
    };

    animTimer_ = new QTimer(this);
    animTimer_->setInterval(30);
    connect(animTimer_, &QTimer::timeout, this, &SystemHealthWidget::animateTick);
    animTimer_->start();
}

void SystemHealthWidget::setHealth(const QJsonObject &health)
{
    const QJsonValue checksValue = health.value(QStringLiteral("checks"));
    if (checksValue.isArray()) {
        for (const QJsonValue &value : checksValue.toArray()) {
            const QJsonObject check = value.toObject();
            const QString name = subsystemForCheckName(check.value(QStringLiteral("name")).toString());
            if (!name.isEmpty())
                setSubsystemStatus(name, normalizedStatus(check.value(QStringLiteral("status")).toString()));
        }
    } else {
        const QJsonObject checks = checksValue.toObject();
        for (auto it = checks.begin(); it != checks.end(); ++it) {
            const QJsonObject check = it.value().toObject();
            const QString name = subsystemForCheckName(it.key());
            if (!name.isEmpty())
                setSubsystemStatus(name, normalizedStatus(check.value(QStringLiteral("status")).toString()));
        }
    }
    update();
}

void SystemHealthWidget::setRuntimeStatus(const QJsonObject &status)
{
    const QString readiness = status.value(QStringLiteral("readiness")).toObject().value(QStringLiteral("state")).toString(
        status.value(QStringLiteral("status")).toString());
    if (!readiness.isEmpty())
        setSubsystemStatus(QStringLiteral("Runtime"), normalizedStatus(readiness));

    const QJsonObject subsystems = status.value(QStringLiteral("subsystems")).toObject();
    for (auto it = subsystems.begin(); it != subsystems.end(); ++it) {
        QString name = it.key();
        const QString subStatus = it.value().toObject().value(QStringLiteral("status")).toString();
        const QString mapped = subsystemForCheckName(name);
        if (!mapped.isEmpty())
            name = mapped;
        setSubsystemStatus(name, normalizedStatus(subStatus));
    }

    const QJsonObject execution = status.value(QStringLiteral("execution")).toObject();
    const QJsonObject browser = execution.value(QStringLiteral("browser")).toObject();
    if (browser.contains(QStringLiteral("available")))
        setSubsystemStatus(QStringLiteral("Browser"), browser.value(QStringLiteral("available")).toBool() ? QStringLiteral("healthy") : QStringLiteral("error"));

    const QJsonObject activity = status.value(QStringLiteral("activity")).toObject();
    if (!activity.isEmpty()) {
        const QString current = activity.value(QStringLiteral("current")).toString();
        setSubsystemStatus(QStringLiteral("Activity"), current.isEmpty() ? QStringLiteral("unknown") : normalizedStatus(current));
    }

    const QJsonObject consolidation = status.value(QStringLiteral("consolidation")).toObject();
    if (consolidation.contains(QStringLiteral("available"))) {
        setSubsystemStatus(QStringLiteral("Consolidation"), consolidation.value(QStringLiteral("available")).toBool()
            ? QStringLiteral("healthy") : QStringLiteral("unknown"));
    }
    update();
}

void SystemHealthWidget::setSubsystemStatus(const QString &name, const QString &status)
{
    if (!subsystemIndex_.contains(name))
        return;
    subsystems_[subsystemIndex_[name]].status = normalizedStatus(status);
}

QString SystemHealthWidget::subsystemStatusForTest(const QString &name) const
{
    const int index = subsystemIndex_.value(name, -1);
    return index >= 0 ? subsystems_[index].status : QString();
}

void SystemHealthWidget::animateTick()
{
    animPhase_ += 0.02;
    if (animPhase_ > 1.0) animPhase_ -= 1.0;
    for (auto &sys : subsystems_)
        sys.pulsePhase += 0.03;
    update();
}

void SystemHealthWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(Theme::panel));

    QFont titleFont = font();
    titleFont.setPointSize(qMax(7, titleFont.pointSize() - 2));
    titleFont.setBold(true);
    p.setFont(titleFont);
    p.setPen(QColor(Theme::muted));
    p.drawText(QRectF(4, 4, width() - 8, 16), Qt::AlignLeft, QStringLiteral("System Health"));

    const double cx = width() / 2.0;
    const double cy = height() / 2.0 + 8;
    const double scaleX = width() * 0.42;
    const double scaleY = height() * 0.38;

    // Helper to convert normalized position to view
    auto toView = [&](const QPointF &pos) -> QPointF {
        return QPointF(cx + pos.x() * scaleX, cy + pos.y() * scaleY);
    };

    // Draw flow edges
    for (const auto &flow : flows_) {
        int si = subsystemIndex_.value(flow.source, -1);
        int ti = subsystemIndex_.value(flow.target, -1);
        if (si < 0 || ti < 0) continue;

        const QPointF src = toView(subsystems_[si].position);
        const QPointF tgt = toView(subsystems_[ti].position);

        QColor flowCol(Theme::line);
        flowCol.setAlphaF(flow.strength * 0.4);
        p.setPen(QPen(flowCol, 1.0 + flow.strength * 1.5));
        p.drawLine(src, tgt);

        // Animated pulse along active flows
        const bool srcHealthy = subsystems_[si].status.contains(QStringLiteral("healthy")) ||
                               subsystems_[si].status.contains(QStringLiteral("ok"));
        const bool tgtHealthy = subsystems_[ti].status.contains(QStringLiteral("healthy")) ||
                               subsystems_[ti].status.contains(QStringLiteral("ok"));
        if (srcHealthy && tgtHealthy) {
            const double t = std::fmod(animPhase_ + si * 0.17, 1.0);
            QColor pulseCol = colorForStatus(subsystems_[si].status);
            pulseCol.setAlpha(200);
            p.setPen(Qt::NoPen);
            p.setBrush(pulseCol);
            p.drawEllipse(QLineF(src, tgt).pointAt(t), 2.5, 2.5);
        }
    }

    // Draw subsystem nodes
    QFont smallFont = font();
    smallFont.setPointSize(qMax(6, smallFont.pointSize() - 2));
    p.setFont(smallFont);

    for (const auto &sys : subsystems_) {
        const QPointF pos = toView(sys.position);
        const QColor col = colorForStatus(sys.status);
        const double nodeR = 14.0;

        // Glow
        const double pulse = 1.0 + 0.1 * qSin(sys.pulsePhase * M_PI * 2);
        QColor glow = col;
        glow.setAlpha(30);
        p.setPen(Qt::NoPen);
        p.setBrush(glow);
        p.drawEllipse(pos, nodeR * 1.6 * pulse, nodeR * 1.6 * pulse);

        // Node circle
        p.setPen(QPen(QColor(QStringLiteral("#071018")), 1.2));
        p.setBrush(col);
        p.drawEllipse(pos, nodeR, nodeR);

        // Status icon
        p.setPen(QColor(QStringLiteral("#071018")));
        QFont iconFont = font();
        iconFont.setPointSize(8);
        iconFont.setBold(true);
        p.setFont(iconFont);
        const QString icon = sys.status.contains(QStringLiteral("error")) ? QStringLiteral("!")
            : sys.status.contains(QStringLiteral("degrad")) ? QStringLiteral("~")
            : sys.status.contains(QStringLiteral("healthy")) || sys.status.contains(QStringLiteral("ok")) ? QStringLiteral("OK")
            : QStringLiteral("?");
        p.drawText(QRectF(pos.x() - 12, pos.y() - 6, 24, 12), Qt::AlignCenter, icon);

        // Label
        p.setFont(smallFont);
        p.setPen(QColor(Theme::fg));
        p.drawText(QRectF(pos.x() - 40, pos.y() + nodeR + 2, 80, 14),
                   Qt::AlignCenter, sys.name);
    }
}
