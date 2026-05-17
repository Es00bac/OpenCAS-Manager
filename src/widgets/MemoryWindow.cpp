#include "widgets/MemoryWindow.h"

#include "ApiClient.h"
#include "Theme.h"
#include "widgets/JsonViewWidget.h"
#include "widgets/MemoryAtlasView.h"
#include "widgets/MusubiRadarWidget.h"
#include "widgets/TomBeliefGraphWidget.h"
#include "widgets/SomaticGaugeWidget.h"
#include "widgets/CreativeLadderWidget.h"
#include "widgets/AffectiveHeatmapWidget.h"
#include "widgets/ConsolidationRiverWidget.h"
#include "widgets/SessionSwimLanesWidget.h"
#include "widgets/DaydreamSignalMapWidget.h"
#include "widgets/SystemHealthWidget.h"
#include "widgets/MemoryConstellation3D.h"
#include "widgets/FloatingWindow.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QDateTime>
#include <QHash>
#include <QTextDocument>
#include <QSpinBox>
#include <QSplitter>
#include <QTabWidget>
#include <QTextEdit>
#include <QTextOption>
#include <QJsonValue>
#include <QTimer>
#include <QSet>
#include <QTimeZone>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <algorithm>
#include <memory>

namespace {

void addIfPresent(QUrlQuery &query, const QString &key, const QString &value)
{
    const QString trimmed = value.trimmed();
    if (!trimmed.isEmpty())
        query.addQueryItem(key, trimmed);
}

QString pathWithQuery(const QString &path, const QUrlQuery &query)
{
    const QString encoded = query.toString(QUrl::FullyEncoded);
    return encoded.isEmpty() ? path : path + QStringLiteral("?") + encoded;
}

QString compactText(const QJsonObject &object, const QString &key, int maxLength = 260)
{
    QString value = object.value(key).toString();
    value.replace(QLatin1Char('\n'), QLatin1Char(' '));
    value = value.simplified();
    if (value.size() > maxLength)
        value = value.left(maxLength - 3) + QStringLiteral("...");
    return value;
}

QString compactValue(const QJsonValue &value, int maxLength = 260)
{
    QString text;
    if (value.isString()) {
        text = value.toString();
    } else if (value.isDouble()) {
        text = QString::number(value.toDouble(), 'f', 3);
    } else if (value.isBool()) {
        text = value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    } else if (value.isObject()) {
        const QJsonObject object = value.toObject();
        for (const QString &key : {
                 QStringLiteral("reasoning"),
                 QStringLiteral("reason"),
                 QStringLiteral("summary"),
                 QStringLiteral("message"),
                 QStringLiteral("content"),
                 QStringLiteral("text"),
                 QStringLiteral("query"),
                 QStringLiteral("result"),
                 QStringLiteral("status"),
             }) {
            text = compactValue(object.value(key), maxLength);
            if (!text.isEmpty())
                break;
        }
        if (text.isEmpty())
            text = QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
    } else if (value.isArray()) {
        text = QString::fromUtf8(QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact));
    }
    text.replace(QLatin1Char('\n'), QLatin1Char(' '));
    text = text.simplified();
    if (text.size() > maxLength)
        text = text.left(qMax(0, maxLength - 3)) + QStringLiteral("...");
    return text;
}

QJsonObject nodeMetaForId(const QJsonObject &landscape, const QString &nodeId)
{
    const QJsonArray nodes = landscape.value(QStringLiteral("nodes")).toArray();
    for (const QJsonValue &value : nodes) {
        const QJsonObject node = value.toObject();
        if (node.value(QStringLiteral("node_id")).toString() == nodeId)
            return node;
    }
    return {};
}

QString shortTimestamp(const QString &timestamp)
{
    const int tPos = timestamp.indexOf(QChar('T'));
    if (tPos < 0)
        return timestamp.left(19);
    const QString tail = timestamp.mid(tPos + 1);
    return tail.isEmpty() ? timestamp.left(19) : tail.left(8);
}

QString laneLabelForEvent(const QJsonObject &event, const QJsonObject &nodeMeta)
{
    QString lane = event.value(QStringLiteral("flow_lane")).toString();
    if (lane.isEmpty())
        lane = event.value(QStringLiteral("lane_label")).toString();
    if (lane.isEmpty())
        lane = event.value(QStringLiteral("source_lane")).toString();
    if (!lane.isEmpty())
        return lane.toLower();
    const QString metaLane = nodeMeta.value(QStringLiteral("source_lane")).toString();
    return metaLane.toLower();
}

QString laneStyleColor(const QString &laneLabel)
{
    const QString lane = laneLabel.toLower();
    if (lane.contains(QStringLiteral("reflective")))
        return QStringLiteral("#10b981");
    if (lane.contains(QStringLiteral("executive")))
        return QStringLiteral("#ef4444");
    return QStringLiteral("#8ea2b4");
}

QString laneDisplay(const QString &laneLabel)
{
    if (laneLabel.isEmpty())
        return QStringLiteral("lane:unknown");
    return QStringLiteral("lane:%1").arg(laneLabel);
}

QString firstEventValue(const QJsonObject &event, std::initializer_list<const char *> keys)
{
    for (const char *rawKey : keys) {
        const QString key = QLatin1String(rawKey);
        const QString value = compactValue(event.value(key), 600).trimmed();
        if (!value.isEmpty())
            return value;
    }
    return {};
}

QString firstEventValueDeep(const QJsonObject &event, std::initializer_list<const char *> keys)
{
    const QJsonObject eventPayload = event.value(QStringLiteral("event_payload")).toObject();
    const QJsonObject payload = eventPayload.value(QStringLiteral("payload")).toObject();
    for (const char *rawKey : keys) {
        const QString key = QLatin1String(rawKey);
        QString value = compactValue(event.value(key), 800).trimmed();
        if (value.isEmpty())
            value = compactValue(eventPayload.value(key), 800).trimmed();
        if (value.isEmpty())
            value = compactValue(payload.value(key), 800).trimmed();
        if (!value.isEmpty())
            return value;
    }
    return {};
}

QString isoTimestampFromMs(const qint64 timestampMs);

qint64 eventTimestampToMs(const QJsonObject &event)
{
    const QString ts = firstEventValue(event, {"timestamp", "event_timestamp", "created_at", "updated_at", "last_activated_at", "activated_at", "occurred_at", "time", "event_time", "timestamp_iso", "routed_at", "generated_at"});
    if (!ts.isEmpty()) {
        QDateTime parsed = QDateTime::fromString(ts, Qt::ISODateWithMs);
        if (!parsed.isValid())
            parsed = QDateTime::fromString(ts, Qt::ISODate);
        if (parsed.isValid())
            return parsed.toMSecsSinceEpoch();
    }

    const QStringList numericCandidates = {
        QStringLiteral("timestamp_ms"),
        QStringLiteral("event_timestamp_ms"),
        QStringLiteral("ts_ms"),
        QStringLiteral("time_ms"),
        QStringLiteral("created_at_ms"),
        QStringLiteral("updated_at_ms"),
        QStringLiteral("activated_at_ms"),
        QStringLiteral("last_activated_at_ms"),
    };
    for (const QString &key : numericCandidates) {
        const QJsonValue value = event.value(key);
        if (value.isDouble())
            return static_cast<qint64>(value.toDouble());
        if (value.isString()) {
            bool ok = false;
            const qint64 asInt = value.toString().toLongLong(&ok);
            if (ok)
                return asInt;
        }
    }
    return 0;
}

QString temporalSourceForEvent(const QJsonObject &event)
{
    const QStringList timestampKeys = {
        QStringLiteral("timestamp"),
        QStringLiteral("event_timestamp"),
        QStringLiteral("created_at"),
        QStringLiteral("updated_at"),
        QStringLiteral("last_activated_at"),
        QStringLiteral("activated_at"),
        QStringLiteral("occurred_at"),
        QStringLiteral("time"),
        QStringLiteral("event_time"),
        QStringLiteral("timestamp_iso"),
        QStringLiteral("routed_at"),
        QStringLiteral("generated_at"),
    };
    for (const QString &key : timestampKeys) {
        if (!event.value(key).toString().trimmed().isEmpty())
            return key;
    }

    const QStringList numericKeys = {
        QStringLiteral("timestamp_ms"),
        QStringLiteral("event_timestamp_ms"),
        QStringLiteral("ts_ms"),
        QStringLiteral("time_ms"),
        QStringLiteral("created_at_ms"),
        QStringLiteral("updated_at_ms"),
        QStringLiteral("activated_at_ms"),
        QStringLiteral("last_activated_at_ms"),
    };
    for (const QString &key : numericKeys) {
        const QJsonValue value = event.value(key);
        if (value.isDouble() || !value.toString().trimmed().isEmpty())
            return key;
    }
    if (event.value(QStringLiteral("age_days")).isDouble())
        return QStringLiteral("age_days");
    return {};
}

