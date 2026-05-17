#include "widgets/MemoryAtlasView.h"

#include "Theme.h"

#include <QDateTime>
#include <QJsonArray>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSet>
#include <QTimer>
#include <QToolTip>
#include <QWheelEvent>
#include <QLineF>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace {

enum class CognitiveZone {
    Reflective,
    Expressive,
    TruthArbiter,
    Database,
    Unknown
};

CognitiveZone zoneForLane(const QString &lane)
{
    if (lane.isEmpty())
        return CognitiveZone::Unknown;
    const QString l = lane.toLower();

    // Reflective context processes
    if (l.contains(QStringLiteral("reflective")) ||
        l.contains(QStringLiteral("internal")) ||
        l.contains(QStringLiteral("daydream")) ||
        l.contains(QStringLiteral("background")) ||
        l.contains(QStringLiteral("thought")) ||
        l.contains(QStringLiteral("loop")))
        return CognitiveZone::Reflective;

    // Expressive (Executive/Reactive) context processes
    if (l.contains(QStringLiteral("executive")) ||
        l.contains(QStringLiteral("expressive")) ||
        l.contains(QStringLiteral("reactive")) ||
        l.contains(QStringLiteral("external")) ||
        l.contains(QStringLiteral("user")) ||
        l.contains(QStringLiteral("agent")) ||
        l.contains(QStringLiteral("comms")) ||
        l.contains(QStringLiteral("chat")) ||
        l.contains(QStringLiteral("telegram")) ||
        l.contains(QStringLiteral("phone")) ||
        l.contains(QStringLiteral("voice")))
        return CognitiveZone::Expressive;

    return CognitiveZone::Unknown;
}

CognitiveZone zoneForNode(const MemoryAtlasView::Node &node)
{
    if (node.type == QStringLiteral("memory"))
        return CognitiveZone::Database;

    // Proposals are evaluated by the Truth Arbiter
    if (node.type == QStringLiteral("context_proposal") || node.id.startsWith(QStringLiteral("context_proposal:"))) {
        // If it's an accepted/rejected proposal, it passed through the arbiter.
        // For visual distribution, proposals orbit the Arbiter and Reflective zones.
        return CognitiveZone::TruthArbiter;
    }

    // 1. Explicit lane affinity
    CognitiveZone zone = zoneForLane(node.sourceLane);
    if (zone != CognitiveZone::Unknown)
        return zone;

    // 2. Kind-based fallback
    const QString k = node.kind.toLower();
    if (k.contains(QStringLiteral("daydream")) ||
        k.contains(QStringLiteral("reflection")) ||
        k.contains(QStringLiteral("compaction")) ||
        k.contains(QStringLiteral("context_note")))
        return CognitiveZone::Reflective;

    if (k.contains(QStringLiteral("turn")) ||
        k.contains(QStringLiteral("action")) ||
        k.contains(QStringLiteral("observation")))
        return CognitiveZone::Expressive;

    // 3. ID-based heuristic
    if (node.id.startsWith(QStringLiteral("episode:")))
        return CognitiveZone::Expressive;

    return CognitiveZone::Unknown;
}

double jsonDouble(const QJsonObject &object, const QString &key, double fallback = 0.0)
{
    const QJsonValue value = object.value(key);
    return value.isDouble() ? value.toDouble() : fallback;
}

QString jsonString(const QJsonObject &object, const QString &key)
{
    return object.value(key).toString();
}

qint64 eventTimestampMs(const QJsonObject &object)
{
    const QJsonValue stamped = object.value(QStringLiteral("temporal_timestamp_ms"));
    if (stamped.isDouble())
        return static_cast<qint64>(stamped.toDouble());

    const QStringList timestampKeys = {
        QStringLiteral("timestamp"),
        QStringLiteral("created_at"),
        QStringLiteral("updated_at"),
        QStringLiteral("last_activated_at"),
        QStringLiteral("activated_at"),
        QStringLiteral("event_timestamp"),
        QStringLiteral("occurred_at"),
        QStringLiteral("event_time"),
        QStringLiteral("timestamp_iso"),
        QStringLiteral("routed_at"),
        QStringLiteral("generated_at"),
    };
    for (const QString &key : timestampKeys) {
        const QString value = object.value(key).toString();
        if (value.isEmpty())
            continue;
        QDateTime parsed = QDateTime::fromString(value, Qt::ISODateWithMs);
        if (!parsed.isValid())
            parsed = QDateTime::fromString(value, Qt::ISODate);
        if (parsed.isValid())
            return parsed.toMSecsSinceEpoch();
    }
    return 0;
}

bool hasTemporalMetadata(const QJsonObject &object)
{
    if (object.value(QStringLiteral("temporal_has_metadata")).isBool())
        return object.value(QStringLiteral("temporal_has_metadata")).toBool();
    if (eventTimestampMs(object) > 0)
        return true;
    return object.value(QStringLiteral("age_days")).isDouble();
}

double ageDaysFromTemporal(const QJsonObject &object, qint64 nowMs)
{
    if (object.value(QStringLiteral("age_days")).isDouble())
        return qMax(0.0, object.value(QStringLiteral("age_days")).toDouble());
    const qint64 timestamp = eventTimestampMs(object);
    if (timestamp <= 0 || nowMs <= 0)
        return 0.0;
    return qMax(0.0, (nowMs - timestamp) / 86400000.0);
}

QColor paletteColor(const QString &key)
{
    static const QVector<QColor> colors = {
        QColor(QStringLiteral("#00d4aa")),
        QColor(QStringLiteral("#7c83ff")),
        QColor(QStringLiteral("#ff6b9d")),
        QColor(QStringLiteral("#ffaa00")),
        QColor(QStringLiteral("#58d7ff")),
        QColor(QStringLiteral("#9be564")),
        QColor(QStringLiteral("#f28f3b")),
        QColor(QStringLiteral("#d6a7ff")),
    };
    uint hash = qHash(key);
    return colors.at(static_cast<int>(hash % colors.size()));
}

QPointF fallbackPositionForNodeId(const QString &id)
{
    const uint hash = qHash(id);
    const double x = ((hash % 1000) / 1000.0 - 0.5) * 0.2;
    const double y = (((hash / 1000) % 1000) / 1000.0 - 0.5) * 0.2;
    return QPointF(x, y);
}

QString compactActivityLabel(const QJsonObject &event)
{
    QString label = jsonString(event, QStringLiteral("content_preview"));
    if (label.isEmpty())
        label = jsonString(event, QStringLiteral("event_kind"));
    if (label.isEmpty())
        label = jsonString(event, QStringLiteral("activation_source"));
    label.replace(QLatin1Char('\n'), QLatin1Char(' '));
    label = label.simplified();
    if (label.size() > 96)
        label = label.left(93) + QStringLiteral("...");
    return label.isEmpty() ? QStringLiteral("activity") : label;
}

double stableUnit(const QString &id, uint salt = 0)
{
    const uint hash = qHash(id, salt);
    return (hash % 10000) / 10000.0;
}

