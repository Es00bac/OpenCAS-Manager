#include "ApiClient.h"
#include "widgets/MemoryAtlasView.h"
#include "widgets/MemoryWindow.h"
#include "widgets/AffectiveHeatmapWidget.h"
#include "widgets/CreativeLadderWidget.h"
#include "widgets/DaydreamSignalMapWidget.h"
#include "widgets/MusubiRadarWidget.h"
#include "widgets/SessionSwimLanesWidget.h"
#include "widgets/SomaticGaugeWidget.h"
#include "widgets/SystemHealthWidget.h"
#include "widgets/TomBeliefGraphWidget.h"

#include <QApplication>
#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <cmath>

namespace {

bool require(bool condition, int code)
{
    return condition ? true : (exit(code), false);
}

QJsonDocument sampleLandscape()
{
    QJsonArray nodes;
    nodes.append(QJsonObject{
        {QStringLiteral("node_id"), QStringLiteral("episode:one")},
        {QStringLiteral("node_type"), QStringLiteral("episode")},
        {QStringLiteral("label"), QStringLiteral("first memory")},
        {QStringLiteral("kind"), QStringLiteral("turn")},
        {QStringLiteral("salience"), 1.0},
        {QStringLiteral("connection_count"), 1},
        {QStringLiteral("x"), -0.5},
        {QStringLiteral("y"), 0.25},
    });
    nodes.append(QJsonObject{
        {QStringLiteral("node_id"), QStringLiteral("episode:two")},
        {QStringLiteral("node_type"), QStringLiteral("episode")},
        {QStringLiteral("label"), QStringLiteral("second memory")},
        {QStringLiteral("kind"), QStringLiteral("observation")},
        {QStringLiteral("salience"), 2.0},
        {QStringLiteral("connection_count"), 2},
        {QStringLiteral("x"), 0.4},
        {QStringLiteral("y"), -0.2},
    });
    nodes.append(QJsonObject{
        {QStringLiteral("node_id"), QStringLiteral("memory:summary")},
        {QStringLiteral("node_type"), QStringLiteral("memory")},
        {QStringLiteral("label"), QStringLiteral("distilled summary")},
        {QStringLiteral("kind"), QStringLiteral("memory")},
        {QStringLiteral("salience"), 4.0},
        {QStringLiteral("connection_count"), 1},
        {QStringLiteral("x"), 0.1},
        {QStringLiteral("y"), 0.85},
    });
    nodes.append(QJsonObject{
        {QStringLiteral("node_id"), QStringLiteral("context_proposal:proposal:test")},
        {QStringLiteral("node_type"), QStringLiteral("context_proposal")},
        {QStringLiteral("label"), QStringLiteral("reflective proposal")},
        {QStringLiteral("kind"), QStringLiteral("context_proposal")},
        {QStringLiteral("proposal_kind"), QStringLiteral("memory_association")},
        {QStringLiteral("proposal_status"), QStringLiteral("pending")},
        {QStringLiteral("source_lane"), QStringLiteral("reflective")},
        {QStringLiteral("confidence_score"), 0.72},
        {QStringLiteral("connection_count"), 1},
        {QStringLiteral("x"), 1.1},
        {QStringLiteral("y"), 0.45},
    });
    nodes.append(QJsonObject{
        {QStringLiteral("node_id"), QStringLiteral("episode:missing-embedding")},
        {QStringLiteral("node_type"), QStringLiteral("episode")},
        {QStringLiteral("label"), QStringLiteral("unembedded observation")},
        {QStringLiteral("kind"), QStringLiteral("observation")},
        {QStringLiteral("source_lane"), QStringLiteral("executive")},
        {QStringLiteral("projection_group"), QStringLiteral("no-embedding")},
        {QStringLiteral("projection_method"), QStringLiteral("none")},
        {QStringLiteral("salience"), 7.0},
        {QStringLiteral("connection_count"), 0},
        {QStringLiteral("x"), 3.0},
        {QStringLiteral("y"), -1.25},
    });

    QJsonArray edges;
    edges.append(QJsonObject{
        {QStringLiteral("source_node_id"), QStringLiteral("episode:one")},
        {QStringLiteral("target_node_id"), QStringLiteral("episode:two")},
        {QStringLiteral("kind"), QStringLiteral("semantic")},
        {QStringLiteral("strength"), 0.8},
    });
    edges.append(QJsonObject{
        {QStringLiteral("source_node_id"), QStringLiteral("episode:two")},
        {QStringLiteral("target_node_id"), QStringLiteral("memory:summary")},
        {QStringLiteral("kind"), QStringLiteral("distilled_from")},
        {QStringLiteral("strength"), 0.6},
    });
    edges.append(QJsonObject{
        {QStringLiteral("source_node_id"), QStringLiteral("context_proposal:proposal:test")},
        {QStringLiteral("target_node_id"), QStringLiteral("episode:one")},
        {QStringLiteral("kind"), QStringLiteral("proposal_evidence")},
        {QStringLiteral("strength"), 0.72},
    });

    return QJsonDocument(QJsonObject{
        {QStringLiteral("stats"), QJsonObject{{QStringLiteral("visible_episode_count"), 2}, {QStringLiteral("visible_memory_count"), 1}}},
        {QStringLiteral("nodes"), nodes},
        {QStringLiteral("edges"), edges},
        {QStringLiteral("projection"), QJsonObject{{QStringLiteral("method"), QStringLiteral("pca")}}},
    });
}

} // namespace

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);

    MemoryAtlasView atlas;
    atlas.resize(720, 420);
    atlas.setLandscape(sampleLandscape().object());
    atlas.setActivity(QJsonObject{
        {QStringLiteral("active_nodes"), QJsonArray{
            QJsonObject{
                {QStringLiteral("node_id"), QStringLiteral("context_proposal:proposal:test")},
                {QStringLiteral("intensity"), 0.95},
                {QStringLiteral("event_count"), 2},
                {QStringLiteral("activation_source"), QStringLiteral("retriever")},
            }
        }}
    });

    require(atlas.nodeCount() == 5, 2);
    require(atlas.edgeCount() == 3, 3);
    require(atlas.activityNodeCountForTest() == 1, 9);
    require(atlas.nodePositionForTest(QStringLiteral("episode:one")) == QPointF(-0.5, 0.25), 10);
    require(atlas.nodePositionForTest(QStringLiteral("episode:missing-embedding")).x() < 1.0, 15);
    require(atlas.selectNodeForTest(QStringLiteral("episode:two")), 4);
    require(atlas.selectedNodeId() == QStringLiteral("episode:two"), 5);

    atlas.setActivity(QJsonObject{
        {QStringLiteral("active_nodes"), QJsonArray{
            QJsonObject{
                {QStringLiteral("node_id"), QStringLiteral("episode:one")},
                {QStringLiteral("intensity"), 1.0},
                {QStringLiteral("event_count"), 4},
                {QStringLiteral("source_lane"), QStringLiteral("reflective")},
            }
        }}
    });
    atlas.advancePhysicsForTest(8);
    const QPointF liveFlowBeforeRefresh = atlas.nodePositionForTest(QStringLiteral("episode:one"));

    QJsonDocument changedProjection = sampleLandscape();
    QJsonObject changedRoot = changedProjection.object();
    QJsonArray changedNodes = changedRoot.value(QStringLiteral("nodes")).toArray();
    QJsonObject firstNode = changedNodes.at(0).toObject();
    firstNode.insert(QStringLiteral("x"), 0.85);
    firstNode.insert(QStringLiteral("y"), -0.65);
    changedNodes.replace(0, firstNode);
    changedRoot.insert(QStringLiteral("nodes"), changedNodes);
    atlas.setLandscape(changedRoot);
    require(atlas.nodePositionForTest(QStringLiteral("episode:one")) == liveFlowBeforeRefresh, 11);
    require(atlas.nodeProjectionForTest(QStringLiteral("episode:one")) == QPointF(-0.5, 0.25), 17);
    changedRoot.insert(QStringLiteral("projection"), QJsonObject{{QStringLiteral("method"), QStringLiteral("random")}});
    atlas.setLandscape(changedRoot);
    atlas.setLayoutMode(QStringLiteral("projection"));
    require(atlas.nodePositionForTest(QStringLiteral("episode:one")) == QPointF(0.85, -0.65), 16);
    atlas.setActivity(QJsonObject{
        {QStringLiteral("active_nodes"), QJsonArray{
            QJsonObject{
                {QStringLiteral("node_id"), QStringLiteral("episode:one")},
                {QStringLiteral("intensity"), 1.0},
                {QStringLiteral("event_count"), 4},
                {QStringLiteral("source_lane"), QStringLiteral("reflective")},
            }
        }}
    });
    atlas.advancePhysicsForTest(20);
    require(atlas.nodePositionForTest(QStringLiteral("episode:one")) == QPointF(0.85, -0.65), 12);
    atlas.setLayoutMode(QStringLiteral("live flow"));
    atlas.advancePhysicsForTest(20);
    const QPointF liveFlowPosition = atlas.nodePositionForTest(QStringLiteral("episode:one"));
    require(liveFlowPosition != QPointF(0.85, -0.65), 13);
    const double dx = liveFlowPosition.x() - 0.85;
    const double dy = liveFlowPosition.y() + 0.65;
    require(std::sqrt(dx * dx + dy * dy) <= 0.421, 14);
    atlas.setLayoutMode(QStringLiteral("radial flow"));
    atlas.advancePhysicsForTest(40);
    const QPointF radialFlowPosition = atlas.nodePositionForTest(QStringLiteral("episode:one"));
    require(radialFlowPosition != liveFlowPosition, 18);
    atlas.setLayoutMode(QStringLiteral("timeline flow"));
    atlas.advancePhysicsForTest(40);
    const QPointF timelineFlowPosition = atlas.nodePositionForTest(QStringLiteral("episode:one"));
    require(timelineFlowPosition != radialFlowPosition, 19);
    atlas.setLayoutMode(QStringLiteral("orbit flow"));
    atlas.advancePhysicsForTest(40);
    const QPointF orbitFlowPosition = atlas.nodePositionForTest(QStringLiteral("episode:one"));
    require(orbitFlowPosition != timelineFlowPosition, 20);

    atlas.setActivity(QJsonObject{
        {QStringLiteral("active_nodes"), QJsonArray{
            QJsonObject{
                {QStringLiteral("node_id"), QStringLiteral("activity:telemetry:tool_call")},
                {QStringLiteral("intensity"), 0.65},
                {QStringLiteral("event_count"), 1},
                {QStringLiteral("source_lane"), QStringLiteral("executive")},
                {QStringLiteral("event_kind"), QStringLiteral("tool_call")},
                {QStringLiteral("content_preview"), QStringLiteral("AgentScheduler: identity_persistence_heartbeat")},
            }
        }}
    });
    require(atlas.activityNodeCountForTest() == 1, 21);
    require(atlas.nodeCount() == 6, 22);
    require(atlas.selectNodeForTest(QStringLiteral("activity:telemetry:tool_call")), 23);
    require(atlas.selectedNodeId() == QStringLiteral("activity:telemetry:tool_call"), 24);

    atlas.setActivity(QJsonObject{
        {QStringLiteral("active_nodes"), QJsonArray{}},
        {QStringLiteral("events"), QJsonArray{
            QJsonObject{
                {QStringLiteral("event_id"), QStringLiteral("evt-1")},
                {QStringLiteral("node_id"), QStringLiteral("activity:retrieval:memory")},
                {QStringLiteral("timestamp"), QStringLiteral("2026-05-12T12:00:00+00:00")},
                {QStringLiteral("intensity"), 0.70},
                {QStringLiteral("source_lane"), QStringLiteral("executive")},
                {QStringLiteral("event_kind"), QStringLiteral("memory_activated")},
                {QStringLiteral("content_preview"), QStringLiteral("retrieval selected context")},
            },
            QJsonObject{
                {QStringLiteral("event_id"), QStringLiteral("evt-2")},
                {QStringLiteral("node_id"), QStringLiteral("activity:tool:fs_read_file")},
                {QStringLiteral("last_activated_at"), QStringLiteral("2026-05-12T12:00:01+00:00")},
                {QStringLiteral("intensity"), 0.90},
                {QStringLiteral("source_lane"), QStringLiteral("executive")},
                {QStringLiteral("event_kind"), QStringLiteral("tool_call")},
                {QStringLiteral("content_preview"), QStringLiteral("tool read source evidence")},
            }
        }}
    });
    require(atlas.activityNodeCountForTest() == 2, 25);
    require(atlas.flowPulseCountForTest() == 1, 26);
    require(atlas.selectNodeForTest(QStringLiteral("activity:tool:fs_read_file")), 27);

    ApiClient client;
    MemoryWindow window(&client);
    require(window.hasAtlasViewForTest(), 6);
    require(window.defaultNodeLimitForTest() >= 100, 7);
    require(window.visualChartCountForTest() == 0, 8);
    require(window.distributionsAreSecondaryForTest(), 34);
    require(window.insightWidgetCountForTest() == 9, 35);
    require(window.insightPanelsExposeConnectionStateForTest(), 36);
    require(window.insightPanelsHavePurposeTextForTest(), 37);
    require(window.realtimeInsightRefreshPathsForTest().contains(QStringLiteral("/api/telemetry/events?limit=100")), 38);
    require(window.realtimeInsightRefreshPathsForTest().contains(QStringLiteral("/api/memory/episodes?limit=50")), 39);
    require(window.realtimeInsightRefreshPathsForTest().contains(QStringLiteral("/api/daydream/summary?limit=24")), 40);
    require(window.insightEndpointPathsForTest().contains(QStringLiteral("/api/identity/musubi")), 41);
    require(window.insightEndpointPathsForTest().contains(QStringLiteral("/api/monitor/health")), 42);

    MusubiRadarWidget musubi;
    musubi.setData(QJsonObject{
        {QStringLiteral("musubi"), 0.74},
        {QStringLiteral("dimensions"), QJsonObject{
            {QStringLiteral("trust"), 0.27},
            {QStringLiteral("resonance"), 0.85},
            {QStringLiteral("presence"), 1.0},
            {QStringLiteral("attunement"), 0.95},
        }},
    });
    require(std::abs(musubi.axisValueForTest(QStringLiteral("trust")) - 0.27) < 0.001, 43);
    require(std::abs(musubi.compositeScoreForTest() - 0.74) < 0.001, 44);

    TomBeliefGraphWidget tom;
    tom.setData(QJsonObject{
        {QStringLiteral("recent_beliefs"), QJsonArray{
            QJsonObject{
                {QStringLiteral("belief_id"), QStringLiteral("belief-1")},
                {QStringLiteral("subject"), QStringLiteral("user")},
                {QStringLiteral("predicate"), QStringLiteral("expects truthful dashboards")},
                {QStringLiteral("confidence"), 0.8},
                {QStringLiteral("contradicted_by"), QJsonArray{QStringLiteral("belief-2")}},
            },
            QJsonObject{
                {QStringLiteral("belief_id"), QStringLiteral("belief-2")},
                {QStringLiteral("subject"), QStringLiteral("system")},
                {QStringLiteral("predicate"), QStringLiteral("old widget contracts are enough")},
                {QStringLiteral("confidence"), 0.2},
            },
        }},
        {QStringLiteral("recent_intentions"), QJsonArray{
            QJsonObject{
                {QStringLiteral("intention_id"), QStringLiteral("intent-1")},
                {QStringLiteral("content"), QStringLiteral("repair dashboard integration")},
                {QStringLiteral("status"), QStringLiteral("active")},
            },
        }},
    });
    require(tom.beliefCountForTest() == 2, 45);
    require(tom.intentionCountForTest() == 1, 46);
    require(tom.contradictionCountForTest() == 1, 47);

    SomaticGaugeWidget somaticGauge;
    somaticGauge.setData(QJsonObject{
        {QStringLiteral("energy"), 0.93},
        {QStringLiteral("focus"), 0.56},
        {QStringLiteral("tension"), 0.12},
        {QStringLiteral("valence"), 0.41},
    });
    require(std::abs(somaticGauge.gaugeValueForTest(QStringLiteral("energy")) - 0.93) < 0.001, 60);
    require(std::abs(somaticGauge.gaugeValueForTest(QStringLiteral("focus")) - 0.56) < 0.001, 61);
    require(std::abs(somaticGauge.gaugeValueForTest(QStringLiteral("tension")) - 0.12) < 0.001, 62);

    CreativeLadderWidget ladder;
    ladder.setPromotions(QJsonObject{
        {QStringLiteral("work_items"), QJsonArray{
            QJsonObject{{QStringLiteral("work_id"), QStringLiteral("w1")}, {QStringLiteral("stage"), QStringLiteral("project")}, {QStringLiteral("title"), QStringLiteral("first")}},
            QJsonObject{{QStringLiteral("work_id"), QStringLiteral("w2")}, {QStringLiteral("stage"), QStringLiteral("micro_task")}, {QStringLiteral("title"), QStringLiteral("second")}},
        }},
        {QStringLiteral("context_proposals"), QJsonArray{
            QJsonObject{{QStringLiteral("proposal_id"), QStringLiteral("p1")}, {QStringLiteral("status"), QStringLiteral("pending")}},
        }},
    });
    ladder.setSparks(QJsonObject{{QStringLiteral("items"), QJsonArray{QJsonObject{{QStringLiteral("spark_id"), QStringLiteral("s1")}}}}});
    require(ladder.totalItemCountForTest() == 4, 48);
    require(ladder.stageCountForTest(QStringLiteral("Spark")) == 1, 49);
    require(ladder.stageCountForTest(QStringLiteral("Note")) == 1, 63);
    require(ladder.stageCountForTest(QStringLiteral("Micro-task")) == 1, 50);
    require(ladder.stageCountForTest(QStringLiteral("Project")) == 1, 51);

    AffectiveHeatmapWidget heatmap;
    heatmap.setData(QJsonObject{
        {QStringLiteral("series"), QJsonArray{
            QJsonObject{
                {QStringLiteral("timestamp"), QStringLiteral("2026-05-15T19:39:14+00:00")},
                {QStringLiteral("primary_emotion"), QStringLiteral("neutral")},
                {QStringLiteral("risk"), 0.12},
            },
        }},
    });
    require(heatmap.populatedCellCountForTest() == 1, 52);

    SessionSwimLanesWidget lanes;
    lanes.setSessions(QJsonObject{{QStringLiteral("sessions"), QJsonArray{QStringLiteral("default")}}});
    lanes.setEvents(QJsonObject{{QStringLiteral("events"), QJsonArray{QJsonObject{{QStringLiteral("session_id"), QStringLiteral("default")}, {QStringLiteral("timestamp"), QStringLiteral("2026-05-15T19:39:14+00:00")}, {QStringLiteral("event_kind"), QStringLiteral("tool_call")}}}}});
    require(lanes.laneCountForTest() == 1, 53);
    require(lanes.segmentCountForTest() == 1, 54);
    require(lanes.laneLabelForTest(0) == QStringLiteral("default"), 64);

    DaydreamSignalMapWidget signalMap;
    signalMap.setData(QJsonObject{{QStringLiteral("items"), QJsonArray{
        QJsonObject{
            {QStringLiteral("signal_id"), QStringLiteral("sig-1")},
            {QStringLiteral("source_mode"), QStringLiteral("waking_daydream")},
            {QStringLiteral("summary"), QStringLiteral("operator-facing progress after artifacts")},
            {QStringLiteral("usefulness"), 0.72},
        },
    }}});
    signalMap.setSummary(QJsonObject{{QStringLiteral("recent_signals"), QJsonArray{
        QJsonObject{{QStringLiteral("signal_id"), QStringLiteral("sig-2")}},
    }}});
    require(signalMap.signalCountForTest() == 1, 55);

    SystemHealthWidget health;
    health.setHealth(QJsonObject{
        {QStringLiteral("overall"), QStringLiteral("warn")},
        {QStringLiteral("checks"), QJsonArray{
            QJsonObject{{QStringLiteral("name"), QStringLiteral("memory_integrity")}, {QStringLiteral("status"), QStringLiteral("pass")}},
            QJsonObject{{QStringLiteral("name"), QStringLiteral("somatic_state")}, {QStringLiteral("status"), QStringLiteral("pass")}},
            QJsonObject{{QStringLiteral("name"), QStringLiteral("sandbox")}, {QStringLiteral("status"), QStringLiteral("warn")}},
        }},
    });
    health.setRuntimeStatus(QJsonObject{
        {QStringLiteral("readiness"), QJsonObject{{QStringLiteral("state"), QStringLiteral("ready")}}},
        {QStringLiteral("execution"), QJsonObject{{QStringLiteral("browser"), QJsonObject{{QStringLiteral("available"), true}}}}},
        {QStringLiteral("activity"), QJsonObject{{QStringLiteral("current"), QStringLiteral("compacting")}}},
    });
    require(health.subsystemStatusForTest(QStringLiteral("Memory")) == QStringLiteral("healthy"), 56);
    require(health.subsystemStatusForTest(QStringLiteral("Somatic")) == QStringLiteral("healthy"), 57);
    require(health.subsystemStatusForTest(QStringLiteral("Sandbox")) == QStringLiteral("degraded"), 58);
    require(health.subsystemStatusForTest(QStringLiteral("Runtime")) == QStringLiteral("healthy"), 59);

    const QString thoughtLine = window.thoughtLineForTest(QJsonObject{
        {QStringLiteral("event_id"), QStringLiteral("evt-rich")},
        {QStringLiteral("timestamp"), QStringLiteral("2026-05-12T12:00:02+00:00")},
        {QStringLiteral("node_id"), QStringLiteral("activity:executive:decision")},
        {QStringLiteral("event_kind"), QStringLiteral("self_approval")},
        {QStringLiteral("source_lane"), QStringLiteral("executive")},
        {QStringLiteral("flow_lane"), QStringLiteral("decision and approval")},
        {QStringLiteral("temporal_order_label"), QStringLiteral("12/80")},
        {QStringLiteral("temporal_source"), QStringLiteral("telemetry_event.timestamp")},
        {QStringLiteral("span_id"), QStringLiteral("span-decision")},
        {QStringLiteral("parent_span_id"), QStringLiteral("span-chat")},
        {QStringLiteral("pipeline_stage"), QStringLiteral("decision")},
        {QStringLiteral("subsystem"), QStringLiteral("self-approval")},
        {QStringLiteral("decision_signal"), true},
        {QStringLiteral("operation"), QStringLiteral("ordinary action route")},
        {QStringLiteral("reasoning"), QStringLiteral("ordinary_action_self_approved")},
        {QStringLiteral("context_material"), QStringLiteral("operator_context")},
        {QStringLiteral("score"), 0.44},
        {QStringLiteral("content_preview"), QStringLiteral("read-only repository inspection can proceed")},
    });
    require(thoughtLine.contains(QStringLiteral("reasoning evidence")), 28);
    require(thoughtLine.contains(QStringLiteral("ordinary_action_self_approved")), 29);
    require(thoughtLine.contains(QStringLiteral("decision")), 30);
    require(thoughtLine.contains(QStringLiteral("temporal order")), 31);
    require(thoughtLine.contains(QStringLiteral("12/80")), 32);
    require(thoughtLine.contains(QStringLiteral("span-decision")), 33);

    return 0;
}