QJsonObject withTemporalFields(QJsonObject event)
{
    event.insert(QStringLiteral("observed_at"), QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    const qint64 timestampMs = eventTimestampToMs(event);
    const QString source = temporalSourceForEvent(event);
    if (timestampMs > 0) {
        event.insert(QStringLiteral("timestamp"), isoTimestampFromMs(timestampMs));
        event.insert(QStringLiteral("temporal_timestamp_ms"), static_cast<double>(timestampMs));
        event.insert(QStringLiteral("temporal_has_metadata"), true);
        event.insert(QStringLiteral("temporal_source"), source.isEmpty() ? QStringLiteral("timestamp") : source);
    } else if (event.value(QStringLiteral("age_days")).isDouble()) {
        event.insert(QStringLiteral("temporal_has_metadata"), true);
        event.insert(QStringLiteral("temporal_source"), QStringLiteral("age_days"));
    } else {
        event.insert(QStringLiteral("temporal_has_metadata"), false);
        event.insert(QStringLiteral("temporal_source"), QStringLiteral("missing"));
    }
    return event;
}

QString isoTimestampFromMs(const qint64 timestampMs)
{
    if (timestampMs <= 0)
        return {};
    return QDateTime::fromMSecsSinceEpoch(timestampMs, QTimeZone::UTC).toString(Qt::ISODate);
}

QString pickLaneFromEvent(const QJsonObject &event)
{
    const QString lane = firstEventValue(event, {"flow_lane", "lane_label", "source_lane", "lane", "subsystem", "component", "source", "activity", "source_mode", "suggested_handler"}).toLower();
    if (!lane.isEmpty())
        return lane;
    const QString kind = firstEventValue(event, {"event_kind", "kind", "type"}).toLower();
    if (kind.contains(QStringLiteral("daydream")) || kind.contains(QStringLiteral("reflective")))
        return QStringLiteral("reflective");
    if (kind.contains(QStringLiteral("proposal")) || kind.contains(QStringLiteral("arbiter")) || kind.contains(QStringLiteral("truth")))
        return QStringLiteral("executive");
    if (kind.contains(QStringLiteral("memory")) || kind.contains(QStringLiteral("knowledge")))
        return QStringLiteral("shared");
    return kind;
}

QJsonObject normalizeTelemetryEvent(const QJsonObject &event)
{
    QJsonObject normalized;
    const qint64 timestampMs = eventTimestampToMs(event);
    const QString timestamp = isoTimestampFromMs(timestampMs);
    if (!timestamp.isEmpty())
        normalized.insert(QStringLiteral("timestamp"), timestamp);
    const QJsonObject eventPayload = event.value(QStringLiteral("event_payload")).toObject();
    const QJsonObject payload = eventPayload.value(QStringLiteral("payload")).toObject();
    const QString eventId = firstEventValueDeep(event, {"event_id", "id", "span_id", "telemetry_id", "signal_id", "reflection_id"});
    const QString kind = firstEventValueDeep(event, {"event_kind", "kind", "type", "phase", "source_mode", "route_status"});
    const QString subsystem = firstEventValueDeep(event, {"subsystem", "component", "source", "activity"});
    const QString operation = firstEventValueDeep(event, {"operation", "operation_name", "name", "stage", "tool", "tool_name"});
    const QString message = firstEventValueDeep(event, {"message", "event_message", "summary", "label"});
    normalized.insert(QStringLiteral("node_id"), firstEventValue(event, {"node_id", "memory_node_id", "target_node_id", "source_node_id", "primary_node_id"}));
    const QString flowLane = firstEventValueDeep(event, {"flow_lane", "lane_label"});
    const QString pickedLane = pickLaneFromEvent(event);
    normalized.insert(QStringLiteral("source_lane"), pickedLane);
    normalized.insert(QStringLiteral("flow_lane"), flowLane);
    normalized.insert(QStringLiteral("lane_label"), flowLane.isEmpty() ? pickedLane : flowLane);
    normalized.insert(QStringLiteral("event_kind"), kind);
    normalized.insert(QStringLiteral("activation_source"), firstEventValueDeep(event, {"activation_source", "actor", "source", "component", "subsystem", "suggested_handler", "source_mode"}));
    normalized.insert(QStringLiteral("query"), firstEventValueDeep(event, {"query", "goal", "search_query", "prompt"}));
    normalized.insert(QStringLiteral("content_preview"), firstEventValueDeep(event, {"thought_text", "content_preview", "synthesis", "interpretation", "recollection", "spark_content", "summary", "content", "text", "message", "notes", "imaginative_branch", "practical_branch", "bridge", "activation_source"}));
    normalized.insert(QStringLiteral("message"), message);
    normalized.insert(QStringLiteral("subsystem"), subsystem);
    normalized.insert(QStringLiteral("pipeline_stage"), firstEventValueDeep(event, {"pipeline_stage", "stage"}));
    normalized.insert(QStringLiteral("operation"), operation);
    normalized.insert(QStringLiteral("tool"), firstEventValueDeep(event, {"tool", "tool_name"}));
    normalized.insert(QStringLiteral("result"), firstEventValueDeep(event, {"result", "status", "quality_status", "skip_reason", "route_status"}));
    normalized.insert(QStringLiteral("reasoning"), firstEventValueDeep(event, {"reasoning_text", "reasoning", "reason", "bounded_reason", "why", "diagnostic", "route_reason", "hypothesis", "possible_experiment", "bridge", "open_question"}));
    normalized.insert(QStringLiteral("thought_text"), firstEventValueDeep(event, {"thought_text"}));
    normalized.insert(QStringLiteral("evidence_text"), firstEventValueDeep(event, {"evidence_text"}));
    normalized.insert(QStringLiteral("model"), firstEventValueDeep(event, {"model", "model_id", "resolved_model", "requested_model"}));
    normalized.insert(QStringLiteral("span_id"), firstEventValueDeep(event, {"span_id"}));
    normalized.insert(QStringLiteral("parent_span_id"), firstEventValueDeep(event, {"parent_span_id"}));
    normalized.insert(QStringLiteral("node_ref"), firstEventValueDeep(event, {"node_ref", "referenced_event_id"}));
    normalized.insert(QStringLiteral("source_type"), firstEventValueDeep(event, {"source_type"}));
    normalized.insert(QStringLiteral("source_id"), firstEventValueDeep(event, {"source_id"}));
    normalized.insert(QStringLiteral("temporal_source"), firstEventValueDeep(event, {"temporal_source"}));
    normalized.insert(QStringLiteral("temporal_order_label"), firstEventValueDeep(event, {"temporal_order_label", "sequence_index"}));
    if (event.value(QStringLiteral("sequence_index")).isDouble())
        normalized.insert(QStringLiteral("sequence_index"), event.value(QStringLiteral("sequence_index")).toInt());
    if (event.value(QStringLiteral("sequence_total")).isDouble())
        normalized.insert(QStringLiteral("sequence_total"), event.value(QStringLiteral("sequence_total")).toInt());
    if (event.value(QStringLiteral("temporal_has_metadata")).isBool())
        normalized.insert(QStringLiteral("temporal_has_metadata"), event.value(QStringLiteral("temporal_has_metadata")).toBool());
    if (event.value(QStringLiteral("decision_signal")).isBool())
        normalized.insert(QStringLiteral("decision_signal"), event.value(QStringLiteral("decision_signal")).toBool());
    if (event.value(QStringLiteral("is_noise")).isBool())
        normalized.insert(QStringLiteral("is_noise"), event.value(QStringLiteral("is_noise")).toBool());
    if (event.value(QStringLiteral("flow_priority")).isDouble())
        normalized.insert(QStringLiteral("flow_priority"), event.value(QStringLiteral("flow_priority")).toDouble());
    if (!firstEventValueDeep(event, {"suggested_route", "route", "suggested_handler"}).isEmpty())
        normalized.insert(QStringLiteral("suggested_route"), firstEventValueDeep(event, {"suggested_route", "route", "suggested_handler"}));
    if (event.value(QStringLiteral("thoughts")).isArray())
        normalized.insert(QStringLiteral("thoughts"), event.value(QStringLiteral("thoughts")).toArray());
    if (!eventPayload.isEmpty())
        normalized.insert(QStringLiteral("event_payload"), eventPayload);
    else if (!payload.isEmpty())
        normalized.insert(QStringLiteral("event_payload"), QJsonObject{{QStringLiteral("payload"), payload}});
    normalized.insert(QStringLiteral("intensity"),
                     qBound(0.05,
                            event.value(QStringLiteral("intensity")).toDouble(event.value(QStringLiteral("confidence")).toDouble(0.18)),
                            1.0));
    normalized.insert(QStringLiteral("event_id"), eventId);
    QString nodeId = normalized.value(QStringLiteral("node_id")).toString();
    if (nodeId.isEmpty() && !eventId.isEmpty())
        nodeId = eventId;
    if (nodeId.isEmpty()) {
        const QString lane = normalized.value(QStringLiteral("source_lane")).toString(QStringLiteral("activity"));
        const QString kind = normalized.value(QStringLiteral("event_kind")).toString(QStringLiteral("event"));
        nodeId = QStringLiteral("activity:%1:%2").arg(lane, kind).replace(QChar(' '), QChar('_')).toLower();
        normalized.insert(QStringLiteral("node_id"), nodeId);
    }
    return withTemporalFields(normalized);
}

QJsonArray eventArrayForSource(const QJsonObject &source)
{
    QJsonArray events = source.value(QStringLiteral("events")).toArray();
    if (!events.isEmpty())
        return events;
    events = source.value(QStringLiteral("nodes")).toArray();
    if (!events.isEmpty())
        return events;
    events = source.value(QStringLiteral("items")).toArray();
    if (!events.isEmpty())
        return events;
    events = source.value(QStringLiteral("reflections")).toArray();
    if (!events.isEmpty())
        return events;
    return source.value(QStringLiteral("signals")).toArray();
}

QJsonObject mergeActivityStreams(const QJsonObject &memoryActivity, const QList<QJsonObject> &eventSources)
{
    struct OrderedEvent {
        qint64 ts;
        int order;
        QJsonObject event;
    };

    QJsonArray mergedActiveNodes;
    QSet<QString> seenEventIds;
    QHash<QString, QJsonObject> activeByNode;

    const auto emitActiveNode = [&activeByNode](const QJsonObject &object) {
        const QJsonObject stamped = withTemporalFields(object);
        const QString nodeId = stamped.value(QStringLiteral("node_id")).toString();
        if (nodeId.isEmpty())
            return;

        const QString lane = stamped.value(QStringLiteral("source_lane")).toString();
        const double intensity = qMax(0.0, stamped.value(QStringLiteral("intensity")).toDouble());
        if (!activeByNode.contains(nodeId)) {
            activeByNode.insert(nodeId, stamped);
            return;
        }
        QJsonObject merged = activeByNode.value(nodeId);
        if (lane.isEmpty() && merged.value(QStringLiteral("source_lane")).toString().isEmpty())
            merged.insert(QStringLiteral("source_lane"), stamped.value(QStringLiteral("source_lane")).toString());
        const double mergedIntensity = merged.value(QStringLiteral("intensity")).toDouble();
        if (intensity > mergedIntensity)
            merged.insert(QStringLiteral("intensity"), intensity);
        if (!merged.value(QStringLiteral("temporal_has_metadata")).toBool(false) &&
            stamped.value(QStringLiteral("temporal_has_metadata")).toBool(false)) {
            merged.insert(QStringLiteral("timestamp"), stamped.value(QStringLiteral("timestamp")));
            merged.insert(QStringLiteral("temporal_timestamp_ms"), stamped.value(QStringLiteral("temporal_timestamp_ms")));
            merged.insert(QStringLiteral("temporal_has_metadata"), true);
            merged.insert(QStringLiteral("temporal_source"), stamped.value(QStringLiteral("temporal_source")));
        }
        activeByNode.insert(nodeId, merged);
    };

    const QJsonArray memoryActive = memoryActivity.value(QStringLiteral("active_nodes")).toArray();
    for (const QJsonValue &value : memoryActive)
        if (value.isObject())
            emitActiveNode(value.toObject());

    QVector<OrderedEvent> ordered;
    int sourceOrder = 0;
    for (const QJsonObject &eventSource : eventSources) {
        const QJsonArray sourceEvents = eventArrayForSource(eventSource);
        ordered.reserve(ordered.size() + sourceEvents.size());
        for (int i = 0; i < sourceEvents.size(); ++i) {
            if (!sourceEvents.at(i).isObject())
                continue;
            const QJsonObject normalized = normalizeTelemetryEvent(sourceEvents.at(i).toObject());
            emitActiveNode(normalized);
            ordered.append(OrderedEvent{eventTimestampToMs(normalized), sourceOrder + i, normalized});
        }
        sourceOrder += sourceEvents.size() + 1;
    }

    const QJsonArray memoryEvents = memoryActivity.value(QStringLiteral("events")).toArray();
    ordered.reserve(ordered.size() + memoryEvents.size());
    for (int i = 0; i < memoryEvents.size(); ++i) {
        if (!memoryEvents.at(i).isObject())
            continue;
        QJsonObject normalized = memoryEvents.at(i).toObject();
        if (!normalized.value(QStringLiteral("source_lane")).isString())
            normalized.insert(QStringLiteral("source_lane"), laneLabelForEvent(normalized, {}));
        normalized = withTemporalFields(normalized);
        ordered.append(OrderedEvent{eventTimestampToMs(normalized), i, normalized});
    }

    std::sort(ordered.begin(), ordered.end(), [](const OrderedEvent &a, const OrderedEvent &b) {
        if (a.ts == b.ts)
            return a.order < b.order;
        return a.ts < b.ts;
    });

    QJsonArray mergedEvents;
    for (int i = 0; i < ordered.size(); ++i) {
        QJsonObject object = ordered.at(i).event;
        QString eventId = object.value(QStringLiteral("event_id")).toString();
        if (eventId.isEmpty()) {
            eventId = QStringLiteral("merged:%1:%2")
                          .arg(QString::number(ordered.at(i).ts))
                          .arg(i);
        }
        if (seenEventIds.contains(eventId))
            continue;
        seenEventIds.insert(eventId);
        object.insert(QStringLiteral("event_id"), eventId);
        mergedEvents.append(object);
    }

    const QList<QString> nodeIds = activeByNode.keys();
    for (const QString &nodeId : nodeIds) {
        mergedActiveNodes.append(activeByNode.value(nodeId));
    }

    return QJsonObject{
        {QStringLiteral("active_nodes"), mergedActiveNodes},
        {QStringLiteral("events"), mergedEvents},
    };
}

QString distributionLine(const QString &label, const QJsonObject &distribution)
{
    if (distribution.isEmpty())
        return QStringLiteral("%1: none reported").arg(label);

    struct Item {
        QString key;
        double value;
    };
    QList<Item> items;
    items.reserve(distribution.size());
    for (auto it = distribution.begin(); it != distribution.end(); ++it) {
        items.append(Item{it.key(), it.value().toDouble()});
    }
    std::stable_sort(items.begin(), items.end(), [](const Item &left, const Item &right) {
        return left.value > right.value;
    });

    QStringList parts;
    const int limit = qMin(5, items.size());
    for (int i = 0; i < limit; ++i) {
        parts << QStringLiteral("%1 %2").arg(items.at(i).key).arg(items.at(i).value, 0, 'f', 0);
    }
    if (items.size() > limit)
        parts << QStringLiteral("+%1 more").arg(items.size() - limit);
    return QStringLiteral("%1: %2").arg(label, parts.join(QStringLiteral(", ")));
}

QJsonObject laneDistributionFromLandscape(const QJsonObject &landscape)
{
    QJsonObject lanes;
    const QJsonArray nodes = landscape.value(QStringLiteral("nodes")).toArray();
    for (const QJsonValue &value : nodes) {
        if (!value.isObject())
            continue;
        QString lane = value.toObject().value(QStringLiteral("source_lane")).toString().trimmed();
        if (lane.isEmpty())
            lane = QStringLiteral("unknown");
        lanes.insert(lane, lanes.value(lane).toDouble() + 1.0);
    }
    return lanes;
}

} // namespace