QColor colorForZone(CognitiveZone zone)
{
    if (zone == CognitiveZone::Reflective)
        return QColor(Theme::green);
    if (zone == CognitiveZone::Expressive)
        return QColor(Theme::red);
    if (zone == CognitiveZone::TruthArbiter)
        return QColor(QStringLiteral("#22d3ee"));
    if (zone == CognitiveZone::Database)
        return QColor(Theme::amber);
    return QColor(Theme::amber);
}

QPointF laneAnchorForZone(CognitiveZone zone)
{
    if (zone == CognitiveZone::Reflective)
        return QPointF(-0.6, -0.5);
    if (zone == CognitiveZone::Expressive)
        return QPointF(0.6, -0.5);
    if (zone == CognitiveZone::TruthArbiter)
        return QPointF(0.0, -0.2);
    if (zone == CognitiveZone::Database)
        return QPointF(0.0, 0.5);
    return QPointF(0.0, 0.0);
}

double zoneAngle(CognitiveZone zone)
{
    if (zone == CognitiveZone::Reflective)
        return qDegreesToRadians(215.0);
    if (zone == CognitiveZone::Expressive)
        return qDegreesToRadians(325.0);
    if (zone == CognitiveZone::TruthArbiter)
        return qDegreesToRadians(270.0);
    if (zone == CognitiveZone::Database)
        return qDegreesToRadians(90.0);
    return qDegreesToRadians(0.0);
}

double timelineYForZone(CognitiveZone zone)
{
    if (zone == CognitiveZone::Reflective)
        return -0.58;
    if (zone == CognitiveZone::Expressive)
        return -0.2;
    if (zone == CognitiveZone::TruthArbiter)
        return 0.18;
    if (zone == CognitiveZone::Database)
        return 0.56;
    return 0.0;
}

QPointF flowHomeForNode(const MemoryAtlasView::Node &node, const QString &layoutMode, double maxAge)
{
    const CognitiveZone zone = zoneForNode(node);
    if (node.synthetic) {
        const QPointF anchor = laneAnchorForZone(zone);
        const double angle = stableUnit(node.id, 101) * qDegreesToRadians(360.0);
        const double ring = 0.10 + stableUnit(node.id, 113) * 0.18;
        return QPointF(anchor.x() + std::cos(angle) * ring,
                       anchor.y() + std::sin(angle) * ring);
    }
    if (layoutMode == QStringLiteral("radial_flow")) {
        const double angle = zoneAngle(zone) + (stableUnit(node.id, 17) - 0.5) * qDegreesToRadians(48.0);
        const double connectionPull = qBound(0.0, node.connections / 10.0, 1.0);
        const double radius = 0.28 + (1.0 - connectionPull) * 0.36 + stableUnit(node.id, 29) * 0.10;
        return QPointF(std::cos(angle) * radius, std::sin(angle) * radius);
    }
    if (layoutMode == QStringLiteral("timeline_flow")) {
        const double ageRatio = maxAge > 0.001 ? qBound(0.0, node.age / maxAge, 1.0) : 0.0;
        const double x = -0.76 + ageRatio * 1.52 + (stableUnit(node.id, 41) - 0.5) * 0.08;
        const double y = timelineYForZone(zone) + (stableUnit(node.id, 53) - 0.5) * 0.10;
        return QPointF(x, y);
    }
    if (layoutMode == QStringLiteral("orbit_flow")) {
        const QPointF hub = laneAnchorForZone(zone);
        const double angle = stableUnit(node.id, 67) * qDegreesToRadians(360.0);
        const double ring = 0.10 + stableUnit(node.id, 79) * 0.18 + qBound(0.0, node.salience / 10.0, 1.0) * 0.08;
        return QPointF(hub.x() + std::cos(angle) * ring, hub.y() + std::sin(angle) * ring);
    }
    return laneAnchorForZone(zone);
}

QPointF hubForZone(CognitiveZone zone, const QPointF &refHub, const QPointF &arbHub, const QPointF &expHub, int width)
{
    if (zone == CognitiveZone::Reflective)
        return refHub;
    if (zone == CognitiveZone::Expressive)
        return expHub;
    if (zone == CognitiveZone::TruthArbiter)
        return arbHub;
    return QPointF(width / 2.0, 45.0);
}

} // namespace

MemoryAtlasView::MemoryAtlasView(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(420, 300);
    setMouseTracking(true);
    setAutoFillBackground(false);
    // Initialize default bounds so camera is ready before nodes exist
    bounds_ = QRectF(-1.5, -1.5, 3.0, 3.0);

    auto *timer = new QTimer(this);
    timer->setInterval(80); // bounded live flow; avoids pegging CPU while preserving motion
    connect(timer, &QTimer::timeout, this, [this]() {
        if (!isVisible())
            return;

        bool changed = false;
        animationPhase_ += 0.04;
        if (animationPhase_ > 1.0)
            animationPhase_ -= 1.0;

        if (!nodes_.isEmpty() && (layoutMode_ != QStringLiteral("projection") || !activity_.isEmpty())) {
            physicsTick();
            changed = true;
        }
        if (!flowPulses_.isEmpty()) {
            QVector<FlowPulse> livePulses;
            livePulses.reserve(flowPulses_.size());
            for (FlowPulse pulse : flowPulses_) {
                pulse.age += 0.08;
                if (pulse.age < pulse.duration)
                    livePulses.append(pulse);
            }
            flowPulses_.swap(livePulses);
            changed = true;
        }

        if (changed || !activity_.isEmpty())
            update();
    });
    timer->start();
}

