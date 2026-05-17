#include "widgets/MemoryConstellation3D.h"
#include "Theme.h"

#include <QDateTime>
#include <QJsonArray>
#include <QMouseEvent>
#include <QOpenGLContext>
#include <QTimer>
#include <QVector3D>
#include <QWheelEvent>
#include <QtMath>
#include <cmath>
#include <algorithm>

namespace {

QColor paletteColor(const QString &key)
{
    static const QVector<QColor> colors = {
        QColor(0x00, 0xd4, 0xaa), QColor(0x7c, 0x83, 0xff),
        QColor(0xff, 0x6b, 0x9d), QColor(0xff, 0xaa, 0x00),
        QColor(0x58, 0xd7, 0xff), QColor(0x9b, 0xe5, 0x64),
        QColor(0xf2, 0x8f, 0x3b), QColor(0xd6, 0xa7, 0xff),
    };
    uint hash = qHash(key);
    return colors.at(static_cast<int>(hash % colors.size()));
}
QString laneBucket(const QString &lane)
{
    const QString value = lane.toLower().trimmed();
    if (value.contains(QStringLiteral("reflective")))
        return QStringLiteral("reflective");
    if (value.contains(QStringLiteral("creative")) || value.contains(QStringLiteral("idea")))
        return QStringLiteral("creative");
    if (value.contains(QStringLiteral("executive")) || value.contains(QStringLiteral("truth")) || value.contains(QStringLiteral("arbiter")))
        return QStringLiteral("executive");
    if (value.contains(QStringLiteral("expressive")))
        return QStringLiteral("expressive");
    return QStringLiteral("shared");
}

qint64 eventTimestampMs(const QJsonObject &event)
{
    const QJsonValue stamped = event.value(QStringLiteral("temporal_timestamp_ms"));
    if (stamped.isDouble())
        return static_cast<qint64>(stamped.toDouble());

    const QString timestamp = event.value(QStringLiteral("timestamp")).toString();
    if (!timestamp.isEmpty()) {
        QDateTime parsed = QDateTime::fromString(timestamp, Qt::ISODateWithMs);
        if (!parsed.isValid())
            parsed = QDateTime::fromString(timestamp, Qt::ISODate);
        if (parsed.isValid())
            return parsed.toMSecsSinceEpoch();
    }

    const QStringList fallbackKeys = {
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
    for (const QString &key : fallbackKeys) {
        const QString value = event.value(key).toString();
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

double stableUnit(const QString &id, uint salt)
{
    return (qHash(id, salt) % 10000) / 10000.0;
}

QVector3D laneHomeForSyntheticNode(const QString &lane, const QString &id)
{
    const QString bucket = laneBucket(lane);
    double x = 2.8;
    if (bucket == QStringLiteral("reflective"))
        x = -3.2;
    else if (bucket == QStringLiteral("creative"))
        x = -1.6;
    else if (bucket == QStringLiteral("executive"))
        x = 0.0;
    else if (bucket == QStringLiteral("expressive"))
        x = 1.6;

    const double y = 2.25 + (stableUnit(id, 17) - 0.5) * 0.55;
    const double z = -0.35 - stableUnit(id, 29) * 0.7;
    return QVector3D(static_cast<float>(x + (stableUnit(id, 41) - 0.5) * 0.4),
                     static_cast<float>(y),
                     static_cast<float>(z));
}

double zForAge(double ageDays, double maxAgeDays, bool hasTime, const QString &id)
{
    if (!hasTime)
        return -3.25 - stableUnit(id, 211) * 0.65;
    return -qBound(0.0, ageDays / qMax(maxAgeDays, 1.0), 1.25) * 3.0;
}

} // namespace

MemoryConstellation3D::MemoryConstellation3D(QWidget *parent)
    : QOpenGLWidget(parent)
{
    setMinimumSize(300, 250);
    setMouseTracking(true);
    flowTimer_ = new QTimer(this);
    connect(flowTimer_, &QTimer::timeout, this, &MemoryConstellation3D::tickFlowAnimation);
    flowTimer_->setInterval(40);
    flowTimer_->start();
}

MemoryConstellation3D::~MemoryConstellation3D() = default;

void MemoryConstellation3D::setLandscape(const QJsonObject &landscape)
{
    const QJsonValue prevSelected = selectedId_;
    nodes_.clear();
    edges_.clear();
    nodeIndex_.clear();
    maxAge_ = 1.0;
    const qint64 nowMs = QDateTime::currentDateTimeUtc().toMSecsSinceEpoch();

    const QJsonArray nodesArr = landscape.value(QStringLiteral("nodes")).toArray();
    for (const QJsonValue &v : nodesArr) {
        const double ageDays = ageDaysFromTemporal(v.toObject(), nowMs);
        if (ageDays > maxAge_)
            maxAge_ = ageDays;
    }

    for (const QJsonValue &value : nodesArr) {
        const QJsonObject obj = value.toObject();
        Node3D node;
        node.id = obj.value(QStringLiteral("node_id")).toString();
        if (node.id.isEmpty()) continue;
        node.type = obj.value(QStringLiteral("node_type")).toString();
        node.label = obj.value(QStringLiteral("label")).toString();
        node.kind = obj.value(QStringLiteral("kind")).toString();
        node.sourceLane = obj.value(QStringLiteral("source_lane")).toString();
        node.somaticTag = obj.value(QStringLiteral("somatic_tag")).toString();
        node.embeddingModel = obj.value(QStringLiteral("embedding_model")).toString();
        node.emotion = obj.value(QStringLiteral("primary_emotion")).toString();
        node.salience = obj.value(QStringLiteral("salience")).toDouble();
        node.timestampMs = eventTimestampMs(obj);
        node.hasTemporalMetadata = hasTemporalMetadata(obj);
        node.age = ageDaysFromTemporal(obj, nowMs);
        node.connections = obj.value(QStringLiteral("connection_count")).toInt();
        node.active = false;
        node.synthetic = false;
        node.pulseIntensity = 0.0;
        node.pulseSourceLane.clear();

        // Position: x,y from projection, z from age
        const bool hasProj = obj.contains(QStringLiteral("x")) && obj.contains(QStringLiteral("y"));
        if (hasProj) {
            node.x = obj.value(QStringLiteral("x")).toDouble() * 3.0;
            node.y = obj.value(QStringLiteral("y")).toDouble() * 3.0;
        } else {
            const uint hash = qHash(node.id);
            node.x = ((hash % 1000) / 1000.0 - 0.5) * 4.0;
            node.y = (((hash / 1000) % 1000) / 1000.0 - 0.5) * 4.0;
        }
        // Z-axis = temporal distance: recent/current activity near the camera,
        // older memory farther back, and missing-time records behind the flow.
        node.z = zForAge(node.age, maxAge_, node.hasTemporalMetadata, node.id);

        node.raw = obj;
        nodeIndex_[node.id] = nodes_.size();
        nodes_.append(node);
    }

    const QJsonArray edgesArr = landscape.value(QStringLiteral("edges")).toArray();
    for (const QJsonValue &value : edgesArr) {
        const QJsonObject obj = value.toObject();
        const QString src = obj.value(QStringLiteral("source_node_id")).toString();
        const QString tgt = obj.value(QStringLiteral("target_node_id")).toString();
        int si = nodeIndex_.value(src, -1);
        int ti = nodeIndex_.value(tgt, -1);
        if (si < 0 || ti < 0) continue;
        Edge3D edge;
        edge.source = si;
        edge.target = ti;
        edge.strength = obj.value(QStringLiteral("strength")).toDouble(
            obj.value(QStringLiteral("confidence")).toDouble(0.3));
        edges_.append(edge);
    }

    if (!prevSelected.toString().isEmpty() && nodeIndex_.contains(prevSelected.toString()))
        selectedId_ = prevSelected.toString();

    baseNodeCount_ = nodes_.size();
    flowPulses_.clear();
    update();
}

void MemoryConstellation3D::setActivity(const QJsonObject &activity)
{
    if (nodes_.size() > baseNodeCount_) {
        if (!selectedId_.isEmpty() && nodeIndex_.value(selectedId_, -1) >= baseNodeCount_)
            selectedId_.clear();
        nodes_.resize(baseNodeCount_);
        rebuildNodeIndex();
    }

    for (Node3D &node : nodes_) {
        node.active = false;
        node.pulseIntensity = 0.0;
        node.pulseSourceLane.clear();
    }

    const QJsonArray activeNodes = activity.value(QStringLiteral("active_nodes")).toArray();
    int activeOrder = 0;
    for (const QJsonValue &value : activeNodes) {
        const QJsonObject object = value.toObject();
        const int idx = ensureActivityNode(object, activeOrder++);
        if (idx < 0)
            continue;
        const double intensity = qBound(0.0, object.value(QStringLiteral("intensity")).toDouble(0.12), 1.0);
        nodes_[idx].active = true;
        nodes_[idx].pulseIntensity = qMax(nodes_[idx].pulseIntensity, intensity);
        nodes_[idx].pulseSourceLane = object.value(QStringLiteral("source_lane")).toString();
        if (nodes_[idx].pulseSourceLane.isEmpty())
            nodes_[idx].pulseSourceLane = nodes_[idx].sourceLane.isEmpty() ? nodes_[idx].kind : nodes_[idx].sourceLane;
    }

    struct OrderedEvent {
        qint64 timestamp;
        int order;
        QString nodeId;
        QString lane;
        double intensity;
    };

    QVector<OrderedEvent> orderedEvents;
    const QJsonArray events = activity.value(QStringLiteral("events")).toArray();
    orderedEvents.reserve(events.size());
    for (int i = 0; i < events.size(); ++i) {
        const QJsonObject object = events.at(i).toObject();
        const QString nodeId = object.value(QStringLiteral("node_id")).toString();
        if (nodeId.isEmpty())
            continue;
        ensureActivityNode(object, i);
        orderedEvents.append(OrderedEvent{
            eventTimestampMs(object),
            i,
            nodeId,
            object.value(QStringLiteral("source_lane")).toString(),
            qBound(0.0, object.value(QStringLiteral("intensity")).toDouble(0.32), 1.0),
        });
    }

    std::sort(orderedEvents.begin(), orderedEvents.end(), [](const OrderedEvent &a, const OrderedEvent &b) {
        if (a.timestamp == b.timestamp)
            return a.order < b.order;
        return a.timestamp < b.timestamp;
    });

    flowPulses_.clear();
    for (int i = 0; i < orderedEvents.size() - 1; ++i) {
        const int sourceIdx = nodeIndex_.value(orderedEvents.at(i).nodeId, -1);
        const int targetIdx = nodeIndex_.value(orderedEvents.at(i + 1).nodeId, -1);
        if (sourceIdx < 0 || targetIdx < 0 || sourceIdx == targetIdx)
            continue;
        FlowPulse pulse;
        pulse.sourceNodeIndex = sourceIdx;
        pulse.targetNodeIndex = targetIdx;
        pulse.age = 0.0;
        pulse.duration = 1.2 + qMin(orderedEvents.size() * 0.07, 1.2);
        pulse.intensity = qBound(0.05, qMax(orderedEvents.at(i).intensity, orderedEvents.at(i + 1).intensity), 1.0);
        pulse.sourceLane = !orderedEvents.at(i).lane.isEmpty() ? orderedEvents.at(i).lane
                                                              : QStringLiteral("shared");
        flowPulses_.append(pulse);
        if (flowPulses_.size() > 24)
            break;
    }

    update();
}

void MemoryConstellation3D::rebuildNodeIndex()
{
    nodeIndex_.clear();
    for (int i = 0; i < nodes_.size(); ++i)
        nodeIndex_.insert(nodes_.at(i).id, i);
}

int MemoryConstellation3D::ensureActivityNode(const QJsonObject &event, int order)
{
    const QString nodeId = event.value(QStringLiteral("node_id")).toString();
    if (nodeId.isEmpty())
        return -1;

    const int existing = nodeIndex_.value(nodeId, -1);
    if (existing >= 0)
        return existing;

    Node3D node;
    node.id = nodeId;
    node.type = QStringLiteral("activity");
    node.kind = event.value(QStringLiteral("event_kind")).toString(QStringLiteral("event"));
    node.label = event.value(QStringLiteral("content_preview")).toString();
    if (node.label.isEmpty())
        node.label = node.kind;
    node.sourceLane = event.value(QStringLiteral("source_lane")).toString(QStringLiteral("activity"));
    node.salience = qBound(1.0, event.value(QStringLiteral("intensity")).toDouble(0.2) * 6.0, 7.0);
    node.timestampMs = eventTimestampMs(event);
    node.hasTemporalMetadata = hasTemporalMetadata(event);
    node.age = ageDaysFromTemporal(event, QDateTime::currentDateTimeUtc().toMSecsSinceEpoch());
    node.connections = 0;
    node.active = true;
    node.synthetic = true;
    node.pulseIntensity = qBound(0.10, event.value(QStringLiteral("intensity")).toDouble(0.25), 1.0);
    node.pulseSourceLane = node.sourceLane;
    const QVector3D home = laneHomeForSyntheticNode(node.sourceLane, node.id + QString::number(order));
    node.x = home.x();
    node.y = home.y();
    node.z = node.hasTemporalMetadata
                 ? zForAge(node.age, qMax(maxAge_, node.age), true, node.id)
                 : zForAge(node.age, maxAge_, false, node.id);
    node.raw = event;

    const int idx = nodes_.size();
    nodeIndex_.insert(node.id, idx);
    nodes_.append(node);
    return idx;
}

void MemoryConstellation3D::setColorMode(const QString &mode)
{
    colorMode_ = mode;
    update();
}

void MemoryConstellation3D::initializeGL()
{
    glClearColor(0.043f, 0.067f, 0.094f, 1.0f); // Theme::bg
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_POINT_SMOOTH);
    glEnable(GL_LINE_SMOOTH);
    glEnable(GL_DEPTH_TEST);
    glHint(GL_POINT_SMOOTH_HINT, GL_NICEST);
}

void MemoryConstellation3D::paintGL()
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Setup matrices
    projection_.setToIdentity();
    const double aspect = width() > 0 ? static_cast<double>(width()) / height() : 1.0;
    projection_.perspective(45.0f, aspect, 0.1f, 100.0f);

    modelView_.setToIdentity();
    modelView_.translate(0, 0, zoom_);
    modelView_.rotate(rotX_, 1, 0, 0);
    modelView_.rotate(rotY_, 0, 1, 0);

    glMatrixMode(GL_PROJECTION);
    glLoadMatrixf(projection_.constData());
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(modelView_.constData());

    // Draw static structural edges
    glLineWidth(1.0f);
    glBegin(GL_LINES);
    for (const auto &edge : edges_) {
        const Node3D &src = nodes_[edge.source];
        const Node3D &tgt = nodes_[edge.target];
        const float alpha = qBound(0.05f, static_cast<float>(edge.strength) * 0.4f, 0.5f);
        glColor4f(0.17f, 0.27f, 0.37f, alpha);
        glVertex3f(src.x, src.y, src.z);
        glVertex3f(tgt.x, tgt.y, tgt.z);
    }
    glEnd();

    // Draw live event-flow pulses as temporal trajectories through space
    for (const auto &pulse : flowPulses_) {
        if (pulse.sourceNodeIndex < 0 || pulse.targetNodeIndex < 0
            || pulse.sourceNodeIndex >= nodes_.size() || pulse.targetNodeIndex >= nodes_.size())
            continue;

        const Node3D &src = nodes_.at(pulse.sourceNodeIndex);
        const Node3D &tgt = nodes_.at(pulse.targetNodeIndex);
        const float normalizedAge = static_cast<float>(pulse.age / pulse.duration);
        const float fade = qBound(0.05f, 1.0f - normalizedAge, 0.95f);
        const QColor streamColor = colorForLane(pulse.sourceLane);
        glLineWidth(1.5f + 2.0f * static_cast<float>(pulse.intensity));
        glBegin(GL_LINES);
        glColor4f(streamColor.redF(), streamColor.greenF(), streamColor.blueF(), fade * 0.65f);
        glVertex3f(src.x, src.y, src.z);
        glVertex3f(tgt.x, tgt.y, tgt.z);
        glEnd();

        const float progress = qBound(0.0f, 0.25f + normalizedAge, 1.0f);
        const float px = static_cast<float>(src.x + (tgt.x - src.x) * progress);
        const float py = static_cast<float>(src.y + (tgt.y - src.y) * progress);
        const float pz = static_cast<float>(src.z + (tgt.z - src.z) * progress);
        glPointSize(4.0f + 6.0f * static_cast<float>(pulse.intensity));
        glBegin(GL_POINTS);
        const float pointAlpha = qBound(0.2f, fade * static_cast<float>(pulse.intensity) * 1.2f, 0.9f);
        glColor4f(streamColor.redF(), streamColor.greenF(), streamColor.blueF(), pointAlpha);
        glVertex3f(px, py, pz);
        glEnd();
    }

    // Hub markers for subsystem orientation
    const auto paintHub = [this](const double x, const double y, const double z, const QColor &color) {
        const float alpha = static_cast<float>(0.45);
        glPointSize(12.0f);
        glBegin(GL_POINTS);
        glColor4f(color.redF(), color.greenF(), color.blueF(), alpha);
        glVertex3f(x, y, z);
        glEnd();
    };
    paintHub(-3.6, 2.6, -0.8, colorForLane(QStringLiteral("reflective")));
    paintHub(0.0, 2.6, -0.8, colorForLane(QStringLiteral("executive")));
    paintHub(3.6, 2.6, -0.8, colorForLane(QStringLiteral("expressive")));

    // Draw nodes as points with size by salience
    for (const auto &node : nodes_) {
        const QColor col = colorForNode(node);
        const float pulse = static_cast<float>(node.pulseIntensity);
        const float size = 4.0f + node.salience * 2.0f + qMin(node.connections, 6) * 1.0f + pulse * 5.0f;
        const float alpha = qBound(0.3f, 1.0f - static_cast<float>(node.age / maxAge_) * 0.6f, 1.0f);
        const float activeAlpha = qBound(0.06f, pulse * 0.75f, 0.95f);

        glPointSize(size);
        glBegin(GL_POINTS);
        glColor4f(col.redF(), col.greenF(), col.blueF(), alpha);
        glVertex3f(node.x, node.y, node.z);
        glEnd();

        if (!node.hasTemporalMetadata) {
            const float marker = qMax(0.04f, size * 0.012f);
            const QColor missingTime(Theme::amber);
            glLineWidth(2.0f);
            glBegin(GL_LINES);
            glColor4f(missingTime.redF(), missingTime.greenF(), missingTime.blueF(), 0.85f);
            glVertex3f(node.x - marker, node.y - marker, node.z);
            glVertex3f(node.x + marker, node.y + marker, node.z);
            glVertex3f(node.x - marker, node.y + marker, node.z);
            glVertex3f(node.x + marker, node.y - marker, node.z);
            glEnd();
        }

        // Glow for active or selected nodes
        if (node.active || node.id == selectedId_ || pulse > 0.02f) {
            glPointSize(size + 6.0f);
            glBegin(GL_POINTS);
            glColor4f(col.redF(), col.greenF(), col.blueF(), 0.2f + activeAlpha * 0.7f);
            glVertex3f(node.x, node.y, node.z);
            glEnd();

            if (node.pulseSourceLane.length() > 0) {
                const QColor laneColor = colorForLane(node.pulseSourceLane);
                const QColor laneBeam = laneColor;
                const float beam = 0.20f + 0.55f * activeAlpha;
                const double hubX = node.pulseSourceLane.contains(QStringLiteral("creative")) ? -2.2 : (node.pulseSourceLane.contains(QStringLiteral("executive")) ? 0.0 : (node.pulseSourceLane.contains(QStringLiteral("expressive")) ? 2.2 : 0.0));
                const float hx = static_cast<float>(hubX);
                glLineWidth(1.8f);
                glBegin(GL_LINES);
                glColor4f(laneBeam.redF(), laneBeam.greenF(), laneBeam.blueF(), beam);
                glVertex3f(hx, static_cast<float>(2.6), -0.8f);
                glVertex3f(node.x, node.y, node.z);
                glEnd();
            }
        }
    }

    // Selected node highlight ring
    if (!selectedId_.isEmpty() && nodeIndex_.contains(selectedId_)) {
        const Node3D &sel = nodes_[nodeIndex_[selectedId_]];
        const QColor selCol = colorForNode(sel);
        glPointSize(20.0f);
        glBegin(GL_POINTS);
        glColor4f(selCol.redF(), selCol.greenF(), selCol.blueF(), 0.15f);
        glVertex3f(sel.x, sel.y, sel.z);
        glEnd();
    }
}

void MemoryConstellation3D::resizeGL(int w, int h)
{
    glViewport(0, 0, w, h);
}

QColor MemoryConstellation3D::colorForNode(const Node3D &node) const
{
    if (colorMode_ == QStringLiteral("lane"))
        return colorForLane(node.sourceLane);
    if (colorMode_ == QStringLiteral("node_type")) {
        return node.type == QStringLiteral("memory") ? QColor(Theme::amber)
            : node.type == QStringLiteral("context_proposal") ? QColor(QStringLiteral("#22d3ee"))
            : QColor(Theme::green);
    }
    if (colorMode_ == QStringLiteral("emotion") && !node.emotion.isEmpty())
        return paletteColor(node.emotion);
    if (colorMode_ == QStringLiteral("salience")) {
        const int ch = qBound(40, static_cast<int>(80 + node.salience * 28), 255);
        return QColor(ch, 160, 255 - qMin(ch / 2, 160));
    }
    if (colorMode_ == QStringLiteral("somatic_tag") && !node.somaticTag.isEmpty())
        return paletteColor(node.somaticTag);
    if (colorMode_ == QStringLiteral("embedding_model") && !node.embeddingModel.isEmpty())
        return paletteColor(node.embeddingModel);
    // Default: kind
    return paletteColor(node.kind.isEmpty() ? node.type : node.kind);
}

QColor MemoryConstellation3D::colorForLane(const QString &sourceLane) const
{
    const QString normalized = laneBucket(sourceLane);
    if (normalized == QStringLiteral("reflective"))
        return QColor(0x10, 0xb9, 0x81);
    if (normalized == QStringLiteral("creative"))
        return QColor(0xf2, 0x8f, 0x3b);
    if (normalized == QStringLiteral("executive"))
        return QColor(0x22, 0xd3, 0xee);
    if (normalized == QStringLiteral("expressive"))
        return QColor(0xff, 0x6b, 0x9d);
    return QColor(Theme::blue);
}

QPointF MemoryConstellation3D::projectToScreen(const Node3D &node) const
{
    QMatrix4x4 mvp = projection_ * modelView_;
    QVector4D clip = mvp * QVector4D(node.x, node.y, node.z, 1.0);
    if (qFuzzyIsNull(clip.w())) return QPointF();
    const double ndcX = clip.x() / clip.w();
    const double ndcY = clip.y() / clip.w();
    return QPointF((ndcX + 1.0) * 0.5 * width(), (1.0 - ndcY) * 0.5 * height());
}

int MemoryConstellation3D::nodeAtPosition(const QPointF &screenPos) const
{
    int best = -1;
    double bestDist = 20.0; // Max click distance
    for (int i = 0; i < nodes_.size(); ++i) {
        const QPointF sp = projectToScreen(nodes_[i]);
        const double dist = QLineF(screenPos, sp).length();
        if (dist < bestDist) {
            bestDist = dist;
            best = i;
        }
    }
    return best;
}

void MemoryConstellation3D::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        const int idx = nodeAtPosition(event->position());
        if (idx >= 0) {
            selectedId_ = nodes_[idx].id;
            emit nodeSelected(nodes_[idx].raw);
            update();
            return;
        }
        dragging_ = true;
        lastMouse_ = event->pos();
    }
}