MemoryWindow::MemoryWindow(ApiClient *client, QWidget *parent)
    : QWidget(parent), client_(client)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    auto *header = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("Memory Atlas"), this);
    title->setObjectName(QStringLiteral("SectionLabel"));
    status_ = new QLabel(QStringLiteral("Idle"), this);
    status_->setObjectName(QStringLiteral("MutedLabel"));
    autoRefresh_ = new QCheckBox(QStringLiteral("auto"), this);
    autoRefresh_->setChecked(true);
    showThoughtFlow_ = new QCheckBox(QStringLiteral("Thought flow"), this);
    showThoughtFlow_->setChecked(true);
    auto *refresh = new QPushButton(QStringLiteral("Refresh Atlas"), this);
    auto *resetView = new QPushButton(QStringLiteral("Reset View"), this);
    expandAtlas_ = new QPushButton(QStringLiteral("Expand Atlas"), this);
    expandAtlas_->setCheckable(true);
    auto *popoutAtlas = new QPushButton(QStringLiteral("Open 2D Flow"), this);
    auto *popoutConstellation = new QPushButton(QStringLiteral("Open 3D Flow"), this);
    connect(refresh, &QPushButton::clicked, this, &MemoryWindow::loadLandscape);
    connect(expandAtlas_, &QPushButton::toggled, this, &MemoryWindow::setAtlasExpanded);
    connect(popoutAtlas, &QPushButton::clicked, this, &MemoryWindow::openAtlasPopout);
    connect(popoutConstellation, &QPushButton::clicked, this, &MemoryWindow::openConstellationPopout);
    header->addWidget(title);
    header->addWidget(status_, 1);
    header->addWidget(autoRefresh_);
    header->addWidget(showThoughtFlow_);
    header->addWidget(refresh);
    header->addWidget(resetView);
    header->addWidget(expandAtlas_);
    header->addWidget(popoutAtlas);
    header->addWidget(popoutConstellation);
    root->addLayout(header);

    stats_ = new QLabel(this);
    stats_->setObjectName(QStringLiteral("MutedLabel"));
    stats_->setWordWrap(true);
    root->addWidget(stats_);

    mainSplitter_ = new QSplitter(this);
    auto *splitter = mainSplitter_;
    controlsPane_ = new QWidget(splitter);
    auto *controls = controlsPane_;
    controls->setMinimumWidth(260);
    auto *controlLayout = new QVBoxLayout(controls);
    controlLayout->setContentsMargins(0, 0, 8, 0);

    auto *form = new QFormLayout;
    query_ = new QLineEdit(controls);
    query_->setPlaceholderText(QStringLiteral("focus query"));
    session_ = new QLineEdit(controls);
    session_->setPlaceholderText(QStringLiteral("optional session id"));
    kind_ = new QComboBox(controls);
    kind_->addItems({
        QString(),
        QStringLiteral("turn"),
        QStringLiteral("observation"),
        QStringLiteral("action"),
        QStringLiteral("artifact"),
        QStringLiteral("compaction"),
        QStringLiteral("consolidation"),
        QStringLiteral("procedural"),
        QStringLiteral("context_proposal"),
        QStringLiteral("memory_association"),
        QStringLiteral("project_next_step"),
        QStringLiteral("bad_idea_to_avoid"),
        QStringLiteral("context_note"),
    });
    emotion_ = new QComboBox(controls);
    emotion_->addItems({QString(), QStringLiteral("curious"), QStringLiteral("concerned"), QStringLiteral("satisfied"), QStringLiteral("frustrated"), QStringLiteral("excited"), QStringLiteral("calm")});
    method_ = new QComboBox(controls);
    method_->addItems({QStringLiteral("auto"), QStringLiteral("umap"), QStringLiteral("pca"), QStringLiteral("random")});
    method_->setCurrentText(QStringLiteral("pca"));
    layoutMode_ = new QComboBox(controls);
    layoutMode_->addItems({
        QStringLiteral("live flow"),
        QStringLiteral("radial flow"),
        QStringLiteral("timeline flow"),
        QStringLiteral("orbit flow"),
        QStringLiteral("projection"),
    });
    layoutMode_->setCurrentText(QStringLiteral("live flow"));
    colorBy_ = new QComboBox(controls);
    colorBy_->addItems({QStringLiteral("kind"), QStringLiteral("lane"), QStringLiteral("node_type"), QStringLiteral("emotion"), QStringLiteral("salience"), QStringLiteral("somatic_tag"), QStringLiteral("embedding_model")});
    colorBy_->setCurrentText(QStringLiteral("lane")); // Default to the new lane mode
    limit_ = new QSpinBox(controls);
    limit_->setRange(20, 500);
    limit_->setSingleStep(20);
    limit_->setValue(180);
    ageDays_ = new QSpinBox(controls);
    ageDays_->setRange(0, 3650);
    ageDays_->setSpecialValueText(QStringLiteral("all"));
    edgeConfidence_ = new QDoubleSpinBox(controls);
    edgeConfidence_->setRange(0.0, 1.0);
    edgeConfidence_->setSingleStep(0.01);
    edgeConfidence_->setValue(0.18);
    includeMemories_ = new QCheckBox(QStringLiteral("include distilled memories"), controls);
    includeMemories_->setChecked(true);
    includeProposals_ = new QCheckBox(QStringLiteral("include reflective proposals"), controls);
    includeProposals_->setChecked(true);
    showEdges_ = new QCheckBox(QStringLiteral("show edges"), controls);
    showEdges_->setChecked(true);
    form->addRow(QStringLiteral("Query"), query_);
    form->addRow(QStringLiteral("Session"), session_);
    form->addRow(QStringLiteral("Kind"), kind_);
    form->addRow(QStringLiteral("Emotion"), emotion_);
    form->addRow(QStringLiteral("Projection"), method_);
    form->addRow(QStringLiteral("Layout"), layoutMode_);
    form->addRow(QStringLiteral("Color"), colorBy_);
    form->addRow(QStringLiteral("Limit"), limit_);
    form->addRow(QStringLiteral("Max age days"), ageDays_);
    form->addRow(QStringLiteral("Min edge"), edgeConfidence_);
    form->addRow(QString(), includeMemories_);
    form->addRow(QString(), includeProposals_);
    form->addRow(QString(), showEdges_);
    controlLayout->addLayout(form);

    auto *apply = new QPushButton(QStringLiteral("Apply Filters"), controls);
    connect(apply, &QPushButton::clicked, this, &MemoryWindow::loadLandscape);
    connect(kind_, &QComboBox::currentTextChanged, this, &MemoryWindow::loadLandscape);
    connect(emotion_, &QComboBox::currentTextChanged, this, &MemoryWindow::loadLandscape);
    connect(method_, &QComboBox::currentTextChanged, this, &MemoryWindow::loadLandscape);
    connect(limit_, &QSpinBox::valueChanged, this, &MemoryWindow::loadLandscape);
    connect(ageDays_, &QSpinBox::valueChanged, this, &MemoryWindow::loadLandscape);
    connect(edgeConfidence_, &QDoubleSpinBox::valueChanged, this, &MemoryWindow::loadLandscape);
    connect(includeMemories_, &QCheckBox::toggled, this, &MemoryWindow::loadLandscape);
    connect(includeProposals_, &QCheckBox::toggled, this, &MemoryWindow::loadLandscape);
    controlLayout->addWidget(apply);

    retrievalQuery_ = new QLineEdit(controls);
    retrievalQuery_->setPlaceholderText(QStringLiteral("retrieval query"));
    retrievalLimit_ = new QSpinBox(controls);
    retrievalLimit_->setRange(3, 40);
    retrievalLimit_->setValue(12);
    retrievalConfidence_ = new QDoubleSpinBox(controls);
    retrievalConfidence_->setRange(0.0, 1.0);
    retrievalConfidence_->setSingleStep(0.01);
    retrievalConfidence_->setValue(0.15);
    auto *retrievalForm = new QFormLayout;
    retrievalForm->addRow(QStringLiteral("Inspect"), retrievalQuery_);
    retrievalForm->addRow(QStringLiteral("Results"), retrievalLimit_);
    retrievalForm->addRow(QStringLiteral("Min confidence"), retrievalConfidence_);
    controlLayout->addLayout(retrievalForm);
    auto *inspect = new QPushButton(QStringLiteral("Inspect Retrieval"), controls);
    connect(inspect, &QPushButton::clicked, this, &MemoryWindow::inspectRetrieval);
    controlLayout->addWidget(inspect);
    controlLayout->addStretch(1);

    atlas_ = new MemoryAtlasView(splitter);
    auto *right = new QWidget(splitter);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(8, 0, 0, 0);

    rightContent_ = new QSplitter(Qt::Horizontal, right);
    auto *rightContent = rightContent_;
    rightContent->setChildrenCollapsible(false);
    rightContent->setHandleWidth(6);
    auto *contentPane = new QWidget(rightContent);
    auto *contentPaneLayout = new QVBoxLayout(contentPane);
    contentPaneLayout->setContentsMargins(0, 0, 0, 0);
    contentPaneLayout->addWidget(atlas_, 3);

    thoughtFlowPanel_ = new QWidget(rightContent);
    auto *thoughtPanelLayout = new QVBoxLayout(thoughtFlowPanel_);
    thoughtPanelLayout->setContentsMargins(0, 0, 0, 0);
    thoughtPanelLayout->setSpacing(4);
    auto *thoughtTitle = new QLabel(QStringLiteral("Live Thought Flow"), thoughtFlowPanel_);
    thoughtTitle->setObjectName(QStringLiteral("MutedLabel"));
    thoughtPanelLayout->addWidget(thoughtTitle);
    thoughtFlow_ = new QTextEdit(thoughtFlowPanel_);
    thoughtFlow_->setReadOnly(true);
    thoughtFlow_->setObjectName(QStringLiteral("ThoughtFlow"));
    thoughtFlow_->setPlaceholderText(QStringLiteral("Waiting for live atlas activity..."));
    thoughtFlow_->setMinimumHeight(90);
    thoughtFlow_->document()->setMaximumBlockCount(600);
    thoughtFlow_->setAcceptRichText(true);
    thoughtFlow_->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    thoughtPanelLayout->addWidget(thoughtFlow_);
    thoughtFlowPanel_->setMinimumWidth(300);
    thoughtFlowPanel_->setMaximumWidth(480);
    thoughtFlowPanel_->setVisible(showThoughtFlow_->isChecked());
    rightContent->addWidget(contentPane);
    rightContent->addWidget(thoughtFlowPanel_);
    rightContent->setStretchFactor(0, 4);
    rightContent->setStretchFactor(1, 1);

    visualPanel_ = new QWidget(contentPane);
    auto *visualPanel = visualPanel_;
    visualPanel->setObjectName(QStringLiteral("MemoryDistributionContext"));
    auto *visualLayout = new QVBoxLayout(visualPanel);
    visualLayout->setContentsMargins(0, 4, 0, 4);
    visualLayout->setSpacing(4);
    auto *distributionTitle = new QLabel(QStringLiteral("Distribution context"), visualPanel);
    distributionTitle->setObjectName(QStringLiteral("MutedLabel"));
    distributionSummary_ = new QLabel(QStringLiteral("Distribution context will update after the atlas loads."), visualPanel);
    distributionSummary_->setObjectName(QStringLiteral("MutedLabel"));
    distributionSummary_->setWordWrap(true);
    distributionSummary_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    visualLayout->addWidget(distributionTitle);
    visualLayout->addWidget(distributionSummary_);
    contentPaneLayout->addWidget(visualPanel);

    detailTabs_ = new QTabWidget(contentPane);
    auto *tabs = detailTabs_;
    selection_ = new QTextEdit(tabs);
    selection_->setReadOnly(true);
    nodeDetail_ = new JsonViewWidget(tabs);
    timeline_ = new JsonViewWidget(tabs);
    retrieval_ = new JsonViewWidget(tabs);
    rawLandscape_ = new JsonViewWidget(tabs);
    tabs->addTab(selection_, QStringLiteral("Selection"));
    tabs->addTab(nodeDetail_, QStringLiteral("Node Detail"));
    tabs->addTab(timeline_, QStringLiteral("Timeline"));
    tabs->addTab(retrieval_, QStringLiteral("Retrieval"));
    tabs->addTab(rawLandscape_, QStringLiteral("Raw Atlas"));
    contentPaneLayout->addWidget(tabs, 1);

    // New visualization tabs
    vizTabs_ = new QTabWidget(contentPane);
    auto *vizTabs = vizTabs_;

    // Insights tab: 3x3 grid of new widgets
    auto *insightsPane = new QWidget(vizTabs);
    auto *insightsGrid = new QGridLayout(insightsPane);
    insightsGrid->setContentsMargins(4, 4, 4, 4);
    insightsGrid->setSpacing(6);

    musubiRadar_ = new MusubiRadarWidget(insightsPane);
    tomBeliefGraph_ = new TomBeliefGraphWidget(insightsPane);
    somaticGauge_ = new SomaticGaugeWidget(insightsPane);
    creativeLadder_ = new CreativeLadderWidget(insightsPane);
    affectiveHeatmap_ = new AffectiveHeatmapWidget(insightsPane);
    consolidationRiver_ = new ConsolidationRiverWidget(insightsPane);
    sessionSwimLanes_ = new SessionSwimLanesWidget(insightsPane);
    daydreamSignalMap_ = new DaydreamSignalMapWidget(insightsPane);
    systemHealth_ = new SystemHealthWidget(insightsPane);

    insightsGrid->addWidget(createInsightPanel(
                                QStringLiteral("musubi"),
                                QStringLiteral("Relational state from the identity model: trust, resonance, presence, attunement, and composite musubi."),
                                musubiRadar_,
                                {QStringLiteral("/api/identity/musubi")},
                                insightsPane),
                            0, 0);
    insightsGrid->addWidget(createInsightPanel(
                                QStringLiteral("tom"),
                                QStringLiteral("Theory-of-mind records: recent beliefs, contradictions, and active or resolved intentions."),
                                tomBeliefGraph_,
                                {QStringLiteral("/api/identity/tom?limit=20")},
                                insightsPane),
                            0, 1);
    insightsGrid->addWidget(createInsightPanel(
                                QStringLiteral("somatic"),
                                QStringLiteral("Current somatic variables from the identity runtime: energy, focus, tension, and valence."),
                                somaticGauge_,
                                {QStringLiteral("/api/identity/somatic")},
                                insightsPane),
                            0, 2);
    insightsGrid->addWidget(createInsightPanel(
                                QStringLiteral("creative"),
                                QStringLiteral("Daydream work movement: sparks, notes, artifacts, micro-tasks, projects, and work streams."),
                                creativeLadder_,
                                {QStringLiteral("/api/daydream/promotions?limit=30"), QStringLiteral("/api/daydream/sparks?limit=30")},
                                insightsPane),
                            1, 0);
    insightsGrid->addWidget(createInsightPanel(
                                QStringLiteral("affective"),
                                QStringLiteral("Affective registry trend over time, using risk and primary emotion at the hour each snapshot was recorded."),
                                affectiveHeatmap_,
                                {QStringLiteral("/api/monitor/affective-trends?limit=40")},
                                insightsPane),
                            1, 1);
    insightsGrid->addWidget(createInsightPanel(
                                QStringLiteral("consolidation"),
                                QStringLiteral("Memory consolidation activity from episode time bins plus recent daydream reflection counts."),
                                consolidationRiver_,
                                {QStringLiteral("/api/memory/episodes?limit=50"), QStringLiteral("/api/daydream/summary?limit=24")},
                                insightsPane),
                            1, 2);
    insightsGrid->addWidget(createInsightPanel(
                                QStringLiteral("sessions"),
                                QStringLiteral("Telemetry sessions and recent events rendered as chronological lanes."),
                                sessionSwimLanes_,
                                {QStringLiteral("/api/telemetry/sessions?limit=20"), QStringLiteral("/api/telemetry/events?limit=100")},
                                insightsPane),
                            2, 0);
    insightsGrid->addWidget(createInsightPanel(
                                QStringLiteral("daydream"),
                                QStringLiteral("Recent daydream signals with usefulness or confidence strength and source route."),
                                daydreamSignalMap_,
                                {QStringLiteral("/api/daydream/signals?limit=50"), QStringLiteral("/api/daydream/summary?limit=24")},
                                insightsPane),
                            2, 1);
    insightsGrid->addWidget(createInsightPanel(
                                QStringLiteral("health"),
                                QStringLiteral("Health and runtime checks mapped only from live monitor endpoints."),
                                systemHealth_,
                                {QStringLiteral("/api/monitor/health"), QStringLiteral("/api/monitor/runtime")},
                                insightsPane),
                            2, 2);

    vizTabs->addTab(insightsPane, QStringLiteral("Insights"));

    // 3D Atlas tab
    auto *constellationPane = new QWidget(vizTabs);
    auto *constellationLayout = new QVBoxLayout(constellationPane);
    constellationLayout->setContentsMargins(0, 0, 0, 0);
    constellation3D_ = new MemoryConstellation3D(constellationPane);
    constellationLayout->addWidget(constellation3D_);
    vizTabs->addTab(constellationPane, QStringLiteral("3D Atlas"));

    contentPaneLayout->addWidget(vizTabs, 1);

    connect(constellation3D_, &MemoryConstellation3D::nodeSelected, this, [this](const QJsonObject &node) {
        renderSelectedNode(node);
        const QString nodeId = node.value(QStringLiteral("node_id")).toString();
        if (!nodeId.startsWith(QStringLiteral("activity:")))
            loadNodeDetail(nodeId);
    });
    rightLayout->addWidget(rightContent, 1);

    splitter->addWidget(controls);
    splitter->addWidget(right);
    splitter->setStretchFactor(1, 1);
    root->addWidget(splitter, 1);

    connect(resetView, &QPushButton::clicked, atlas_, &MemoryAtlasView::resetView);
    connect(showEdges_, &QCheckBox::toggled, atlas_, &MemoryAtlasView::setShowEdges);
    connect(showEdges_, &QCheckBox::toggled, this, [this](bool checked) {
        if (atlasPopout_)
            atlasPopout_->setShowEdges(checked);
    });
    connect(colorBy_, &QComboBox::currentTextChanged, atlas_, &MemoryAtlasView::setColorMode);
    connect(colorBy_, &QComboBox::currentTextChanged, this, [this](const QString &mode) {
        if (atlasPopout_)
            atlasPopout_->setColorMode(mode);
        if (constellation3D_)
            constellation3D_->setColorMode(mode);
        if (constellation3DPopout_)
            constellation3DPopout_->setColorMode(mode);
    });
    connect(layoutMode_, &QComboBox::currentTextChanged, atlas_, &MemoryAtlasView::setLayoutMode);
    connect(layoutMode_, &QComboBox::currentTextChanged, this, [this](const QString &mode) {
        if (atlasPopout_)
            atlasPopout_->setLayoutMode(mode);
    });
    connect(atlas_, &MemoryAtlasView::nodeSelected, this, [this](const QJsonObject &node) {
        renderSelectedNode(node);
        const QString nodeId = node.value(QStringLiteral("node_id")).toString();
        if (!nodeId.startsWith(QStringLiteral("activity:")))
            loadNodeDetail(nodeId);
    });
    connect(showThoughtFlow_, &QCheckBox::toggled, this, [this](bool checked) {
        if (atlasExpanded_)
            return;
        if (thoughtFlowPanel_)
            thoughtFlowPanel_->setVisible(checked);
    });
    connect(query_, &QLineEdit::returnPressed, this, &MemoryWindow::loadLandscape);
    connect(session_, &QLineEdit::returnPressed, this, &MemoryWindow::loadLandscape);
    connect(retrievalQuery_, &QLineEdit::returnPressed, this, &MemoryWindow::inspectRetrieval);

    if (atlas_ && constellation3D_) {
        atlas_->setColorMode(colorBy_->currentText());
        constellation3D_->setColorMode(colorBy_->currentText());
    }

    loadLandscape();
    loadMemoryActivity();
    loadEpisodes();
    loadMusubi();
    loadTomSummary();
    loadSomatic();
    loadCreativePromotions();
    loadAffectiveTrends();
    loadTelemetrySessions();
    loadDaydreamSignals();
    loadSystemHealth();

    refreshTimer_ = new QTimer(this);
    refreshTimer_->setInterval(30000);
    connect(refreshTimer_, &QTimer::timeout, this, [this]() {
        if (autoRefresh_->isChecked())
            loadLandscape();
    });
    refreshTimer_->start();

    activityTimer_ = new QTimer(this);
    activityTimer_->setInterval(10000);
    connect(activityTimer_, &QTimer::timeout, this, &MemoryWindow::loadMemoryActivity);
    activityTimer_->start();

    insightRefreshTimer_ = new QTimer(this);
    insightRefreshTimer_->setInterval(30000);
    realtimeInsightPaths_ = {
        QStringLiteral("/api/identity/musubi"),
        QStringLiteral("/api/identity/tom?limit=20"),
        QStringLiteral("/api/identity/somatic"),
        QStringLiteral("/api/daydream/promotions?limit=30"),
        QStringLiteral("/api/daydream/sparks?limit=30"),
        QStringLiteral("/api/monitor/affective-trends?limit=40"),
        QStringLiteral("/api/memory/episodes?limit=50"),
        QStringLiteral("/api/telemetry/sessions?limit=20"),
        QStringLiteral("/api/telemetry/events?limit=100"),
        QStringLiteral("/api/daydream/signals?limit=50"),
        QStringLiteral("/api/daydream/summary?limit=24"),
        QStringLiteral("/api/monitor/health"),
        QStringLiteral("/api/monitor/runtime"),
    };
    connect(insightRefreshTimer_, &QTimer::timeout, this, &MemoryWindow::refreshInsights);
    insightRefreshTimer_->start();
}