void MemoryAtlasView::setLandscape(const QJsonObject &landscape)
{
    const QString previousSelection = selectedId_;
    const QString incomingProjectionMethod =
        jsonString(landscape.value(QStringLiteral("projection")).toObject(), QStringLiteral("method"));
    const bool projectionMethodChanged =
        !projectionMethod_.isEmpty() &&
        !incomingProjectionMethod.isEmpty() &&
        incomingProjectionMethod != projectionMethod_;

    // Store existing physical state to prevent exploding on refresh
    QHash<QString, Node> existingState;
    for (const Node &n : nodes_) {
        existingState.insert(n.id, n);
    }

    nodes_.clear();
    edges_.clear();
    nodeIndex_.clear();
    selectedId_.clear();

    const QJsonArray nodesArr = landscape.value(QStringLiteral("nodes")).toArray();
    const qint64 nowMs = QDateTime::currentDateTimeUtc().toMSecsSinceEpoch();
    maxAge_ = 1.0;
    for (const QJsonValue &v : nodesArr) {
        double age = ageDaysFromTemporal(v.toObject(), nowMs);
        if (age > maxAge_) maxAge_ = age;
    }

    nodes_.reserve(nodesArr.size());
    for (const QJsonValue &value : nodesArr) {
        const QJsonObject object = value.toObject();
        Node node;
        node.id = jsonString(object, QStringLiteral("node_id"));
        if (node.id.isEmpty())
            continue;
        node.type = jsonString(object, QStringLiteral("node_type"));
        node.label = jsonString(object, QStringLiteral("label"));
        node.kind = jsonString(object, QStringLiteral("kind"));
        node.proposalKind = jsonString(object, QStringLiteral("proposal_kind"));
        node.somaticTag = jsonString(object, QStringLiteral("somatic_tag"));
        if (node.somaticTag.isEmpty()) {
            node.somaticTag = jsonString(object.value(QStringLiteral("somatic")).toObject(), QStringLiteral("somatic_tag"));
        }
        if (node.somaticTag.isEmpty()) {
            node.somaticTag = jsonString(object.value(QStringLiteral("affect")).toObject(), QStringLiteral("somatic_tag"));
        }

        node.modelId = jsonString(object, QStringLiteral("embedding_model_id"));
        if (node.modelId.isEmpty()) {
            node.modelId = jsonString(object.value(QStringLiteral("embedding")).toObject(), QStringLiteral("model_id"));
        }

        node.sourceLane = jsonString(object, QStringLiteral("source_lane"));

        node.emotion = jsonString(object, QStringLiteral("primary_emotion"));
        if (node.emotion.isEmpty()) {
            node.emotion = jsonString(object.value(QStringLiteral("affect")).toObject(), QStringLiteral("primary_emotion"));
        }
        if (node.emotion.isEmpty()) {
            node.emotion = jsonString(object.value(QStringLiteral("somatic")).toObject(), QStringLiteral("primary_emotion"));
        }
        node.salience = jsonDouble(object, QStringLiteral("salience"));
        node.confidence = jsonDouble(object, QStringLiteral("confidence_score"));
        node.timestampMs = eventTimestampMs(object);
        node.hasTemporalMetadata = hasTemporalMetadata(object);
        node.age = ageDaysFromTemporal(object, nowMs);
        node.connections = object.value(QStringLiteral("connection_count")).toInt();
        node.synthetic = false;
        const QString projectionGroup = jsonString(object, QStringLiteral("projection_group"));
        const QString projectionMethod = jsonString(object, QStringLiteral("projection_method"));
        const bool hasCoordinatePair = object.contains(QStringLiteral("x")) && object.contains(QStringLiteral("y"));
        const bool usableProjection =
            hasCoordinatePair &&
            projectionGroup != QStringLiteral("no-embedding") &&
            projectionMethod != QStringLiteral("none");
        node.hasProjection = usableProjection;
        if (node.hasProjection) {
            node.projectedX = jsonDouble(object, QStringLiteral("x"));
            node.projectedY = jsonDouble(object, QStringLiteral("y"));
        }
        node.raw = object;

        if (existingState.contains(node.id)) {
            const Node &oldNode = existingState.value(node.id);
            if (!projectionMethodChanged && oldNode.hasProjection && node.hasProjection) {
                node.projectedX = oldNode.projectedX;
                node.projectedY = oldNode.projectedY;
            }
            const bool projectionChanged =
                node.hasProjection != oldNode.hasProjection ||
                (node.hasProjection &&
                 (qAbs(node.projectedX - oldNode.projectedX) > 0.0001 ||
                  qAbs(node.projectedY - oldNode.projectedY) > 0.0001));
            if (projectionChanged && node.hasProjection) {
                if (layoutMode_ == QStringLiteral("projection")) {
                    node.x = node.projectedX;
                    node.y = node.projectedY;
                    node.vx = 0.0;
                    node.vy = 0.0;
                } else {
                    node.x = oldNode.x;
                    node.y = oldNode.y;
                    node.vx = oldNode.vx * 0.35;
                    node.vy = oldNode.vy * 0.35;
                }
            } else if (!node.hasProjection && oldNode.hasProjection) {
                if (layoutMode_ == QStringLiteral("projection")) {
                    // A backend fallback such as "no-embedding" is not semantic distance.
                    // Re-home it into the live layout instead of preserving a stale outlier.
                    const QPointF fallback = fallbackPositionForNodeId(node.id);
                    node.x = fallback.x();
                    node.y = fallback.y();
                    node.vx = 0.0;
                    node.vy = 0.0;
                } else {
                    node.x = oldNode.x;
                    node.y = oldNode.y;
                    node.vx = oldNode.vx * 0.35;
                    node.vy = oldNode.vy * 0.35;
                }
            } else {
                // Preserve local motion across ordinary polling refreshes.
                node.x = oldNode.x;
                node.y = oldNode.y;
                node.vx = oldNode.vx;
                node.vy = oldNode.vy;
            }
        } else {
            if (node.hasProjection) {
                node.x = node.projectedX;
                node.y = node.projectedY;
            } else {
                const QPointF fallback = fallbackPositionForNodeId(node.id);
                node.x = fallback.x();
                node.y = fallback.y();
            }
        }

        nodeIndex_.insert(node.id, nodes_.size());
        nodes_.append(node);
    }

    const QJsonArray edges = landscape.value(QStringLiteral("edges")).toArray();
    edges_.reserve(edges.size());
    for (const QJsonValue &value : edges) {
        const QJsonObject object = value.toObject();
        Edge edge;
        edge.source = jsonString(object, QStringLiteral("source_node_id"));
        edge.target = jsonString(object, QStringLiteral("target_node_id"));
        edge.kind = jsonString(object, QStringLiteral("kind"));
        edge.strength = jsonDouble(object, QStringLiteral("strength"), jsonDouble(object, QStringLiteral("confidence")));
        edge.raw = object;
        if (!nodeIndex_.contains(edge.source) || !nodeIndex_.contains(edge.target))
            continue;
        edges_.append(edge);
    }

    updateBounds();

    if (!previousSelection.isEmpty() && nodeIndex_.contains(previousSelection)) {
        selectedId_ = previousSelection;
    }

    if (!incomingProjectionMethod.isEmpty())
        projectionMethod_ = incomingProjectionMethod;

    baseNodeCount_ = nodes_.size();
    update();
}

