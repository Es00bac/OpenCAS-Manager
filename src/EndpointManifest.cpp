#include "EndpointManifest.h"

namespace {

EndpointSpec endpoint(const QString &id,
                      const QString &title,
                      const QString &path,
                      int pollSeconds = 0,
                      bool primary = false,
                      const QString &method = QStringLiteral("GET"),
                      const QString &description = QString())
{
    return EndpointSpec{id, title, method, path, pollSeconds, primary, description};
}

SuiteAppSpec app(const QString &id,
                 const QString &title,
                 const QString &group,
                 const QString &summary,
                 const QSize &size,
                 QVector<EndpointSpec> endpoints,
                 bool chatWindow = false,
                 bool endpointExplorer = false)
{
    return SuiteAppSpec{id, title, group, summary, size, endpoints, chatWindow, endpointExplorer};
}

} // namespace

const QVector<SuiteAppSpec> &suiteManifest()
{
    static const QVector<SuiteAppSpec> manifest = {
        app(QStringLiteral("chat"),
            QStringLiteral("Chat"),
            QStringLiteral("Agent"),
            QStringLiteral("Native session chat, history, context, upload and voice status surface."),
            QSize(940, 660),
            {
                endpoint(QStringLiteral("sessions"), QStringLiteral("Sessions"), QStringLiteral("/api/chat/sessions"), 30, true),
                endpoint(QStringLiteral("create-session"), QStringLiteral("Create Session"), QStringLiteral("/api/chat/sessions"), 0, false, QStringLiteral("POST")),
                endpoint(QStringLiteral("send"), QStringLiteral("Send Message"), QStringLiteral("/api/chat/send"), 0, true, QStringLiteral("POST")),
                endpoint(QStringLiteral("inflight"), QStringLiteral("In-Flight Turn"), QStringLiteral("/api/chat/inflight"), 15),
                endpoint(QStringLiteral("context-summary"), QStringLiteral("Context Summary"), QStringLiteral("/api/chat/context-summary"), 0),
                endpoint(QStringLiteral("voice-status"), QStringLiteral("Voice Status"), QStringLiteral("/api/chat/voice/status"), 30),
                endpoint(QStringLiteral("upload"), QStringLiteral("Upload"), QStringLiteral("/api/chat/upload"), 0, false, QStringLiteral("POST")),
            },
            true),
        app(QStringLiteral("overview"),
            QStringLiteral("Overview"),
            QStringLiteral("Control Plane"),
            QStringLiteral("Operational summary matching the dashboard landing page."),
            QSize(900, 620),
            {
                endpoint(QStringLiteral("memory-stats"), QStringLiteral("Memory Stats"), QStringLiteral("/api/memory/stats"), 45, true),
                endpoint(QStringLiteral("baa"), QStringLiteral("BAA Queue"), QStringLiteral("/api/monitor/baa"), 45, true),
                endpoint(QStringLiteral("embeddings"), QStringLiteral("Embeddings"), QStringLiteral("/api/monitor/embeddings"), 60, true),
                endpoint(QStringLiteral("health"), QStringLiteral("Health"), QStringLiteral("/api/monitor/health"), 30, true),
                endpoint(QStringLiteral("runtime"), QStringLiteral("Runtime"), QStringLiteral("/api/monitor/runtime"), 45, true),
                endpoint(QStringLiteral("meaningful-loop"), QStringLiteral("Meaningful Loop"), QStringLiteral("/api/monitor/meaningful-loop"), 60),
                endpoint(QStringLiteral("affective-active"), QStringLiteral("Affective Active"), QStringLiteral("/api/monitor/affective-examinations?limit=6&decay_state=active"), 30),
                endpoint(QStringLiteral("shadow"), QStringLiteral("Shadow Registry"), QStringLiteral("/api/monitor/shadow-registry"), 30),
                endpoint(QStringLiteral("qualification"), QStringLiteral("Qualification"), QStringLiteral("/api/operations/qualification"), 60),
                endpoint(QStringLiteral("executive-assistant"), QStringLiteral("Executive Assistant System Data"), QStringLiteral("/api/monitor/executive-assistant"), 60),
            }),
        app(QStringLiteral("health"),
            QStringLiteral("Health"),
            QStringLiteral("Control Plane"),
            QStringLiteral("Readiness checks, warnings, failures, and recent health history."),
            QSize(820, 540),
            {
                endpoint(QStringLiteral("current"), QStringLiteral("Current Health"), QStringLiteral("/api/monitor/health"), 30, true),
                endpoint(QStringLiteral("history"), QStringLiteral("Health History"), QStringLiteral("/api/monitor/health/history?limit=20"), 60),
            }),
        app(QStringLiteral("operations"),
            QStringLiteral("Operations"),
            QStringLiteral("Work"),
            QStringLiteral("Hardening, work items, tasks, receipts, costs, sessions, commitments and plans."),
            QSize(1040, 700),
            {
                endpoint(QStringLiteral("hardening"), QStringLiteral("Hardening"), QStringLiteral("/api/operations/hardening"), 30, true),
                endpoint(QStringLiteral("memory-value"), QStringLiteral("Memory Value"), QStringLiteral("/api/operations/memory-value"), 60),
                endpoint(QStringLiteral("approval-audit"), QStringLiteral("Approval Audit"), QStringLiteral("/api/operations/approval-audit?limit=12"), 45),
                endpoint(QStringLiteral("costs"), QStringLiteral("Costs"), QStringLiteral("/api/operations/costs?window_days=7&bucket_hours=6"), 60),
                endpoint(QStringLiteral("sessions"), QStringLiteral("Operator Sessions"), QStringLiteral("/api/operations/sessions"), 45),
                endpoint(QStringLiteral("receipts"), QStringLiteral("Receipts"), QStringLiteral("/api/operations/receipts?limit=20"), 30),
                endpoint(QStringLiteral("work"), QStringLiteral("Work"), QStringLiteral("/api/operations/work?limit=20"), 45, true),
                endpoint(QStringLiteral("tasks"), QStringLiteral("Tasks"), QStringLiteral("/api/operations/tasks?limit=20"), 45, true),
                endpoint(QStringLiteral("commitments"), QStringLiteral("Commitments"), QStringLiteral("/api/operations/commitments?status=active&limit=20"), 30),
                endpoint(QStringLiteral("plans"), QStringLiteral("Plans"), QStringLiteral("/api/operations/plans?limit=20"), 30),
                endpoint(QStringLiteral("qualification"), QStringLiteral("Qualification"), QStringLiteral("/api/operations/qualification"), 60),
                endpoint(QStringLiteral("validation-runs"), QStringLiteral("Validation Runs"), QStringLiteral("/api/operations/validation-runs?limit=10"), 60),
            }),
        app(QStringLiteral("schedule"),
            QStringLiteral("Schedule"),
            QStringLiteral("Agency"),
            QStringLiteral("Calendar, agenda, reminders, intentional returns, and recent runs."),
            QSize(960, 620),
            {
                endpoint(QStringLiteral("agenda"), QStringLiteral("Agenda"), QStringLiteral("/api/schedule/agenda?horizon_hours=24&upcoming_limit=8&recent_limit=8"), 45, true),
                endpoint(QStringLiteral("items"), QStringLiteral("Items"), QStringLiteral("/api/schedule/items"), 45, true),
                endpoint(QStringLiteral("calendar"), QStringLiteral("Calendar"), QStringLiteral("/api/schedule/calendar"), 60),
                endpoint(QStringLiteral("runs"), QStringLiteral("Runs"), QStringLiteral("/api/schedule/runs?limit=30"), 30),
                endpoint(QStringLiteral("create"), QStringLiteral("Create Item"), QStringLiteral("/api/schedule/items"), 0, false, QStringLiteral("POST")),
            }),
        app(QStringLiteral("usage"),
            QStringLiteral("Usage"),
            QStringLiteral("Control Plane"),
            QStringLiteral("Model calls, token use, cost windows, and recent usage records."),
            QSize(920, 620),
            {
                endpoint(QStringLiteral("overview"), QStringLiteral("Usage Overview"), QStringLiteral("/api/usage/overview?window_days=7&bucket_hours=6&recent_limit=25"), 60, true),
                endpoint(QStringLiteral("costs"), QStringLiteral("Operation Costs"), QStringLiteral("/api/operations/costs?window_days=7&bucket_hours=6"), 60),
            }),
        app(QStringLiteral("daydream"),
            QStringLiteral("Daydream"),
            QStringLiteral("Inner Life"),
            QStringLiteral("Daydream summary, reflections, conflicts, and promoted sparks."),
            QSize(940, 620),
            {
                endpoint(QStringLiteral("summary"), QStringLiteral("Summary"), QStringLiteral("/api/daydream/summary?days=14"), 45, true),
                endpoint(QStringLiteral("reflections"), QStringLiteral("Reflections"), QStringLiteral("/api/daydream/reflections?limit=30"), 45),
                endpoint(QStringLiteral("conflicts"), QStringLiteral("Conflicts"), QStringLiteral("/api/daydream/conflicts?limit=30"), 45),
                endpoint(QStringLiteral("promotions"), QStringLiteral("Promotions"), QStringLiteral("/api/daydream/promotions?limit=24"), 45),
                endpoint(QStringLiteral("proposals"), QStringLiteral("Reflective Proposals"), QStringLiteral("/api/daydream/proposals?limit=24"), 45),
            }),
        app(QStringLiteral("memory"),
            QStringLiteral("Memory"),
            QStringLiteral("Inner Life"),
            QStringLiteral("Stats, search, episodes, landscape projection, and retrieval inspection."),
            QSize(1040, 700),
            {
                endpoint(QStringLiteral("stats"), QStringLiteral("Stats"), QStringLiteral("/api/memory/stats"), 60, true),
                endpoint(QStringLiteral("episodes"), QStringLiteral("Episodes"), QStringLiteral("/api/memory/episodes?limit=25"), 60),
                endpoint(QStringLiteral("search"), QStringLiteral("Search"), QStringLiteral("/api/memory/search?q=&limit=10"), 0),
                endpoint(QStringLiteral("activity"), QStringLiteral("Live Activity"), QStringLiteral("/api/memory/activity?window_seconds=180&limit=80"), 3, true),
                endpoint(QStringLiteral("cognitive-flow"), QStringLiteral("Cognitive Flow"), QStringLiteral("/api/memory/cognitive-flow?window_seconds=300&limit=220"), 3, true),
                endpoint(QStringLiteral("projection"), QStringLiteral("Embedding Projection"), QStringLiteral("/api/memory/embedding-projection?limit=150"), 120),
                endpoint(QStringLiteral("landscape"), QStringLiteral("Landscape"), QStringLiteral("/api/memory/landscape?limit=150&include_context_proposals=true"), 120),
                endpoint(QStringLiteral("retrieval-inspect"), QStringLiteral("Retrieval Inspect"), QStringLiteral("/api/memory/retrieval-inspect?query=&limit=10"), 0),
            }),
        app(QStringLiteral("identity"),
            QStringLiteral("Identity"),
            QStringLiteral("Inner Life"),
            QStringLiteral("Self, user model, continuity, musubi, somatic state, and theory of mind."),
            QSize(900, 620),
            {
                endpoint(QStringLiteral("self"), QStringLiteral("Self"), QStringLiteral("/api/identity/self"), 60, true),
                endpoint(QStringLiteral("user"), QStringLiteral("User"), QStringLiteral("/api/identity/user"), 60),
                endpoint(QStringLiteral("continuity"), QStringLiteral("Continuity"), QStringLiteral("/api/identity/continuity"), 30, true),
                endpoint(QStringLiteral("musubi"), QStringLiteral("Musubi"), QStringLiteral("/api/identity/musubi"), 30, true),
                endpoint(QStringLiteral("somatic"), QStringLiteral("Somatic"), QStringLiteral("/api/identity/somatic"), 20, true),
                endpoint(QStringLiteral("tom"), QStringLiteral("Theory of Mind"), QStringLiteral("/api/identity/tom"), 60),
            }),
        app(QStringLiteral("expression"),
            QStringLiteral("Expression"),
            QStringLiteral("Inner Life"),
            QStringLiteral("Live somatic expression applet with Bulma-style animated face mapping."),
            QSize(720, 520),
            {
                endpoint(QStringLiteral("somatic"), QStringLiteral("Somatic Expression"), QStringLiteral("/api/identity/somatic"), 15, true),
            }),
        app(QStringLiteral("executive"),
            QStringLiteral("Executive"),
            QStringLiteral("Agency"),
            QStringLiteral("Executive snapshot, active commitments, and plans."),
            QSize(900, 620),
            {
                endpoint(QStringLiteral("snapshot"), QStringLiteral("Snapshot"), QStringLiteral("/api/executive/snapshot"), 30, true),
                endpoint(QStringLiteral("commitments"), QStringLiteral("Commitments"), QStringLiteral("/api/executive/commitments"), 30),
                endpoint(QStringLiteral("plans"), QStringLiteral("Plans"), QStringLiteral("/api/executive/plans"), 30),
            }),
        app(QStringLiteral("cognition-audit"),
            QStringLiteral("Cognition Audit"),
            QStringLiteral("Control Plane"),
            QStringLiteral("Executive-assistant loop closure, proactive channel audit, proof spine, and continuity gap data."),
            QSize(980, 660),
            {
                endpoint(QStringLiteral("executive-assistant"), QStringLiteral("Executive Assistant System Data"), QStringLiteral("/api/monitor/executive-assistant"), 60, true),
                endpoint(QStringLiteral("promise-proof"), QStringLiteral("Promise Proof Lookup"), QStringLiteral("/api/proof-chain/promise-lookup?limit=20"), 60),
                endpoint(QStringLiteral("proof-summary"), QStringLiteral("Proof Summary"), QStringLiteral("/api/proof/summary"), 60),
                endpoint(QStringLiteral("qualification"), QStringLiteral("Qualification"), QStringLiteral("/api/operations/qualification"), 60),
            }),
        app(QStringLiteral("platform"),
            QStringLiteral("Platform"),
            QStringLiteral("Tools"),
            QStringLiteral("Capabilities, plugins, trust policy, and install/update policy."),
            QSize(1040, 700),
            {
                endpoint(QStringLiteral("install-policy"), QStringLiteral("Install Policy"), QStringLiteral("/api/platform/policies/install-update"), 60),
                endpoint(QStringLiteral("plugin-trust"), QStringLiteral("Plugin Trust"), QStringLiteral("/api/config/plugin-trust"), 60),
                endpoint(QStringLiteral("capabilities"), QStringLiteral("Capabilities"), QStringLiteral("/api/platform/capabilities"), 30, true),
                endpoint(QStringLiteral("extensions"), QStringLiteral("Extensions"), QStringLiteral("/api/platform/extensions"), 30, true),
                endpoint(QStringLiteral("inspect-bundle"), QStringLiteral("Inspect Bundle"), QStringLiteral("/api/platform/extensions/inspect-bundle"), 0, false, QStringLiteral("POST")),
            }),
        app(QStringLiteral("system"),
            QStringLiteral("System"),
            QStringLiteral("Control Plane"),
            QStringLiteral("Telegram, phone, runtime, config, and recent system events."),
            QSize(980, 660),
            {
                endpoint(QStringLiteral("telegram"), QStringLiteral("Telegram Status"), QStringLiteral("/api/telegram/status"), 45, true),
                endpoint(QStringLiteral("phone"), QStringLiteral("Phone Status"), QStringLiteral("/api/phone/status"), 45, true),
                endpoint(QStringLiteral("runtime"), QStringLiteral("Runtime"), QStringLiteral("/api/monitor/runtime"), 45, true),
                endpoint(QStringLiteral("loop"), QStringLiteral("Meaningful Loop"), QStringLiteral("/api/monitor/meaningful-loop"), 60),
                endpoint(QStringLiteral("affective"), QStringLiteral("Affective Examinations"), QStringLiteral("/api/monitor/affective-examinations?limit=20"), 30),
                endpoint(QStringLiteral("shadow"), QStringLiteral("Shadow Registry"), QStringLiteral("/api/monitor/shadow-registry"), 30),
                endpoint(QStringLiteral("config-overview"), QStringLiteral("Config Overview"), QStringLiteral("/api/config/overview"), 60),
                endpoint(QStringLiteral("config"), QStringLiteral("Raw Config"), QStringLiteral("/api/config"), 60),
                endpoint(QStringLiteral("events"), QStringLiteral("Events"), QStringLiteral("/api/monitor/events?limit=50"), 30),
            }),
        app(QStringLiteral("shadow"),
            QStringLiteral("Shadow"),
            QStringLiteral("Agency"),
            QStringLiteral("Shadow registry, clusters, and triage surfaces."),
            QSize(900, 620),
            {
                endpoint(QStringLiteral("registry"), QStringLiteral("Registry"), QStringLiteral("/api/monitor/shadow-registry"), 30, true),
                endpoint(QStringLiteral("cluster-triage"), QStringLiteral("Cluster Triage"), QStringLiteral("/api/monitor/shadow-registry/cluster/triage"), 0, false, QStringLiteral("POST")),
            }),
        app(QStringLiteral("logs"),
            QStringLiteral("Logs"),
            QStringLiteral("Debugging"),
            QStringLiteral("Telemetry events, kinds, sessions, stats, and stream controls."),
            QSize(1040, 700),
            {
                endpoint(QStringLiteral("events"), QStringLiteral("Telemetry Events"), QStringLiteral("/api/telemetry/events"), 30, true),
                endpoint(QStringLiteral("kinds"), QStringLiteral("Kinds"), QStringLiteral("/api/telemetry/kinds"), 60),
                endpoint(QStringLiteral("sessions"), QStringLiteral("Sessions"), QStringLiteral("/api/telemetry/sessions?limit=30"), 60),
                endpoint(QStringLiteral("stats"), QStringLiteral("Stats"), QStringLiteral("/api/telemetry/stats"), 30),
                endpoint(QStringLiteral("monitor-events"), QStringLiteral("Monitor Events"), QStringLiteral("/api/monitor/events?limit=50"), 30),
            }),
        app(QStringLiteral("phone"),
            QStringLiteral("Phone"),
            QStringLiteral("Comms"),
            QStringLiteral("Phone bridge status, config, menus, sessions, autoconfig, and owner call controls."),
            QSize(940, 620),
            {
                endpoint(QStringLiteral("status"), QStringLiteral("Status"), QStringLiteral("/api/phone/status"), 20, true),
                endpoint(QStringLiteral("config"), QStringLiteral("Config"), QStringLiteral("/api/phone/config"), 60),
                endpoint(QStringLiteral("menu-config"), QStringLiteral("Menu Config"), QStringLiteral("/api/phone/menu-config"), 60),
                endpoint(QStringLiteral("profiles"), QStringLiteral("Session Profiles"), QStringLiteral("/api/phone/session-profiles"), 60),
                endpoint(QStringLiteral("autoconfigure"), QStringLiteral("Autoconfigure"), QStringLiteral("/api/phone/autoconfigure"), 0, false, QStringLiteral("POST")),
                endpoint(QStringLiteral("call-owner"), QStringLiteral("Call Owner"), QStringLiteral("/api/phone/call-owner"), 0, false, QStringLiteral("POST")),
            }),
        app(QStringLiteral("telegram"),
            QStringLiteral("Telegram"),
            QStringLiteral("Comms"),
            QStringLiteral("Telegram status, config, pairings, and message bridge readiness."),
            QSize(880, 560),
            {
                endpoint(QStringLiteral("status"), QStringLiteral("Status"), QStringLiteral("/api/telegram/status"), 20, true),
                endpoint(QStringLiteral("config"), QStringLiteral("Config"), QStringLiteral("/api/telegram/config"), 60),
            }),
        app(QStringLiteral("body-double"),
            QStringLiteral("Body Double"),
            QStringLiteral("Comms"),
            QStringLiteral("Desktop-context live status, latest screenshot, capture schedule, and media observation controls."),
            QSize(900, 620),
            {
                endpoint(QStringLiteral("desktop-context-status"), QStringLiteral("Body Double Runtime Status"), QStringLiteral("/api/desktop-context/status"), 5, true),
                endpoint(QStringLiteral("extension"), QStringLiteral("Desktop Context Extension"), QStringLiteral("/api/platform/extensions/desktop_context"), 30, true),
                endpoint(QStringLiteral("capability"), QStringLiteral("Body Double Capability"), QStringLiteral("/api/platform/capabilities/plugin:desktop_context.observe"), 30, true),
                endpoint(QStringLiteral("runtime-tools"), QStringLiteral("Runtime Tool Inventory"), QStringLiteral("/api/inner-life/runtime-truth?include_all=true"), 60),
            }),
        app(QStringLiteral("tui-playwright"),
            QStringLiteral("TUI Playwright"),
            QStringLiteral("Tools"),
            QStringLiteral("Configure and view PTY-backed terminal apps exposed through browser-stable Playwright selectors."),
            QSize(980, 700),
            {
                endpoint(QStringLiteral("sessions"), QStringLiteral("TUI Sessions"), QStringLiteral("/api/tui-playwright/sessions"), 5, true),
            }),
        app(QStringLiteral("program-template"),
            QStringLiteral("Program Template"),
            QStringLiteral("Agent Programs"),
            QStringLiteral("Documented example surface for future OpenCAS Manager programs created by agents."),
            QSize(820, 580),
            {
                endpoint(QStringLiteral("health"), QStringLiteral("Example Health Endpoint"), QStringLiteral("/api/monitor/health"), 30, true),
                endpoint(QStringLiteral("capabilities"), QStringLiteral("Example Capability Inventory"), QStringLiteral("/api/platform/capabilities"), 60),
            }),
        app(QStringLiteral("config"),
            QStringLiteral("Config"),
            QStringLiteral("Control Plane"),
            QStringLiteral("Redacted configuration, provider routing, provider setup, and plugin trust."),
            QSize(980, 660),
            {
                endpoint(QStringLiteral("overview"), QStringLiteral("Overview"), QStringLiteral("/api/config/overview"), 60, true),
                endpoint(QStringLiteral("raw"), QStringLiteral("Raw Config"), QStringLiteral("/api/config"), 60),
                endpoint(QStringLiteral("model-routing"), QStringLiteral("Model Routing"), QStringLiteral("/api/config/model-routing"), 0, false, QStringLiteral("POST")),
                endpoint(QStringLiteral("provider-setups"), QStringLiteral("Provider Setups"), QStringLiteral("/api/config/provider-setups"), 0, false, QStringLiteral("POST")),
                endpoint(QStringLiteral("provider-test"), QStringLiteral("Provider Test"), QStringLiteral("/api/config/provider-test"), 0, false, QStringLiteral("POST")),
                endpoint(QStringLiteral("plugin-trust"), QStringLiteral("Plugin Trust"), QStringLiteral("/api/config/plugin-trust"), 60),
            }),
        app(QStringLiteral("endpoint-explorer"),
            QStringLiteral("Endpoint Explorer"),
            QStringLiteral("Debugging"),
            QStringLiteral("Native API workbench for dashboard parity checks and missing workflow diagnostics."),
            QSize(980, 660),
            {
                endpoint(QStringLiteral("health"), QStringLiteral("Health Probe"), QStringLiteral("/api/monitor/health"), 0, true),
            },
            false,
            true),
    };
    return manifest;
}

QStringList manifestIds()
{
    QStringList ids;
    ids.reserve(suiteManifest().size());
    for (const SuiteAppSpec &spec : suiteManifest())
        ids << spec.id;
    return ids;
}

const SuiteAppSpec *findSuiteApp(const QString &id)
{
    for (const SuiteAppSpec &spec : suiteManifest()) {
        if (spec.id == id)
            return &spec;
    }
    return nullptr;
}

QVector<EndpointSpec> allManifestEndpoints()
{
    QVector<EndpointSpec> endpoints;
    for (const SuiteAppSpec &spec : suiteManifest())
        endpoints += spec.endpoints;
    return endpoints;
}