void MemoryWindow::openAtlasPopout()
{
    if (!client_)
        return;

    if (atlasFlowWindow_) {
        atlasFlowWindow_->show();
        atlasFlowWindow_->raise();
        atlasFlowWindow_->activateWindow();
        return;
    }

    auto *content = new QWidget;
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(6);

    atlasPopout_ = new MemoryAtlasView(content);
    atlasPopout_->setColorMode(colorBy_ ? colorBy_->currentText() : QStringLiteral("lane"));
    atlasPopout_->setLayoutMode(layoutMode_ ? layoutMode_->currentText() : QStringLiteral("live flow"));
    atlasPopout_->setShowEdges(showEdges_ ? showEdges_->isChecked() : true);
    if (!latestLandscape_.isEmpty())
        atlasPopout_->setLandscape(latestLandscape_);
    if (!latestActivity_.isEmpty())
        atlasPopout_->setActivity(latestActivity_);
    layout->addWidget(atlasPopout_, 5);

    thoughtFlowPopout_ = new QTextEdit(content);
    thoughtFlowPopout_->setReadOnly(true);
    thoughtFlowPopout_->setObjectName(QStringLiteral("ThoughtFlow"));
    thoughtFlowPopout_->setMinimumHeight(160);
    thoughtFlowPopout_->document()->setMaximumBlockCount(900);
    thoughtFlowPopout_->setAcceptRichText(true);
    thoughtFlowPopout_->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    thoughtFlowPopout_->setPlaceholderText(QStringLiteral("Waiting for live observable cognition..."));
    if (thoughtFlow_)
        thoughtFlowPopout_->setHtml(thoughtFlow_->toHtml());
    layout->addWidget(thoughtFlowPopout_, 2);

    atlasFlowWindow_ = new FloatingWindow(content);
    atlasFlowWindow_->setChromeTitle(QStringLiteral("OpenCAS - 2D Cognitive Flow"));
    atlasFlowWindow_->resize(1040, 760);

    connect(atlasPopout_, &MemoryAtlasView::nodeSelected, this, [this](const QJsonObject &node) {
        renderSelectedNode(node);
        const QString nodeId = node.value(QStringLiteral("node_id")).toString();
        if (!nodeId.startsWith(QStringLiteral("activity:")))
            loadNodeDetail(nodeId);
    });
    connect(atlasFlowWindow_, &FloatingWindow::closed, this, [this](FloatingWindow *window) {
        if (window == atlasFlowWindow_) {
            atlasFlowWindow_ = nullptr;
            atlasPopout_ = nullptr;
            thoughtFlowPopout_ = nullptr;
        }
    });

    atlasFlowWindow_->show();
    atlasFlowWindow_->raise();
    atlasFlowWindow_->activateWindow();
}