void MemoryAtlasView::setActivity(const QJsonObject &activity)
{
    if (nodes_.size() > baseNodeCount_) {
        if (!selectedId_.isEmpty() && nodeIndex_.value(selectedId_, -1) >= baseNodeCount_)
            selectedId_.clear();
        nodes_.resize(baseNodeCount_);
        edges_.erase(std::remove_if(edges_.begin(), edges_.end(), [this](const Edge &edge) {
                         return !nodeIndex_.contains(edge.source) || !nodeIndex_.contains(edge.target) ||
                                nodeIndex_.value(edge.source) >= baseNodeCount_ ||
                                nodeIndex_.value(edge.target) >= baseNodeCount_;
                     }),
                     edges_.end());
        rebuildNodeIndex();
    }

    activity_.clear();
    flowPulses_.clear();
    const QJsonArray activeNodes = activity.value(QStringLiteral("active_nodes")).toArray();
    int activityOrder = 0;
    for (const QJsonValue &value : activeNodes) {
        const QJsonObject object = value.toObject();
        const QString nodeId = jsonString(object, QStringLiteral("node_id"));
        if (nodeId.isEmpty())
            continue;
        const int idx = ensureActivityNode(object, activityOrder++);
        Activity item;
        item.intensity = qBound(0.0, jsonDouble(object, QStringLiteral("intensity")), 1.0);
        item.eventCount = object.value(QStringLiteral("event_count")).toInt();
        const QString laneFromEvent = jsonString(object, QStringLiteral("source_lane"));
        item.source = laneFromEvent;
        if (item.source.isEmpty() && nodeIndex_.contains(nodeId))
            item.source = nodes_.at(nodeIndex_.value(nodeId)).sourceLane;
        if (item.source.isEmpty())
            item.source = jsonString(object, QStringLiteral("activation_source"));
        item.query = jsonString(object, QStringLiteral("query"));
        item.raw = object;
        activity_.insert(nodeId, item);
        if (idx >= 0 && idx < nodes_.size())
            nodes_[idx].raw = object;
    }

    struct OrderedEvent {
        qint64 timestamp = 0;
        int order = 0;
        QString nodeId;
        QString sourceLane;
        double intensity = 0.0;
    };

    QVector<OrderedEvent> orderedEvents;
    const QJsonArray events = activity.value(QStringLiteral("events")).toArray();
    orderedEvents.reserve(events.size());
    for (int i = 0; i < events.size(); ++i) {
        if (!events.at(i).isObject())
            continue;
        const QJsonObject object = events.at(i).toObject();
        const QString nodeId = jsonString(object, QStringLiteral("node_id"));
        if (nodeId.isEmpty())
            continue;
        const int idx = ensureActivityNode(object, activityOrder++);
        if (idx >= 0 && idx < nodes_.size()) {
            nodes_[idx].raw = object;
            Activity item = activity_.value(nodeId);
            item.intensity = qMax(item.intensity, qBound(0.0, jsonDouble(object, QStringLiteral("intensity"), 0.30), 1.0));
            item.eventCount = qMax(1, item.eventCount + 1);
            item.source = jsonString(object, QStringLiteral("source_lane"));
            if (item.source.isEmpty())
                item.source = jsonString(object, QStringLiteral("activation_source"));
            item.query = jsonString(object, QStringLiteral("query"));
            item.raw = object;
            activity_.insert(nodeId, item);
        }
        orderedEvents.append(OrderedEvent{
            eventTimestampMs(object),
            i,
            nodeId,
            jsonString(object, QStringLiteral("source_lane")),
            qBound(0.05, jsonDouble(object, QStringLiteral("intensity"), 0.32), 1.0),
        });
    }

    std::sort(orderedEvents.begin(), orderedEvents.end(), [](const OrderedEvent &a, const OrderedEvent &b) {
        if (a.timestamp == b.timestamp)
            return a.order < b.order;
        return a.timestamp < b.timestamp;
    });

    for (int i = 0; i + 1 < orderedEvents.size(); ++i) {
        const OrderedEvent &source = orderedEvents.at(i);
        const OrderedEvent &target = orderedEvents.at(i + 1);
        if (source.nodeId == target.nodeId)
            continue;
        if (!nodeIndex_.contains(source.nodeId) || !nodeIndex_.contains(target.nodeId))
            continue;
        FlowPulse pulse;
        pulse.sourceNodeId = source.nodeId;
        pulse.targetNodeId = target.nodeId;
        pulse.sourceLane = source.sourceLane.isEmpty() ? QStringLiteral("activity") : source.sourceLane;
        pulse.intensity = qBound(0.05, qMax(source.intensity, target.intensity), 1.0);
        pulse.duration = 1.10 + qMin(1.20, orderedEvents.size() * 0.06);
        flowPulses_.append(pulse);
        if (flowPulses_.size() >= 36)
            break;
    }
    updateBounds();
    update();
}

void MemoryAtlasView::resetView()
{
    zoom_ = 1.0;
    pan_ = QPointF();
    update();
}

void MemoryAtlasView::setShowEdges(bool showEdges)
{
    showEdges_ = showEdges;
    update();
}

void MemoryAtlasView::setColorMode(const QString &mode)
{
    colorMode_ = mode;
    update();
}

void MemoryAtlasView::setLayoutMode(const QString &mode)
{
    const QString normalized = mode.toLower().trimmed().replace(QChar(' '), QChar('_'));
    static const QSet<QString> supportedModes = {
        QStringLiteral("projection"),
        QStringLiteral("live_flow"),
        QStringLiteral("radial_flow"),
        QStringLiteral("timeline_flow"),
        QStringLiteral("orbit_flow"),
    };
    layoutMode_ = supportedModes.contains(normalized) ? normalized : QStringLiteral("live_flow");
    if (layoutMode_ == QStringLiteral("projection")) {
        for (Node &node : nodes_) {
            if (!node.hasProjection)
                continue;
            node.x = node.projectedX;
            node.y = node.projectedY;
            node.vx = 0.0;
            node.vy = 0.0;
        }
    } else {
        for (Node &node : nodes_) {
            node.vx *= 0.25;
            node.vy *= 0.25;
        }
    }
    updateBounds();
    update();
}

int MemoryAtlasView::nodeCount() const
{
    return nodes_.size();
}

int MemoryAtlasView::edgeCount() const
{
    return edges_.size();
}

int MemoryAtlasView::activityNodeCountForTest() const
{
    return activity_.size();
}

int MemoryAtlasView::flowPulseCountForTest() const
{
    return flowPulses_.size();
}

QString MemoryAtlasView::selectedNodeId() const
{
    return selectedId_;
}

bool MemoryAtlasView::selectNodeForTest(const QString &nodeId)
{
    const int index = nodeIndex_.value(nodeId, -1);
    if (index < 0)
        return false;
    selectNode(index);
    return true;
}

QPointF MemoryAtlasView::nodePositionForTest(const QString &nodeId) const
{
    const int index = nodeIndex_.value(nodeId, -1);
    if (index < 0)
        return QPointF();
    const Node &node = nodes_.at(index);
    return QPointF(node.x, node.y);
}

QPointF MemoryAtlasView::nodeProjectionForTest(const QString &nodeId) const
{
    const int index = nodeIndex_.value(nodeId, -1);
    if (index < 0)
        return QPointF();
    const Node &node = nodes_.at(index);
    return QPointF(node.projectedX, node.projectedY);
}

void MemoryAtlasView::advancePhysicsForTest(int ticks)
{
    for (int i = 0; i < qMax(0, ticks); ++i)
        physicsTick();
}

void MemoryAtlasView::mouseMoveEvent(QMouseEvent *event)
{
    if (panning_) {
        const QPoint delta = event->pos() - lastMouse_;
        pan_ += delta;
        lastMouse_ = event->pos();
        update();
        return;
    }

    const int index = nodeIndexAt(event->position());
    if (index >= 0) {
        const Node &node = nodes_.at(index);
        const QString displayKind = !node.proposalKind.isEmpty()
            ? node.proposalKind
            : (node.kind.isEmpty() ? node.type : node.kind);
        const QString temporalLine = node.hasTemporalMetadata
            ? QStringLiteral("\nage %1d").arg(node.age, 0, 'f', 3)
            : QStringLiteral("\nmissing temporal metadata");
        QToolTip::showText(event->globalPosition().toPoint(),
                           QStringLiteral("%1\n%2\n%3\nsalience %4, links %5%6%7")
                               .arg(node.id, node.label, displayKind)
                               .arg(node.salience, 0, 'f', 2)
                               .arg(node.connections)
                               .arg(activity_.contains(node.id)
                                   ? QStringLiteral("\nlive activity %1")
                                         .arg(activity_.value(node.id).intensity, 0, 'f', 2)
                                   : QString(),
                                    temporalLine),
                           this);
    }
}