void MemoryConstellation3D::mouseMoveEvent(QMouseEvent *event)
{
    if (dragging_) {
        const QPoint delta = event->pos() - lastMouse_;
        rotY_ += delta.x() * 0.5f;
        rotX_ += delta.y() * 0.5f;
        rotX_ = qBound(-89.0f, rotX_, 89.0f);
        lastMouse_ = event->pos();
        update();
    }
}

void MemoryConstellation3D::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) dragging_ = false;
}

void MemoryConstellation3D::tickFlowAnimation()
{
    bool hasPulse = false;
    for (Node3D &node : nodes_) {
        if (node.pulseIntensity > 0.02) {
            node.pulseIntensity = qMax(0.0, node.pulseIntensity * 0.86);
            hasPulse = true;
            node.active = node.pulseIntensity > 0.05;
        } else {
            node.pulseIntensity = 0.0;
            node.active = false;
        }
    }

    bool hasFlow = !flowPulses_.isEmpty();
    if (hasFlow) {
        QVector<FlowPulse> live;
        live.reserve(flowPulses_.size());
        for (const FlowPulse &pulse : flowPulses_) {
            FlowPulse next = pulse;
            next.age += 0.05;
            if (next.age < next.duration)
                live.append(next);
        }
        flowPulses_.swap(live);
        hasFlow = !flowPulses_.isEmpty();
    }

    if (hasPulse || hasFlow)
        update();
}

void MemoryConstellation3D::wheelEvent(QWheelEvent *event)
{
    const float step = event->angleDelta().y() > 0 ? 0.5f : -0.5f;
    zoom_ = qBound(-20.0f, zoom_ + step, -2.0f);
    update();
}