void MemoryWindow::openConstellationPopout()
{
    if (!client_)
        return;

    if (constellationFlowWindow_) {
        constellationFlowWindow_->show();
        constellationFlowWindow_->raise();
        constellationFlowWindow_->activateWindow();
        return;
    }

    auto *content = new QWidget;
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);

    constellation3DPopout_ = new MemoryConstellation3D(content);
    constellation3DPopout_->setColorMode(colorBy_ ? colorBy_->currentText() : QStringLiteral("lane"));
    if (!latestLandscape_.isEmpty())
        constellation3DPopout_->setLandscape(latestLandscape_);
    if (!latestActivity_.isEmpty())
        constellation3DPopout_->setActivity(latestActivity_);

    layout->addWidget(constellation3DPopout_);

    constellationFlowWindow_ = new FloatingWindow(content);
    constellationFlowWindow_->setChromeTitle(QStringLiteral("OpenCAS - 3D Cognitive Flow"));
    constellationFlowWindow_->resize(880, 620);

    connect(constellation3DPopout_, &MemoryConstellation3D::nodeSelected, this, [this](const QJsonObject &node) {
        renderSelectedNode(node);
        const QString nodeId = node.value(QStringLiteral("node_id")).toString();
        if (!nodeId.startsWith(QStringLiteral("activity:")))
            loadNodeDetail(nodeId);
    });
    connect(constellationFlowWindow_, &FloatingWindow::closed, this, [this](FloatingWindow *window) {
        if (window == constellationFlowWindow_) {
            constellationFlowWindow_ = nullptr;
            constellation3DPopout_ = nullptr;
        }
    });

    constellationFlowWindow_->show();
    constellationFlowWindow_->raise();
    constellationFlowWindow_->activateWindow();
}

void MemoryWindow::setAtlasExpanded(bool expanded)
{
    atlasExpanded_ = expanded;
    if (expandAtlas_)
        expandAtlas_->setText(expanded ? QStringLiteral("Restore Atlas") : QStringLiteral("Expand Atlas"));

    if (stats_)
        stats_->setVisible(!expanded);
    if (controlsPane_)
        controlsPane_->setVisible(!expanded);
    if (visualPanel_)
        visualPanel_->setVisible(!expanded);
    if (detailTabs_)
        detailTabs_->setVisible(!expanded);
    if (vizTabs_)
        vizTabs_->setVisible(!expanded);
    if (thoughtFlowPanel_)
        thoughtFlowPanel_->setVisible(!expanded && showThoughtFlow_ && showThoughtFlow_->isChecked());

    if (mainSplitter_) {
        if (expanded)
            mainSplitter_->setSizes({0, 1});
        else
            mainSplitter_->setSizes({280, qMax(720, width() - 280)});
    }
    if (rightContent_) {
        if (expanded)
            rightContent_->setSizes({1, 0});
        else
            rightContent_->setSizes({4, 1});
    }
    if (atlas_)
        atlas_->update();
}

bool MemoryWindow::hasAtlasViewForTest() const
{
    return atlas_ != nullptr;
}

int MemoryWindow::defaultNodeLimitForTest() const
{
    return limit_ ? limit_->value() : 0;
}

int MemoryWindow::visualChartCountForTest() const
{
    return 0;
}

bool MemoryWindow::distributionsAreSecondaryForTest() const
{
    return visualPanel_ && distributionSummary_ && visualChartCountForTest() == 0;
}

int MemoryWindow::insightWidgetCountForTest() const
{
    return insightPanels_.size();
}

bool MemoryWindow::insightPanelsExposeConnectionStateForTest() const
{
    if (insightPanels_.isEmpty())
        return false;
    for (auto it = insightPanels_.constBegin(); it != insightPanels_.constEnd(); ++it) {
        if (!it.value().status || it.value().endpoints.isEmpty())
            return false;
    }
    return true;
}

bool MemoryWindow::insightPanelsHavePurposeTextForTest() const
{
    if (insightPanels_.isEmpty())
        return false;
    for (auto it = insightPanels_.constBegin(); it != insightPanels_.constEnd(); ++it) {
        if (!it.value().purpose || it.value().purpose->text().trimmed().isEmpty())
            return false;
    }
    return true;
}

QStringList MemoryWindow::insightEndpointPathsForTest() const
{
    QStringList paths;
    for (auto it = insightPanels_.constBegin(); it != insightPanels_.constEnd(); ++it)
        paths.append(it.value().endpoints);
    paths.removeDuplicates();
    return paths;
}

QStringList MemoryWindow::realtimeInsightRefreshPathsForTest() const
{
    return realtimeInsightPaths_;
}

QString MemoryWindow::landscapePath() const
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("limit"), QString::number(limit_->value()));
    query.addQueryItem(QStringLiteral("method"), method_->currentText());
    query.addQueryItem(QStringLiteral("include_memories"), includeMemories_->isChecked() ? QStringLiteral("true") : QStringLiteral("false"));
    query.addQueryItem(QStringLiteral("include_context_proposals"), includeProposals_->isChecked() ? QStringLiteral("true") : QStringLiteral("false"));
    query.addQueryItem(QStringLiteral("min_edge_confidence"), QString::number(edgeConfidence_->value(), 'f', 2));
    addIfPresent(query, QStringLiteral("query"), query_->text());
    addIfPresent(query, QStringLiteral("session_id"), session_->text());
    addIfPresent(query, QStringLiteral("kind"), kind_->currentText());
    addIfPresent(query, QStringLiteral("emotion"), emotion_->currentText());
    if (ageDays_->value() > 0)
        query.addQueryItem(QStringLiteral("max_age_days"), QString::number(ageDays_->value()));
    return pathWithQuery(QStringLiteral("/api/memory/landscape"), query);
}

QString MemoryWindow::retrievalPath() const
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("query"), retrievalQuery_->text().trimmed());
    query.addQueryItem(QStringLiteral("limit"), QString::number(retrievalLimit_->value()));
    query.addQueryItem(QStringLiteral("min_confidence"), QString::number(retrievalConfidence_->value(), 'f', 2));
    query.addQueryItem(QStringLiteral("expand_graph"), QStringLiteral("true"));
    return pathWithQuery(QStringLiteral("/api/memory/retrieval-inspect"), query);
}

void MemoryWindow::loadLandscape()
{
    if (!client_)
        return;
    if (atlasRequestInFlight_) {
        pendingAtlasRefresh_ = true;
        return;
    }

    pendingAtlasRefresh_ = false;
    atlasRequestInFlight_ = true;
    setStatus(QStringLiteral("Loading atlas..."));
    rawLandscape_->setBusy(QStringLiteral("Loading atlas..."));
    client_->get(landscapePath(), [this](const ApiResponse &response) {
        atlasRequestInFlight_ = false;
        if (!response.ok) {
            setStatus(QStringLiteral("Atlas failed: %1").arg(response.errorString));
            rawLandscape_->setError(QStringLiteral("Atlas failed: HTTP %1 - %2").arg(response.statusCode).arg(response.errorString), response.body);
            if (pendingAtlasRefresh_) {
                pendingAtlasRefresh_ = false;
                loadLandscape();
            }
            return;
        }
        const QJsonObject object = response.json.object();
        latestLandscape_ = object;
        atlas_->setLandscape(object);
        if (atlasPopout_)
            atlasPopout_->setLandscape(object);
        if (constellation3DPopout_)
            constellation3DPopout_->setLandscape(object);
        if (constellation3D_)
            constellation3D_->setLandscape(object);
        rawLandscape_->setJson(response.json, response.body);
        renderStats(object.value(QStringLiteral("stats")).toObject());
        setStatus(QStringLiteral("Atlas loaded: %1 nodes, %2 edges").arg(atlas_->nodeCount()).arg(atlas_->edgeCount()));
        if (pendingAtlasRefresh_) {
            pendingAtlasRefresh_ = false;
            loadLandscape();
        }
    });
}