void MemoryAtlasView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        const int index = nodeIndexAt(event->position());
        if (index >= 0) {
            selectNode(index);
            return;
        }
        panning_ = true;
        lastMouse_ = event->pos();
    }
    QWidget::mousePressEvent(event);
}

void MemoryAtlasView::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton)
        panning_ = false;
    QWidget::mouseReleaseEvent(event);
}

void MemoryAtlasView::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), QColor(Theme::bg));

    painter.setPen(QPen(QColor(Theme::line), 1, Qt::DotLine));
    constexpr int grid = 64;
    for (int x = grid; x < width(); x += grid)
        painter.drawLine(x, 0, x, height());
    for (int y = grid; y < height(); y += grid)
        painter.drawLine(0, y, width(), y);

    // Calculate fixed HUD positions (Screen Space)
    const QPointF refHub(width() * 0.15, 45.0);
    const QPointF arbHub(width() * 0.50, 45.0);
    const QPointF expHub(width() * 0.85, 45.0);

    // Reflective Lens
    painter.setPen(QPen(QColor(Theme::green), 2));
    painter.setBrush(QColor(0, 212, 170, 40));
    painter.drawEllipse(refHub, 30, 30);
    painter.setPen(QColor(Theme::fg));
    painter.drawText(QRectF(refHub.x() - 60, refHub.y() + 35, 120, 20), Qt::AlignCenter, QStringLiteral("REFLECTIVE\nCONTEXT"));

    // Truth Arbiter Lens
    painter.setPen(QPen(QColor(QStringLiteral("#22d3ee")), 2));
    painter.setBrush(QColor(34, 211, 238, 40));
    painter.drawEllipse(arbHub, 30, 30);
    painter.setPen(QColor(Theme::fg));
    painter.drawText(QRectF(arbHub.x() - 60, arbHub.y() + 35, 120, 20), Qt::AlignCenter, QStringLiteral("TRUTH\nARBITER"));

    // Expressive Lens
    painter.setPen(QPen(QColor(Theme::red), 2));
    painter.setBrush(QColor(255, 95, 87, 40)); // Theme::red with alpha
    painter.drawEllipse(expHub, 30, 30);
    painter.setPen(QColor(Theme::fg));
    painter.drawText(QRectF(expHub.x() - 60, expHub.y() + 35, 120, 20), Qt::AlignCenter, QStringLiteral("EXPRESSIVE\nCONTEXT"));

    // Draw Activity Beams FIRST so they are beneath the hubs and nodes
    for (auto it = activity_.begin(); it != activity_.end(); ++it) {
        if (!nodeIndex_.contains(it.key())) continue;
        const Node &node = nodes_.at(nodeIndex_.value(it.key()));
        const Activity &act = it.value();

        CognitiveZone srcZone = zoneForLane(act.source);
        if (srcZone == CognitiveZone::Unknown)
            srcZone = zoneForNode(node);
        QPointF hub = hubForZone(srcZone, refHub, arbHub, expHub, width());
        QColor beamColor = colorForZone(srcZone);

        beamColor.setAlphaF(qBound(0.1, act.intensity * 0.8, 0.9));
        painter.setPen(QPen(beamColor, 2.0 + act.intensity * 4.0, Qt::DashLine));
        painter.drawLine(hub, nodeToView(node));
    }

    if (nodes_.isEmpty()) {
        painter.setPen(QColor(Theme::muted));
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("No memory nodes loaded"));
        return;
    }

    if (showEdges_) {
        for (int i = 0; i < edges_.size(); ++i) {
            const Edge &edge = edges_.at(i);
            const Node &source = nodes_.at(nodeIndex_.value(edge.source));
            const Node &target = nodes_.at(nodeIndex_.value(edge.target));

            const CognitiveZone sZone = zoneForNode(source);
            const CognitiveZone tZone = zoneForNode(target);
            const bool crossLane = sZone != tZone && sZone != CognitiveZone::Unknown && tZone != CognitiveZone::Unknown;

            QColor color = crossLane
                ? QColor(Theme::pink) // Highlight cross-lane bridging
                : edge.kind == QStringLiteral("distilled_from")
                ? QColor(Theme::amber)
                : edge.kind == QStringLiteral("proposal_evidence")
                ? QColor(QStringLiteral("#22d3ee"))
                : QColor(Theme::blue);
            color.setAlphaF(qBound(0.10, edge.strength * 0.65, 0.80));
            painter.setPen(QPen(color, qMax(1.0, edge.strength * 3.0)));
            const QLineF line(nodeToView(source), nodeToView(target));
            painter.drawLine(line);

            const bool selectedEdge = source.id == selectedId_ || target.id == selectedId_;
            if (selectedEdge || edge.strength >= 0.45 || crossLane) {
                const double t = std::fmod(animationPhase_ + i * 0.137, 1.0);
                QColor pulseColor = color.lighter(150);
                pulseColor.setAlpha(selectedEdge ? 235 : 150);
                painter.setPen(Qt::NoPen);
                painter.setBrush(pulseColor);
                painter.drawEllipse(line.pointAt(t), (selectedEdge || crossLane) ? 4.2 : 2.7, (selectedEdge || crossLane) ? 4.2 : 2.7);
            }
        }
    }

    for (const FlowPulse &pulse : flowPulses_) {
        const int sourceIndex = nodeIndex_.value(pulse.sourceNodeId, -1);
        const int targetIndex = nodeIndex_.value(pulse.targetNodeId, -1);
        if (sourceIndex < 0 || targetIndex < 0)
            continue;
        const Node &source = nodes_.at(sourceIndex);
        const Node &target = nodes_.at(targetIndex);
        const QPointF a = nodeToView(source);
        const QPointF b = nodeToView(target);
        const double progress = qBound(0.0, pulse.age / qMax(0.01, pulse.duration), 1.0);
        const double fade = qBound(0.05, 1.0 - progress, 1.0);
        QColor streamColor = colorForZone(zoneForLane(pulse.sourceLane));
        streamColor.setAlphaF(qBound(0.12, fade * pulse.intensity * 0.86, 0.90));

        QPainterPath path(a);
        const QPointF midpoint = (a + b) * 0.5;
        const QPointF normal(-(b.y() - a.y()) * 0.10, (b.x() - a.x()) * 0.10);
        const QPointF control = midpoint + normal;
        path.quadTo(control, b);
        painter.setPen(QPen(streamColor, 1.5 + pulse.intensity * 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(path);

        const QPointF head = path.pointAtPercent(qBound(0.0, 0.18 + progress * 0.74, 1.0));
        painter.setPen(Qt::NoPen);
        painter.setBrush(streamColor.lighter(135));
        painter.drawEllipse(head, 3.0 + pulse.intensity * 5.0, 3.0 + pulse.intensity * 5.0);
    }

    for (const Node &node : nodes_) {
        const QPointF center = nodeToView(node);
        const double radius = nodeRadius(node);
        QColor color = colorForNode(node);

        const CognitiveZone zone = zoneForNode(node);
        if (zone == CognitiveZone::Reflective || zone == CognitiveZone::Expressive) {
            QColor glowColor = (zone == CognitiveZone::Reflective) ? QColor(Theme::green) : QColor(Theme::red);
            glowColor.setAlpha(40);
            painter.setPen(Qt::NoPen);
            painter.setBrush(glowColor);
            painter.drawEllipse(center, radius + 8.0, radius + 8.0);
        }

        const bool active = activity_.contains(node.id);
        if (active) {
            const Activity pulseActivity = activity_.value(node.id);
            const double pulse = 1.0 + 0.16 * qSin(animationPhase_ * M_PI * 2.0);
            CognitiveZone activeZone = zoneForLane(pulseActivity.source);
            if (activeZone == CognitiveZone::Unknown)
                activeZone = zoneForNode(node);
            QColor activityColor = colorForZone(activeZone);
            activityColor.setAlphaF(qBound(0.20, pulseActivity.intensity * 0.70, 0.88));
            painter.setPen(QPen(activityColor, 2.0 + pulseActivity.intensity * 3.0));
            painter.setBrush(Qt::NoBrush);
            painter.drawEllipse(center,
                                (radius + 10.0 + pulseActivity.intensity * 10.0) * pulse,
                                (radius + 10.0 + pulseActivity.intensity * 10.0) * pulse);
        }
        if (!node.hasTemporalMetadata) {
            QColor missingTimeColor(Theme::amber);
            missingTimeColor.setAlpha(220);
            painter.setPen(QPen(missingTimeColor, 2.0));
            painter.drawLine(QPointF(center.x() - radius * 0.62, center.y() - radius * 0.62),
                             QPointF(center.x() + radius * 0.62, center.y() + radius * 0.62));
            painter.drawLine(QPointF(center.x() - radius * 0.62, center.y() + radius * 0.62),
                             QPointF(center.x() + radius * 0.62, center.y() - radius * 0.62));
        }
        if (node.id == selectedId_) {
            const double pulse = 1.0 + 0.18 * qSin(animationPhase_ * M_PI * 2.0);
            painter.setPen(QPen(QColor(Theme::fg), 3));
            QColor halo = color.lighter(135);
            halo.setAlpha(155);
            painter.setBrush(halo);
            painter.drawEllipse(center, (radius + 7.0) * pulse, (radius + 7.0) * pulse);
        }
        painter.setPen(QPen(QColor(QStringLiteral("#071018")), 1.2));
        painter.setBrush(color);
        if (node.type == QStringLiteral("context_proposal")) {
            QPainterPath star;
            constexpr int points = 10;
            for (int i = 0; i < points; ++i) {
                const double angle = -M_PI / 2.0 + i * M_PI / 5.0;
                const double r = (i % 2 == 0) ? radius * 1.18 : radius * 0.52;
                const QPointF p(center.x() + qCos(angle) * r, center.y() + qSin(angle) * r);
                if (i == 0)
                    star.moveTo(p);
                else
                    star.lineTo(p);
            }
            star.closeSubpath();
            painter.drawPath(star);
        } else if (node.type == QStringLiteral("memory")) {
            const QRectF diamond(center.x() - radius, center.y() - radius, radius * 2.0, radius * 2.0);
            QPolygonF poly;
            poly << QPointF(diamond.center().x(), diamond.top())
                 << QPointF(diamond.right(), diamond.center().y())
                 << QPointF(diamond.center().x(), diamond.bottom())
                 << QPointF(diamond.left(), diamond.center().y());
            painter.drawPolygon(poly);
        } else {
            painter.drawEllipse(center, radius, radius);
        }
    }

    painter.setPen(QColor(Theme::muted));
    painter.drawText(QRect(12, height() - 30, width() - 24, 20),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     QStringLiteral("%1 nodes, %2 edges, %3 firing. Wheel zooms; drag empty space pans; click nodes for detail.")
                         .arg(nodes_.size())
                         .arg(edges_.size())
                         .arg(activity_.size()));
    drawLegend(painter);

    // Reflective Lens
    painter.setPen(QPen(QColor(Theme::green), 2));
    painter.setBrush(QColor(0, 212, 170, 40));
    painter.drawEllipse(refHub, 30, 30);
    painter.setPen(QColor(Theme::fg));
    painter.drawText(QRectF(refHub.x() - 60, refHub.y() + 35, 120, 20), Qt::AlignCenter, QStringLiteral("REFLECTIVE\nCONTEXT"));

    // Truth Arbiter Lens
    painter.setPen(QPen(QColor(QStringLiteral("#22d3ee")), 2));
    painter.setBrush(QColor(34, 211, 238, 40));
    painter.drawEllipse(arbHub, 30, 30);
    painter.setPen(QColor(Theme::fg));
    painter.drawText(QRectF(arbHub.x() - 60, arbHub.y() + 35, 120, 20), Qt::AlignCenter, QStringLiteral("TRUTH\nARBITER"));

    // Expressive Lens
    painter.setPen(QPen(QColor(Theme::red), 2));
    painter.setBrush(QColor(255, 95, 87, 40)); // Theme::red with alpha
    painter.drawEllipse(expHub, 30, 30);
    painter.setPen(QColor(Theme::fg));
    painter.drawText(QRectF(expHub.x() - 60, expHub.y() + 35, 120, 20), Qt::AlignCenter, QStringLiteral("EXPRESSIVE\nCONTEXT"));
}

void MemoryAtlasView::wheelEvent(QWheelEvent *event)
{
    const double step = event->angleDelta().y() > 0 ? 1.12 : 0.89;
    zoom_ = qBound(0.35, zoom_ * step, 8.0);
    update();
}

QPointF MemoryAtlasView::nodeToView(const Node &node) const
{
    return normalizedToView(node.x, node.y);
}

QPointF MemoryAtlasView::normalizedToView(double x, double y) const
{
    const double margin = 34.0;
    const double availableWidth = qMax(1.0, width() - margin * 2.0);
    const double availableHeight = qMax(1.0, height() - margin * 2.0);
    const double bx = bounds_.width() <= 0.0 ? 0.5 : (x - bounds_.left()) / bounds_.width();
    const double by = bounds_.height() <= 0.0 ? 0.5 : (y - bounds_.top()) / bounds_.height();
    const QPointF base(margin + bx * availableWidth,
                       margin + (1.0 - by) * availableHeight);
    const QPointF center(width() / 2.0, height() / 2.0);
    return center + (base - center) * zoom_ + pan_;
}

double MemoryAtlasView::nodeRadius(const Node &node) const
{
    const double salience = qBound(0.0, node.salience, 10.0);
    const double links = qMin(6, qMax(0, node.connections));
    return 5.0 + salience * 1.2 + links * 0.8;
}

QColor MemoryAtlasView::colorForNode(const Node &node) const
{
    QColor color;
    if (colorMode_ == QStringLiteral("lane")) {
        const CognitiveZone zone = zoneForNode(node);
        if (zone == CognitiveZone::Reflective)
            color = QColor(Theme::green);
        else if (zone == CognitiveZone::Expressive)
            color = QColor(Theme::red);
        else if (zone == CognitiveZone::TruthArbiter)
            color = QColor(QStringLiteral("#22d3ee")); // Cyan for Truth Arbiter / Proposals
        else if (zone == CognitiveZone::Database)
            color = QColor(Theme::amber);
        else
            color = QColor(Theme::muted);
    } else if (colorMode_ == QStringLiteral("node_type")) {
        color = node.type == QStringLiteral("memory")
            ? QColor(Theme::amber)
            : node.type == QStringLiteral("context_proposal") ? QColor(QStringLiteral("#22d3ee")) : QColor(Theme::green);
    } else if (colorMode_ == QStringLiteral("emotion") && !node.emotion.isEmpty()) {
        color = paletteColor(node.emotion);
    } else if (colorMode_ == QStringLiteral("somatic_tag") && !node.somaticTag.isEmpty()) {
        color = paletteColor(node.somaticTag);
    } else if (colorMode_ == QStringLiteral("embedding_model") && !node.modelId.isEmpty()) {
        color = paletteColor(node.modelId);
    } else if (colorMode_ == QStringLiteral("salience")) {
        const int channel = qBound(40, static_cast<int>(80 + node.salience * 28), 255);
        color = QColor(channel, 160, 255 - qMin(channel / 2, 160));
    } else {
        color = paletteColor(!node.proposalKind.isEmpty() ? node.proposalKind : (node.kind.isEmpty() ? node.type : node.kind));
    }

    // Apply age-based opacity (older nodes are more transparent, but keep a minimum opacity of 0.4)
    if (maxAge_ > 1.0 && node.age > 0) {
        const double ageRatio = qBound(0.0, node.age / maxAge_, 1.0);
        color.setAlphaF(1.0 - (ageRatio * 0.6));
    }

    return color;
}

QColor MemoryAtlasView::colorForText() const
{
    return QColor(Theme::fg);
}

int MemoryAtlasView::nodeIndexAt(const QPointF &pos) const
{
    int bestIndex = -1;
    double bestDistance = 1.0e9;
    for (int i = 0; i < nodes_.size(); ++i) {
        const Node &node = nodes_.at(i);
        const QPointF center = nodeToView(node);
        const double distance = QLineF(pos, center).length();
        const double radius = nodeRadius(node) + 8.0;
        if (distance <= radius && distance < bestDistance) {
            bestDistance = distance;
            bestIndex = i;
        }
    }
    return bestIndex;
}

void MemoryAtlasView::physicsTick()
{
    if (nodes_.isEmpty())
        return;

    const bool pinnedProjection = layoutMode_ == QStringLiteral("projection");
    const double damping = 0.82;
    const double projectionHomeStrength = 0.045;
    const double alternativeProjectionHintStrength = 0.006;
    const double alternativeHomeStrength = 0.038;
    const double projectedLaneStrength = 0.004;
    const double laneStrength = 0.025;
    const double activeLaneStrength = 0.010;
    const double repulsionStrength = 0.00035;
    const double springStrength = 0.014;
    const double idealSpringLength = 0.15;
    const double maxProjectedDisplacement = 0.42;
    const double maxVelocity = 0.035;

    for (Node &n : nodes_) {
        n.fx = 0.0;
        n.fy = 0.0;

        if (n.hasProjection && pinnedProjection) {
            n.x = n.projectedX;
            n.y = n.projectedY;
            n.vx = 0.0;
            n.vy = 0.0;
            continue;
        }

        CognitiveZone zone = zoneForNode(n);
        QPointF laneAnchor = laneAnchorForZone(zone);
        const QPointF layoutHome = flowHomeForNode(n, layoutMode_, maxAge_);

        if (layoutMode_ != QStringLiteral("live_flow")) {
            n.fx += (layoutHome.x() - n.x) * alternativeHomeStrength;
            n.fy += (layoutHome.y() - n.y) * alternativeHomeStrength;
            if (n.hasProjection) {
                n.fx += (n.projectedX - n.x) * alternativeProjectionHintStrength;
                n.fy += (n.projectedY - n.y) * alternativeProjectionHintStrength;
            }
        } else if (n.hasProjection) {
            n.fx += (n.projectedX - n.x) * projectionHomeStrength;
            n.fy += (n.projectedY - n.y) * projectionHomeStrength;
            n.fx += (laneAnchor.x() - n.x) * projectedLaneStrength;
            n.fy += (laneAnchor.y() - n.y) * projectedLaneStrength;
        } else {
            n.fx += (laneAnchor.x() - n.x) * laneStrength;
            n.fy += (laneAnchor.y() - n.y) * laneStrength;
        }

        // Activity may animate the live-flow layout, but projection-home and displacement
        // clamps below keep it from tearing the map apart on each activity refresh.
        if (activity_.contains(n.id)) {
            CognitiveZone actZone = zoneForLane(activity_.value(n.id).source);
            if (actZone == CognitiveZone::Unknown)
                actZone = zoneForNode(n);
            QPointF activeAnchor = layoutMode_ == QStringLiteral("live_flow")
                ? laneAnchorForZone(actZone)
                : flowHomeForNode(n, layoutMode_, maxAge_);
            n.fx += (activeAnchor.x() - n.x) * activeLaneStrength;
            n.fy += (activeAnchor.y() - n.y) * activeLaneStrength;
        }
    }

    // Repulsion (O(N^2) is fine for N < 1000 in C++)
    for (int i = 0; i < nodes_.size(); ++i) {
        for (int j = i + 1; j < nodes_.size(); ++j) {
            Node &a = nodes_[i];
            Node &b = nodes_[j];
            if (pinnedProjection && a.hasProjection && b.hasProjection)
                continue;
            double dx = a.x - b.x;
            double dy = a.y - b.y;
            double distSq = dx*dx + dy*dy;
            if (distSq < 0.001) distSq = 0.001; // Avoid divide by zero
            if (distSq < 0.3) { // Local repulsion only
                double force = repulsionStrength / distSq;
                a.fx += dx * force;
                a.fy += dy * force;
                b.fx -= dx * force;
                b.fy -= dy * force;
            }
        }
    }

    // Springs (Edges)
    for (const Edge &e : edges_) {
        int srcIdx = nodeIndex_.value(e.source, -1);
        int tgtIdx = nodeIndex_.value(e.target, -1);
        if (srcIdx < 0 || tgtIdx < 0) continue;
        Node &a = nodes_[srcIdx];
        Node &b = nodes_[tgtIdx];
        if (pinnedProjection && a.hasProjection && b.hasProjection)
            continue;

        double dx = b.x - a.x;
        double dy = b.y - a.y;
        double dist = std::sqrt(dx*dx + dy*dy);
        if (dist < 0.001) dist = 0.001;

        double force = (dist - idealSpringLength) * springStrength * e.strength;
        double fx = (dx / dist) * force;
        double fy = (dy / dist) * force;

        a.fx += fx;
        a.fy += fy;
        b.fx -= fx;
        b.fy -= fy;
    }

    // Integrate
    for (Node &n : nodes_) {
        if (n.hasProjection && pinnedProjection) {
            n.x = n.projectedX;
            n.y = n.projectedY;
            n.vx = 0.0;
            n.vy = 0.0;
            continue;
        }
        n.vx = (n.vx + n.fx) * damping;
        n.vy = (n.vy + n.fy) * damping;
        const double velocity = std::sqrt(n.vx * n.vx + n.vy * n.vy);
        if (velocity > maxVelocity) {
            const double scale = maxVelocity / velocity;
            n.vx *= scale;
            n.vy *= scale;
        }
        n.x += n.vx;
        n.y += n.vy;
        if (n.hasProjection && layoutMode_ == QStringLiteral("live_flow")) {
            const double dx = n.x - n.projectedX;
            const double dy = n.y - n.projectedY;
            const double dist = std::sqrt(dx * dx + dy * dy);
            if (dist > maxProjectedDisplacement) {
                const double scale = maxProjectedDisplacement / dist;
                n.x = n.projectedX + dx * scale;
                n.y = n.projectedY + dy * scale;
                n.vx *= 0.2;
                n.vy *= 0.2;
            }
        }
    }

    updateBounds();
}

void MemoryAtlasView::updateBounds()
{
    if (nodes_.isEmpty()) {
        return;
    }

    // Calculate actual bounds of current physics frame
    double minX = nodes_.first().x;
    double maxX = nodes_.first().x;
    double minY = nodes_.first().y;
    double maxY = nodes_.first().y;
    for (const Node &node : nodes_) {
        minX = qMin(minX, node.x);
        maxX = qMax(maxX, node.x);
        minY = qMin(minY, node.y);
        maxY = qMax(maxY, node.y);
    }

    // Ensure the anchors are always within the bounds so the view doesn't jump wildly
    minX = qMin(minX, -0.6);
    maxX = qMax(maxX, 0.6);
    minY = qMin(minY, -0.6);
    maxY = qMax(maxY, 0.4);

    if (qFuzzyCompare(minX, maxX)) {
        minX -= 1.0;
        maxX += 1.0;
    }
    if (qFuzzyCompare(minY, maxY)) {
        minY -= 1.0;
        maxY += 1.0;
    }

    const double padX = (maxX - minX) * 0.15;
    const double padY = (maxY - minY) * 0.15;

    QRectF targetBounds(QPointF(minX - padX, minY - padY), QPointF(maxX + padX, maxY + padY));

    // Smoothly interpolate the camera to track the physics
    bounds_.setLeft(bounds_.left() + (targetBounds.left() - bounds_.left()) * 0.1);
    bounds_.setRight(bounds_.right() + (targetBounds.right() - bounds_.right()) * 0.1);
    bounds_.setTop(bounds_.top() + (targetBounds.top() - bounds_.top()) * 0.1);
    bounds_.setBottom(bounds_.bottom() + (targetBounds.bottom() - bounds_.bottom()) * 0.1);
}

void MemoryAtlasView::selectNode(int index)
{
    if (index < 0 || index >= nodes_.size())
        return;
    selectedId_ = nodes_.at(index).id;
    emit nodeSelected(nodes_.at(index).raw);
    update();
}

void MemoryAtlasView::rebuildNodeIndex()
{
    nodeIndex_.clear();
    for (int i = 0; i < nodes_.size(); ++i)
        nodeIndex_.insert(nodes_.at(i).id, i);
}

int MemoryAtlasView::ensureActivityNode(const QJsonObject &event, int order)
{
    const QString nodeId = jsonString(event, QStringLiteral("node_id"));
    if (nodeId.isEmpty())
        return -1;

    const int existing = nodeIndex_.value(nodeId, -1);
    if (existing >= 0)
        return existing;

    Node node;
    node.id = nodeId;
    node.type = QStringLiteral("activity");
    node.label = compactActivityLabel(event);
    node.kind = jsonString(event, QStringLiteral("event_kind"));
    if (node.kind.isEmpty())
        node.kind = QStringLiteral("event");
    node.sourceLane = jsonString(event, QStringLiteral("source_lane"));
    if (node.sourceLane.isEmpty())
        node.sourceLane = jsonString(event, QStringLiteral("activation_source"));
    node.salience = qBound(1.0, jsonDouble(event, QStringLiteral("intensity"), 0.25) * 6.0, 7.0);
    node.confidence = jsonDouble(event, QStringLiteral("confidence_score"), jsonDouble(event, QStringLiteral("intensity"), 0.25));
    node.timestampMs = eventTimestampMs(event);
    node.hasTemporalMetadata = hasTemporalMetadata(event);
    node.age = ageDaysFromTemporal(event, QDateTime::currentDateTimeUtc().toMSecsSinceEpoch());
    node.connections = 0;
    node.synthetic = true;
    node.raw = event;

    const QPointF home = flowHomeForNode(node, layoutMode_, maxAge_);
    node.x = home.x() + (stableUnit(node.id, 127) - 0.5) * 0.04;
    node.y = home.y() + (stableUnit(node.id, 139) - 0.5) * 0.04;
    node.projectedX = node.x;
    node.projectedY = node.y;
    node.vx = (stableUnit(node.id, 151) - 0.5) * 0.008 + order * 0.0001;
    node.vy = (stableUnit(node.id, 163) - 0.5) * 0.008;

    const int idx = nodes_.size();
    nodeIndex_.insert(node.id, idx);
    nodes_.append(node);
    return idx;
}

void MemoryAtlasView::drawLegend(QPainter &painter)
{
    const QRectF box(width() - 230, 12, 216, 96);
    painter.setPen(QColor(Theme::line));
    painter.setBrush(QColor(Theme::panel));
    painter.drawRoundedRect(box, 6, 6);

    QFont legendFont = font();
    legendFont.setPointSize(qMax(8, legendFont.pointSize() - 1));
    painter.setFont(legendFont);
    painter.setPen(QColor(Theme::fg));
    painter.drawText(QRectF(box.left() + 10, box.top() + 6, box.width() - 20, 18),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     QStringLiteral("Atlas Cues"));

    struct LegendRow {
        QString label;
        QColor color;
        bool diamond;
    };
    const QVector<LegendRow> rows = {
        {QStringLiteral("episode"), QColor(Theme::green), false},
        {QStringLiteral("distilled memory"), QColor(Theme::amber), true},
        {QStringLiteral("context bridge"), QColor(Theme::pink), false},
        {QStringLiteral("reflective process"), QColor(Theme::green), false},
        {QStringLiteral("expressive signal"), QColor(Theme::red), false},
        {QStringLiteral("truth arbiter"), QColor(QStringLiteral("#22d3ee")), false},
    };
    for (int i = 0; i < rows.size(); ++i) {
        const LegendRow &row = rows.at(i);
        const QPointF center(box.left() + 18, box.top() + 32 + i * 14);
        painter.setPen(Qt::NoPen);
        painter.setBrush(row.color);
        if (row.diamond) {
            QPolygonF poly;
            poly << QPointF(center.x(), center.y() - 4)
                 << QPointF(center.x() + 4, center.y())
                 << QPointF(center.x(), center.y() + 4)
                 << QPointF(center.x() - 4, center.y());
            painter.drawPolygon(poly);
        } else {
            painter.drawEllipse(center, 4, 4);
        }
        painter.setPen(QColor(Theme::muted));
        painter.drawText(QRectF(center.x() + 12, center.y() - 7, box.width() - 40, 14),
                         Qt::AlignLeft | Qt::AlignVCenter,
                         row.label);
    }
}