void MemoryWindow::loadMemoryActivity()
{
    if (!client_ || !atlas_)
        return;
    if (!isVisible() && !atlasFlowWindow_ && !constellationFlowWindow_)
        return;
    if (activityRequestInFlight_)
        return;

    activityRequestInFlight_ = true;
    struct ActivityStreamState {
        QJsonObject memory;
        QJsonObject telemetry;
        QJsonObject monitor;
        QJsonObject daydream;
        QJsonObject daydreamReflections;
        QJsonObject cognitive;
        bool memoryLoaded = false;
        bool telemetryLoaded = false;
        bool monitorLoaded = false;
        bool daydreamLoaded = false;
        bool daydreamReflectionsLoaded = false;
        bool cognitiveLoaded = false;
        bool memoryDone = false;
        bool telemetryDone = false;
        bool monitorDone = false;
        bool daydreamDone = false;
        bool daydreamReflectionsDone = false;
        bool cognitiveDone = false;
    };
    const auto state = std::make_shared<ActivityStreamState>();
    const auto finalize = [this, state]() {
        if (!state->memoryDone || !state->telemetryDone || !state->monitorDone || !state->daydreamDone || !state->daydreamReflectionsDone || !state->cognitiveDone)
            return;
        if (!state->memoryLoaded && !state->telemetryLoaded && !state->monitorLoaded && !state->daydreamLoaded && !state->daydreamReflectionsLoaded && !state->cognitiveLoaded) {
            activityRequestInFlight_ = false;
            activityFailureStreak_ = qMin(activityFailureStreak_ + 1, 5);
            if (activityTimer_)
                activityTimer_->setInterval(qMin(60000, 10000 * (activityFailureStreak_ + 1)));
            return;
        }
        activityRequestInFlight_ = false;
        activityFailureStreak_ = 0;
        if (activityTimer_ && activityTimer_->interval() != 10000)
            activityTimer_->setInterval(10000);
        QList<QJsonObject> activitySources;
        if (state->cognitiveLoaded)
            activitySources.append(state->cognitive);
        if (state->telemetryLoaded)
            activitySources.append(state->telemetry);
        if (state->monitorLoaded)
            activitySources.append(state->monitor);
        if (state->daydreamLoaded)
            activitySources.append(state->daydream);
        if (state->daydreamReflectionsLoaded)
            activitySources.append(state->daydreamReflections);
        const QJsonObject merged = mergeActivityStreams(state->memory, activitySources);
        if (merged.isEmpty())
            return;
        latestActivity_ = merged;
        atlas_->setActivity(merged);
        if (atlasPopout_)
            atlasPopout_->setActivity(merged);
        if (constellation3D_)
            constellation3D_->setActivity(merged);
        if (constellation3DPopout_)
            constellation3DPopout_->setActivity(merged);
        renderThoughtFlow(merged);
    };

    client_->get(QStringLiteral("/api/memory/activity?window_seconds=180&limit=60"), [this, state, finalize](const ApiResponse &response) {
        if (response.ok)
            state->memory = response.json.object();
        state->memoryLoaded = response.ok;
        state->memoryDone = true;
        finalize();
    });
    client_->get(QStringLiteral("/api/telemetry/events?limit=80"), [this, state, finalize](const ApiResponse &response) {
        if (response.ok)
            state->telemetry = response.json.object();
        state->telemetryLoaded = response.ok;
        state->telemetryDone = true;
        finalize();
    });
    client_->get(QStringLiteral("/api/monitor/events?limit=60"), [this, state, finalize](const ApiResponse &response) {
        if (response.ok)
            state->monitor = response.json.object();
        state->monitorLoaded = response.ok;
        state->monitorDone = true;
        finalize();
    });
    client_->get(QStringLiteral("/api/daydream/signals?limit=24"), [this, state, finalize](const ApiResponse &response) {
        if (response.ok)
            state->daydream = response.json.object();
        state->daydreamLoaded = response.ok;
        state->daydreamDone = true;
        finalize();
    });
    client_->get(QStringLiteral("/api/daydream/reflections?limit=12"), [this, state, finalize](const ApiResponse &response) {
        if (response.ok)
            state->daydreamReflections = response.json.object();
        state->daydreamReflectionsLoaded = response.ok;
        state->daydreamReflectionsDone = true;
        finalize();
    });
    client_->get(QStringLiteral("/api/memory/cognitive-flow?window_seconds=300&limit=120"), [this, state, finalize](const ApiResponse &response) {
        if (response.ok)
            state->cognitive = response.json.object();
        state->cognitiveLoaded = response.ok;
        state->cognitiveDone = true;
        finalize();
    });
}

void MemoryWindow::loadEpisodes()
{
    if (!client_)
        return;
    timeline_->setBusy(QStringLiteral("Loading timeline..."));
    client_->get(QStringLiteral("/api/memory/episodes?limit=50"), [this](const ApiResponse &response) {
        if (!response.ok) {
            timeline_->setError(QStringLiteral("Timeline failed: HTTP %1 - %2").arg(response.statusCode).arg(response.errorString), response.body);
            recordInsightSource(QStringLiteral("consolidation"), QStringLiteral("/api/memory/episodes?limit=50"), response, {});
            return;
        }
        timeline_->setJson(response.json, response.body);
        if (consolidationRiver_)
            consolidationRiver_->setEpisodeData(response.json.object());
        const int count = response.json.object().value(QStringLiteral("episodes")).toArray().size();
        recordInsightSource(QStringLiteral("consolidation"), QStringLiteral("/api/memory/episodes?limit=50"), response,
                            QStringLiteral("%1 episodes loaded").arg(count), count == 0);
    });
}

void MemoryWindow::inspectRetrieval()
{
    if (!client_)
        return;
    if (retrievalQuery_->text().trimmed().isEmpty()) {
        retrieval_->setError(QStringLiteral("Enter a retrieval query first."));
        return;
    }
    retrieval_->setBusy(QStringLiteral("Inspecting retrieval..."));
    client_->get(retrievalPath(), [this](const ApiResponse &response) {
        if (!response.ok) {
            retrieval_->setError(QStringLiteral("Retrieval failed: HTTP %1 - %2").arg(response.statusCode).arg(response.errorString), response.body);
            return;
        }
        retrieval_->setJson(response.json, response.body);
    });
}

void MemoryWindow::loadNodeDetail(const QString &nodeId)
{
    if (!client_ || nodeId.isEmpty())
        return;
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("node_id"), nodeId);
    query.addQueryItem(QStringLiteral("limit"), QStringLiteral("18"));
    nodeDetail_->setBusy(QStringLiteral("Loading node detail..."));
    client_->get(pathWithQuery(QStringLiteral("/api/memory/node-detail"), query), [this](const ApiResponse &response) {
        if (!response.ok) {
            nodeDetail_->setError(QStringLiteral("Node detail failed: HTTP %1 - %2").arg(response.statusCode).arg(response.errorString), response.body);
            return;
        }
        nodeDetail_->setJson(response.json, response.body);
    });
}

void MemoryWindow::renderStats(const QJsonObject &stats)
{
    stats_->setText(QStringLiteral("Episodes %1 | Memories %2 | Proposals %3 | Edges %4 | Projection %5 | Embeddingless %6 | Avg edge strength %7")
                        .arg(stats.value(QStringLiteral("visible_episode_count")).toInt())
                        .arg(stats.value(QStringLiteral("visible_memory_count")).toInt())
                        .arg(stats.value(QStringLiteral("visible_context_proposal_count")).toInt())
                        .arg(stats.value(QStringLiteral("visible_edge_count")).toInt())
                        .arg(stats.value(QStringLiteral("projection_method")).toString())
                        .arg(stats.value(QStringLiteral("embeddingless_node_count")).toInt())
                        .arg(stats.value(QStringLiteral("average_edge_strength")).toDouble(), 0, 'f', 3));
    if (!distributionSummary_)
        return;

    QJsonObject lanes = stats.value(QStringLiteral("lane_distribution")).toObject();
    if (lanes.isEmpty())
        lanes = laneDistributionFromLandscape(latestLandscape_);
    distributionSummary_->setText(QStringList{
        distributionLine(QStringLiteral("Node types"), stats.value(QStringLiteral("node_type_distribution")).toObject()),
        distributionLine(QStringLiteral("Kinds"), stats.value(QStringLiteral("kind_distribution")).toObject()),
        distributionLine(QStringLiteral("Edges"), stats.value(QStringLiteral("edge_kind_distribution")).toObject()),
        distributionLine(QStringLiteral("Emotions"), stats.value(QStringLiteral("emotion_distribution")).toObject()),
        distributionLine(QStringLiteral("Models"), stats.value(QStringLiteral("embedding_model_distribution")).toObject()),
        distributionLine(QStringLiteral("Proposal status"), stats.value(QStringLiteral("proposal_status_distribution")).toObject()),
        distributionLine(QStringLiteral("Lanes"), lanes),
    }.join(QStringLiteral(" | ")));
}

void MemoryWindow::renderSelectedNode(const QJsonObject &node)
{
    const QString salience = node.value(QStringLiteral("salience")).isDouble()
        ? QString::number(node.value(QStringLiteral("salience")).toDouble(), 'f', 3)
        : QStringLiteral("-");
    selection_->setPlainText(QStringLiteral("%1\n%2\n\nkind: %3\nproposal kind: %4\nstatus: %5\nsource lane: %6\nsalience: %7\nconfidence: %8\nconnections: %9\nage days: %10\nsession: %11\n\n%12")
                                 .arg(node.value(QStringLiteral("node_id")).toString(),
                                      node.value(QStringLiteral("label")).toString(),
                                      node.value(QStringLiteral("kind")).toString(),
                                      node.value(QStringLiteral("proposal_kind")).toString(QStringLiteral("-")))
                                 .arg(node.value(QStringLiteral("proposal_status")).toString(QStringLiteral("-")),
                                      node.value(QStringLiteral("source_lane")).toString(QStringLiteral("-")),
                                      salience)
                                 .arg(node.value(QStringLiteral("confidence_score")).toDouble(), 0, 'f', 3)
                                 .arg(node.value(QStringLiteral("connection_count")).toInt())
                                 .arg(node.value(QStringLiteral("age_days")).toDouble(), 0, 'f', 3)
                                 .arg(node.value(QStringLiteral("session_id")).toString(),
                                      compactText(node, QStringLiteral("content"), 1200)));
}

QString MemoryWindow::thoughtLineForEvent(const QJsonObject &event, const QJsonObject &nodeMeta) const
{
    const QString laneLabel = laneLabelForEvent(event, nodeMeta);
    const QString color = laneStyleColor(laneLabel);
    const QString nodeId = event.value(QStringLiteral("node_id")).toString();
    const QString nodeLabel = nodeMeta.value(QStringLiteral("label")).toString();
    const QString displayNode = nodeLabel.isEmpty()
                                   ? (nodeId.isEmpty() ? compactText(event, QStringLiteral("event_kind"), 80) : nodeId)
                                   : nodeLabel;
    const QString kind = event.value(QStringLiteral("event_kind")).toString(QStringLiteral("memory_activated"));
    const QString source = event.value(QStringLiteral("activation_source")).toString();
    const QString query = compactText(event, QStringLiteral("query"), 120);
    const QString preview = compactText(event, QStringLiteral("content_preview"), 900);
    const QString thought = compactText(event, QStringLiteral("thought_text"), 1100);
    const QString evidence = compactText(event, QStringLiteral("evidence_text"), 900);
    const QString flowLane = firstEventValueDeep(event, {"flow_lane", "lane_label"});
    const QString laneText = laneDisplay(laneLabel);
    const QString subsystem = firstEventValueDeep(event, {"subsystem", "source_lane", "activation_source"});
    const QString stage = firstEventValueDeep(event, {"pipeline_stage", "stage"});
    const QString operation = firstEventValueDeep(event, {"operation", "tool", "tool_name", "name"});
    const QString result = firstEventValueDeep(event, {"result", "status", "quality_status", "skip_reason"});
    const QString reasoning = firstEventValueDeep(event, {"reasoning", "reason", "bounded_reason", "diagnostic", "route_reason", "hypothesis", "possible_experiment", "bridge", "open_question"});
    const QString model = firstEventValueDeep(event, {"model", "model_id", "resolved_model", "requested_model"});
    const QString nodeRef = firstEventValueDeep(event, {"node_ref", "referenced_event_id", "source_type", "source_id"});
    const QString route = firstEventValueDeep(event, {"suggested_route", "route", "suggested_handler"});
    const QString rank = firstEventValueDeep(event, {"rank"});
    const QString score = firstEventValueDeep(event, {"score", "confidence", "alignment_score", "novelty_score"});
    const QString authority = firstEventValueDeep(event, {"authority", "context_authority"});
    const QString material = firstEventValueDeep(event, {"context_material"});
    const QString spanId = firstEventValueDeep(event, {"span_id"});
    const QString parentSpanId = firstEventValueDeep(event, {"parent_span_id"});
    QString temporalSource = firstEventValueDeep(event, {"temporal_source"});
    if (temporalSource.isEmpty())
        temporalSource = event.value(QStringLiteral("temporal_has_metadata")).toBool(false) ? QStringLiteral("timestamp") : QStringLiteral("missing");
    QString orderLabel = firstEventValueDeep(event, {"temporal_order_label"});
    if (orderLabel.isEmpty() && event.value(QStringLiteral("sequence_index")).isDouble()) {
        const int index = event.value(QStringLiteral("sequence_index")).toInt();
        const int total = event.value(QStringLiteral("sequence_total")).toInt();
        orderLabel = total > 0 ? QStringLiteral("%1/%2").arg(index).arg(total) : QString::number(index);
    }
    const bool decision = event.value(QStringLiteral("decision_signal")).toBool(false)
        || kind.contains(QStringLiteral("decision"), Qt::CaseInsensitive)
        || operation.contains(QStringLiteral("route"), Qt::CaseInsensitive)
        || operation.contains(QStringLiteral("promote"), Qt::CaseInsensitive);
    QString eventTimestamp = event.value(QStringLiteral("timestamp")).toString();
    if (eventTimestamp.isEmpty())
        eventTimestamp = event.value(QStringLiteral("last_activated_at")).toString();
    if (eventTimestamp.isEmpty())
        eventTimestamp = event.value(QStringLiteral("created_at")).toString();
    const QString ts = shortTimestamp(eventTimestamp);

    QStringList details;
    const auto addDetail = [&details](const QString &label, const QString &value) {
        const QString clean = value.trimmed();
        if (!clean.isEmpty())
            details.append(QStringLiteral("<div><b>%1:</b> %2</div>").arg(label.toHtmlEscaped(), clean.toHtmlEscaped()));
    };
    addDetail(QStringLiteral("accessing"), nodeRef.isEmpty() ? displayNode : nodeRef);
    addDetail(QStringLiteral("query"), query);
    addDetail(QStringLiteral("operation"), operation);
    addDetail(QStringLiteral("result"), result);
    addDetail(QStringLiteral("route"), route);
    addDetail(QStringLiteral("flow lane"), flowLane);
    addDetail(QStringLiteral("temporal order"), orderLabel);
    addDetail(QStringLiteral("temporal source"), temporalSource);
    addDetail(QStringLiteral("span"), spanId);
    addDetail(QStringLiteral("parent span"), parentSpanId);
    addDetail(QStringLiteral("retrieval rank"), rank);
    addDetail(QStringLiteral("score"), score);
    addDetail(QStringLiteral("authority"), authority);
    addDetail(QStringLiteral("material"), material);
    addDetail(QStringLiteral("observable thought"), thought);
    addDetail(QStringLiteral("reasoning evidence"), reasoning);
    addDetail(QStringLiteral("evidence"), evidence);
    addDetail(QStringLiteral("content"), preview);
    addDetail(QStringLiteral("model route"), model);

    return QStringLiteral(
        "<div style='margin:8px 0 10px 0; padding:8px; border-left:3px solid %1; background:rgba(15,23,42,0.34);'>"
        "<div><span style='color:%1'><b>%2</b> %3</span> <b>%4</b>%5</div>"
        "<div style='color:#94a3b8'>%6%7%8</div>"
        "%9"
        "</div>")
        .arg(color,
             ts.toHtmlEscaped(),
             laneText.toHtmlEscaped(),
             displayNode.toHtmlEscaped(),
             decision ? QStringLiteral(" <span style='color:#fbbf24'>(decision)</span>") : QString(),
             kind.toHtmlEscaped(),
             subsystem.isEmpty() ? QString() : QStringLiteral(" | subsystem:%1").arg(subsystem.toHtmlEscaped()),
             stage.isEmpty() ? QString() : QStringLiteral(" | stage:%1").arg(stage.toHtmlEscaped()),
             details.join(QString()));
}

QString MemoryWindow::thoughtLineForTest(const QJsonObject &event, const QJsonObject &nodeMeta) const
{
    return thoughtLineForEvent(event, nodeMeta);
}

void MemoryWindow::appendThoughtLine(const QString &htmlLine)
{
    if (thoughtFlow_)
        thoughtFlow_->append(htmlLine);
    if (thoughtFlowPopout_)
        thoughtFlowPopout_->append(htmlLine);
}

void MemoryWindow::renderThoughtFlow(const QJsonObject &activity)
{
    if (!thoughtFlow_)
        return;

    const QJsonArray events = activity.value(QStringLiteral("events")).toArray();
    if (events.isEmpty())
        return;

    const QJsonObject landscape = rawLandscape_ ? rawLandscape_->json().object() : QJsonObject();
    int appended = 0;
    for (int i = 0; i < events.size(); ++i) {
        const QJsonObject event = events.at(i).toObject();
        const QString kind = event.value(QStringLiteral("event_kind")).toString();
        const QString message = event.value(QStringLiteral("message")).toString();
        const bool lowInfoNoise = event.value(QStringLiteral("is_noise")).toBool(false)
            || (kind.compare(QStringLiteral("diagnostic_run"), Qt::CaseInsensitive) == 0
                && (message.contains(QStringLiteral("Doctor telemetry probe"), Qt::CaseInsensitive)
                    || message.contains(QStringLiteral("HealthMonitor sweep"), Qt::CaseInsensitive)));
        if (lowInfoNoise)
            continue;
        QString eventKey = event.value(QStringLiteral("event_id")).toString();
        if (eventKey.isEmpty()) {
            eventKey = QStringLiteral("%1|%2|%3")
                .arg(event.value(QStringLiteral("timestamp")).toString())
                .arg(event.value(QStringLiteral("node_id")).toString())
                .arg(event.value(QStringLiteral("content_preview")).toString().left(80));
        }
        if (seenFlowEventIds_.contains(eventKey))
            continue;
        seenFlowEventIds_.insert(eventKey);

        const QString nodeId = event.value(QStringLiteral("node_id")).toString();
        appendThoughtLine(thoughtLineForEvent(event, nodeMetaForId(landscape, nodeId)));
        ++appended;
    }

    if (appended == 0 && thoughtFlow_->toPlainText().isEmpty())
        appendThoughtLine(QStringLiteral("<i>Waiting for first meaningful event...</i>"));
}

void MemoryWindow::setStatus(const QString &status)
{
    if (status_)
        status_->setText(status);
}

QWidget *MemoryWindow::createInsightPanel(const QString &key, const QString &purpose, QWidget *visual, const QStringList &endpoints, QWidget *parent)
{
    auto *panel = new QWidget(parent);
    panel->setObjectName(QStringLiteral("insight-panel-%1").arg(key));
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(3);
    layout->addWidget(visual, 1);

    auto *purposeLabel = new QLabel(purpose, panel);
    purposeLabel->setObjectName(QStringLiteral("insight-purpose-%1").arg(key));
    purposeLabel->setWordWrap(true);
    purposeLabel->setStyleSheet(QStringLiteral("color:%1; font-size:10px;").arg(Theme::muted));
    layout->addWidget(purposeLabel);

    auto *statusLabel = new QLabel(panel);
    statusLabel->setObjectName(QStringLiteral("insight-status-%1").arg(key));
    statusLabel->setWordWrap(true);
    statusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    statusLabel->setToolTip(endpoints.join(QStringLiteral("\n")));
    statusLabel->setStyleSheet(QStringLiteral("color:%1; font-size:10px;").arg(Theme::muted));
    layout->addWidget(statusLabel);

    InsightPanel insight;
    insight.purpose = purposeLabel;
    insight.status = statusLabel;
    insight.endpoints = endpoints;
    for (const QString &endpoint : endpoints) {
        insight.sourceStates.insert(endpoint, QStringLiteral("waiting"));
        insight.sourceLevels.insert(endpoint, QStringLiteral("loading"));
    }
    insightPanels_.insert(key, insight);
    recordInsightSource(key, endpoints.isEmpty() ? QString() : endpoints.first(), ApiResponse{}, QStringLiteral("waiting for first response"), true);
    return panel;
}

void MemoryWindow::recordInsightSource(const QString &key, const QString &endpoint, const ApiResponse &response, const QString &summary, bool empty)
{
    if (!insightPanels_.contains(key))
        return;
    InsightPanel &panel = insightPanels_[key];
    QString level = QStringLiteral("connected");
    QString text = summary;
    if (!response.ok) {
        if (response.statusCode == 0 && response.errorString.isEmpty()) {
            level = QStringLiteral("loading");
            text = QStringLiteral("waiting for first response");
        } else {
            level = response.statusCode == 0 ? QStringLiteral("offline") : QStringLiteral("error");
            text = QStringLiteral("HTTP %1: %2").arg(response.statusCode).arg(response.errorString);
        }
    } else if (empty) {
        level = QStringLiteral("empty");
        if (text.isEmpty())
            text = QStringLiteral("connected, no records returned");
    } else if (text.isEmpty()) {
        text = QStringLiteral("connected");
    }
    panel.sourceLevels.insert(endpoint, level);
    panel.sourceStates.insert(endpoint, text);

    QString strongest = QStringLiteral("connected");
    QStringList parts;
    for (const QString &source : panel.endpoints) {
        const QString sourceLevel = panel.sourceLevels.value(source, QStringLiteral("loading"));
        const QString state = panel.sourceStates.value(source, QStringLiteral("waiting"));
        if (sourceLevel == QStringLiteral("error") || sourceLevel == QStringLiteral("offline"))
            strongest = sourceLevel;
        else if (strongest == QStringLiteral("connected") && sourceLevel == QStringLiteral("empty"))
            strongest = QStringLiteral("empty");
        else if (strongest == QStringLiteral("connected") && sourceLevel == QStringLiteral("loading"))
            strongest = QStringLiteral("loading");
        parts.append(QStringLiteral("%1: %2").arg(source, state));
    }

    QString color = Theme::green;
    if (strongest == QStringLiteral("loading"))
        color = Theme::muted;
    else if (strongest == QStringLiteral("empty"))
        color = Theme::amber;
    else if (strongest == QStringLiteral("error") || strongest == QStringLiteral("offline"))
        color = Theme::red;
    if (panel.status) {
        panel.status->setStyleSheet(QStringLiteral("color:%1; font-size:10px;").arg(color));
        panel.status->setText(parts.join(QStringLiteral(" | ")));
    }
}

void MemoryWindow::refreshInsights()
{
    loadMusubi();
    loadTomSummary();
    loadSomatic();
    loadCreativePromotions();
    loadAffectiveTrends();
    loadEpisodes();
    loadTelemetrySessions();
    loadDaydreamSignals();
    loadSystemHealth();
}

void MemoryWindow::loadMusubi()
{
    if (!client_ || !musubiRadar_) return;
    client_->get(QStringLiteral("/api/identity/musubi"), [this](const ApiResponse &response) {
        if (!response.ok) {
            recordInsightSource(QStringLiteral("musubi"), QStringLiteral("/api/identity/musubi"), response, {});
            return;
        }
        const QJsonObject object = response.json.object();
        if (musubiRadar_)
            musubiRadar_->setData(object);
        const QJsonObject dimensions = object.value(QStringLiteral("dimensions")).toObject();
        const bool empty = dimensions.isEmpty() && !object.value(QStringLiteral("musubi")).isDouble();
        recordInsightSource(QStringLiteral("musubi"), QStringLiteral("/api/identity/musubi"), response,
                            empty ? QStringLiteral("connected, no musubi dimensions") : QStringLiteral("musubi %1 from %2")
                                .arg(object.value(QStringLiteral("musubi")).toDouble(), 0, 'f', 2)
                                .arg(object.value(QStringLiteral("source_tag")).toString(QStringLiteral("identity"))),
                            empty);
    });
}

void MemoryWindow::loadTomSummary()
{
    if (!client_ || !tomBeliefGraph_) return;
    client_->get(QStringLiteral("/api/identity/tom?limit=20"), [this](const ApiResponse &response) {
        if (!response.ok) {
            recordInsightSource(QStringLiteral("tom"), QStringLiteral("/api/identity/tom?limit=20"), response, {});
            return;
        }
        const QJsonObject object = response.json.object();
        if (tomBeliefGraph_)
            tomBeliefGraph_->setData(object);
        QJsonArray beliefs = object.value(QStringLiteral("beliefs")).toArray();
        if (beliefs.isEmpty())
            beliefs = object.value(QStringLiteral("recent_beliefs")).toArray();
        QJsonArray intentions = object.value(QStringLiteral("intentions")).toArray();
        if (intentions.isEmpty())
            intentions = object.value(QStringLiteral("recent_intentions")).toArray();
        const bool empty = beliefs.isEmpty() && intentions.isEmpty();
        recordInsightSource(QStringLiteral("tom"), QStringLiteral("/api/identity/tom?limit=20"), response,
                            QStringLiteral("%1 beliefs, %2 intentions").arg(beliefs.size()).arg(intentions.size()),
                            empty);
    });
}

void MemoryWindow::loadSomatic()
{
    if (!client_ || !somaticGauge_) return;
    client_->get(QStringLiteral("/api/identity/somatic"), [this](const ApiResponse &response) {
        if (!response.ok) {
            recordInsightSource(QStringLiteral("somatic"), QStringLiteral("/api/identity/somatic"), response, {});
            return;
        }
        const QJsonObject obj = response.json.object();
        const QJsonObject state = obj.value(QStringLiteral("state")).toObject(obj);
        if (somaticGauge_)
            somaticGauge_->setData(state);
        const bool empty = state.isEmpty();
        recordInsightSource(QStringLiteral("somatic"), QStringLiteral("/api/identity/somatic"), response,
                            QStringLiteral("energy %1, focus %2, tension %3, valence %4")
                                .arg(state.value(QStringLiteral("energy")).toDouble(), 0, 'f', 2)
                                .arg(state.value(QStringLiteral("focus")).toDouble(), 0, 'f', 2)
                                .arg(state.value(QStringLiteral("tension")).toDouble(), 0, 'f', 2)
                                .arg(state.value(QStringLiteral("valence")).toDouble(), 0, 'f', 2),
                            empty);
    });
}

void MemoryWindow::loadCreativePromotions()
{
    if (!client_ || !creativeLadder_) return;
    struct CreativeLoadState {
        QJsonObject promotions;
        QJsonObject sparks;
        ApiResponse promotionsResponse;
        ApiResponse sparksResponse;
        bool promotionsDone = false;
        bool sparksDone = false;
    };
    const auto state = std::make_shared<CreativeLoadState>();
    const auto finalize = [this, state]() {
        if (!state->promotionsDone || !state->sparksDone)
            return;
        if (state->promotionsResponse.ok && creativeLadder_) {
            creativeLadder_->setPromotions(state->promotions);
            QJsonArray workItems = state->promotions.value(QStringLiteral("work_items")).toArray();
            if (workItems.isEmpty())
                workItems = state->promotions.value(QStringLiteral("promotions")).toArray();
            const int work = workItems.size();
            const int proposals = state->promotions.value(QStringLiteral("context_proposals")).toArray().size();
            recordInsightSource(QStringLiteral("creative"), QStringLiteral("/api/daydream/promotions?limit=30"), state->promotionsResponse,
                                QStringLiteral("%1 work items, %2 proposals").arg(work).arg(proposals), work == 0 && proposals == 0);
        } else {
            recordInsightSource(QStringLiteral("creative"), QStringLiteral("/api/daydream/promotions?limit=30"), state->promotionsResponse, {});
        }
        if (state->sparksResponse.ok && creativeLadder_) {
            creativeLadder_->setSparks(state->sparks);
            QJsonArray sparkItems = state->sparks.value(QStringLiteral("items")).toArray();
            if (sparkItems.isEmpty())
                sparkItems = state->sparks.value(QStringLiteral("sparks")).toArray();
            const int sparks = sparkItems.size();
            recordInsightSource(QStringLiteral("creative"), QStringLiteral("/api/daydream/sparks?limit=30"), state->sparksResponse,
                                QStringLiteral("%1 sparks").arg(sparks), sparks == 0);
        } else {
            recordInsightSource(QStringLiteral("creative"), QStringLiteral("/api/daydream/sparks?limit=30"), state->sparksResponse, {});
        }
    };
    client_->get(QStringLiteral("/api/daydream/promotions?limit=30"), [state, finalize](const ApiResponse &response) {
        state->promotionsResponse = response;
        if (response.ok)
            state->promotions = response.json.object();
        state->promotionsDone = true;
        finalize();
    });
    client_->get(QStringLiteral("/api/daydream/sparks?limit=30"), [state, finalize](const ApiResponse &response) {
        state->sparksResponse = response;
        if (response.ok)
            state->sparks = response.json.object();
        state->sparksDone = true;
        finalize();
    });
}

void MemoryWindow::loadAffectiveTrends()
{
    if (!client_ || !affectiveHeatmap_) return;
    client_->get(QStringLiteral("/api/monitor/affective-trends?limit=40"), [this](const ApiResponse &response) {
        if (!response.ok) {
            recordInsightSource(QStringLiteral("affective"), QStringLiteral("/api/monitor/affective-trends?limit=40"), response, {});
            return;
        }
        const QJsonObject object = response.json.object();
        if (affectiveHeatmap_)
            affectiveHeatmap_->setData(object);
        const QJsonArray series = object.value(QStringLiteral("series")).toArray();
        const QJsonObject trend = object.value(QStringLiteral("trend")).toObject();
        recordInsightSource(QStringLiteral("affective"), QStringLiteral("/api/monitor/affective-trends?limit=40"), response,
                            QStringLiteral("%1 samples, %2").arg(series.size()).arg(trend.value(QStringLiteral("direction")).toString(QStringLiteral("trend"))),
                            series.isEmpty());
    });
}

void MemoryWindow::loadTelemetrySessions()
{
    if (!client_ || !sessionSwimLanes_) return;
    client_->get(QStringLiteral("/api/telemetry/sessions?limit=20"), [this](const ApiResponse &response) {
        if (!response.ok) {
            recordInsightSource(QStringLiteral("sessions"), QStringLiteral("/api/telemetry/sessions?limit=20"), response, {});
            return;
        }
        const QJsonObject object = response.json.object();
        if (sessionSwimLanes_)
            sessionSwimLanes_->setSessions(object);
        const int count = object.value(QStringLiteral("sessions")).toArray().size();
        recordInsightSource(QStringLiteral("sessions"), QStringLiteral("/api/telemetry/sessions?limit=20"), response,
                            QStringLiteral("%1 sessions").arg(count), count == 0);
    });
    client_->get(QStringLiteral("/api/telemetry/events?limit=100"), [this](const ApiResponse &response) {
        if (!response.ok) {
            recordInsightSource(QStringLiteral("sessions"), QStringLiteral("/api/telemetry/events?limit=100"), response, {});
            return;
        }
        const QJsonObject object = response.json.object();
        if (sessionSwimLanes_)
            sessionSwimLanes_->setEvents(object);
        const int count = object.value(QStringLiteral("events")).toArray().size();
        recordInsightSource(QStringLiteral("sessions"), QStringLiteral("/api/telemetry/events?limit=100"), response,
                            QStringLiteral("%1 events").arg(count), count == 0);
    });
}

void MemoryWindow::loadDaydreamSignals()
{
    if (!client_ || !daydreamSignalMap_) return;
    client_->get(QStringLiteral("/api/daydream/signals?limit=50"), [this](const ApiResponse &response) {
        if (!response.ok) {
            recordInsightSource(QStringLiteral("daydream"), QStringLiteral("/api/daydream/signals?limit=50"), response, {});
            return;
        }
        const QJsonObject object = response.json.object();
        if (daydreamSignalMap_)
            daydreamSignalMap_->setData(object);
        QJsonArray signalItems = object.value(QStringLiteral("items")).toArray();
        if (signalItems.isEmpty())
            signalItems = object.value(QStringLiteral("signals")).toArray();
        const int count = signalItems.size();
        recordInsightSource(QStringLiteral("daydream"), QStringLiteral("/api/daydream/signals?limit=50"), response,
                            QStringLiteral("%1 signals").arg(count), count == 0);
    });
    client_->get(QStringLiteral("/api/daydream/summary?limit=24"), [this](const ApiResponse &response) {
        if (!response.ok) {
            recordInsightSource(QStringLiteral("daydream"), QStringLiteral("/api/daydream/summary?limit=24"), response, {});
            recordInsightSource(QStringLiteral("consolidation"), QStringLiteral("/api/daydream/summary?limit=24"), response, {});
            return;
        }
        const QJsonObject object = response.json.object();
        if (daydreamSignalMap_)
            daydreamSignalMap_->setSummary(object);
        if (consolidationRiver_)
            consolidationRiver_->setDaydreamSummary(object);
        const QJsonValue recentSignals = object.value(QStringLiteral("recent_signals"));
        const int signalCount = recentSignals.isArray() ? recentSignals.toArray().size() : recentSignals.toInt();
        const QJsonValue recentReflections = object.value(QStringLiteral("recent_reflections"));
        const int reflectionCount = recentReflections.isArray() ? recentReflections.toArray().size() : recentReflections.toInt();
        recordInsightSource(QStringLiteral("daydream"), QStringLiteral("/api/daydream/summary?limit=24"), response,
                            QStringLiteral("%1 summary signals").arg(signalCount), signalCount == 0);
        recordInsightSource(QStringLiteral("consolidation"), QStringLiteral("/api/daydream/summary?limit=24"), response,
                            QStringLiteral("%1 recent reflections").arg(reflectionCount), reflectionCount == 0);
    });
}

void MemoryWindow::loadSystemHealth()
{
    if (!client_ || !systemHealth_) return;
    client_->get(QStringLiteral("/api/monitor/health"), [this](const ApiResponse &response) {
        if (!response.ok) {
            recordInsightSource(QStringLiteral("health"), QStringLiteral("/api/monitor/health"), response, {});
            return;
        }
        const QJsonObject object = response.json.object();
        if (systemHealth_)
            systemHealth_->setHealth(object);
        const int checks = object.value(QStringLiteral("checks")).isArray()
            ? object.value(QStringLiteral("checks")).toArray().size()
            : object.value(QStringLiteral("checks")).toObject().size();
        recordInsightSource(QStringLiteral("health"), QStringLiteral("/api/monitor/health"), response,
                            QStringLiteral("%1 health checks, overall %2").arg(checks).arg(object.value(QStringLiteral("overall")).toString(QStringLiteral("unknown"))),
                            checks == 0);
    });
    client_->get(QStringLiteral("/api/monitor/runtime"), [this](const ApiResponse &response) {
        if (!response.ok) {
            recordInsightSource(QStringLiteral("health"), QStringLiteral("/api/monitor/runtime"), response, {});
            return;
        }
        const QJsonObject object = response.json.object();
        if (systemHealth_)
            systemHealth_->setRuntimeStatus(object);
        const QString readiness = object.value(QStringLiteral("readiness")).toObject().value(QStringLiteral("state")).toString(QStringLiteral("unknown"));
        recordInsightSource(QStringLiteral("health"), QStringLiteral("/api/monitor/runtime"), response,
                            QStringLiteral("runtime %1").arg(readiness), object.isEmpty());
    });
}
