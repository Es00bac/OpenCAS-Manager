# OpenCAS Manager First-Principles Redesign

Date: 2026-05-15
Status: Proposed for implementation

## Problem

OpenCAS Manager currently exposes a broad set of OpenCAS endpoints, but several windows display data as if "available JSON" is enough reason to make a chart. The clearest failure is `VisualSuiteWindow`: it takes arbitrary scalar fields, array counts, and nested `summary` objects and automatically turns them into metric cards, a donut chart, and sometimes a radar chart. This produces ring charts and visual panels that look intentional but do not explain what the data is for.

The main window also does not yet fulfill the requested Windows 3.1 Program Manager feel. It is a modern grouped launcher with a URL toolbar, not a workspace where programs can be installed, arranged, launched, observed, and eventually created by OpenCAS agents.

The redesign should treat OpenCAS Manager as a local operating surface for OpenCAS:

- configure OpenCAS
- observe what OpenCAS is doing and why
- communicate with OpenCAS
- launch focused programs
- let trusted agents eventually create new manager programs

## First Principles

1. A visualization must answer a question.
   If the user cannot say what decision the chart helps with, it should be a table, list, log, checklist, text summary, or omitted.

2. Data shape does not determine UI shape by itself.
   A JSON object with numeric fields is not automatically a chart. A list is not automatically cards. A count is not automatically a KPI.

3. OpenCAS data should be shown according to operational meaning.
   Health checks are readiness and failure localization. Memory is recall, provenance, and activation. Daydreams are reflective candidates and routes. Schedule is time and obligation. Usage is cost and load. Chat is communication.

4. Raw JSON is a diagnostic fallback, not the primary interface.
   Endpoint Explorer should remain available, but ordinary programs should summarize and structure data for the job the program serves.

5. The manager is a program workspace, not a dashboard page.
   The main window should feel like a Windows 3.1 Program Manager: program groups, icon grids, simple status strip, floating child windows, tile/cascade, and a visible installed-program concept.

6. Agent-created programs need a trust boundary.
   Future OpenCAS-created programs should begin as declarative program manifests using approved presenter types and endpoint permissions. Native compiled widgets should remain human-reviewed code.

7. Live data should not create background pressure.
   Polling cadence must be explicit per program, coalesced through `ApiClient`, and paused when windows are hidden or closed.

## Approaches Considered

### Approach A: Restyle The Existing Windows

Keep the current manifest and generic visual window, but make it look more like Windows 3.1 and reduce the worst chart misuse.

Pros:
- fastest
- low code churn

Cons:
- leaves the root mistake in place
- future endpoints still become arbitrary charts
- does not support agent-created programs cleanly

### Approach B: Custom Widget For Every Existing Program

Replace all generic endpoint windows with hand-built Qt widgets.

Pros:
- best per-window fidelity
- easy to tune each surface for actual use

Cons:
- large upfront cost
- every new endpoint requires C++ work
- not compatible with agent-created programs unless a second system is added later

### Approach C: Program Registry Plus Semantic Presenters

Turn the manifest into a real program registry. Each program declares its purpose, endpoints, permissions, refresh policy, and presenter types. Built-in native widgets still exist for high-value surfaces like Chat, Memory, Health, Schedule, Usage, Config, and Expression. Generic display becomes a set of explicit semantic presenters, not automatic charts.

Pros:
- fixes the root display problem
- supports built-in and future agent-created programs through the same registry idea
- keeps implementation incremental
- preserves native windows where custom interaction matters

Cons:
- requires a small schema and presenter layer before the broad cleanup feels complete
- some existing generic windows must be redesigned in stages

Selected approach: Approach C.

## Data Display Grammar

### Status And Health

Use:
- checklist rows grouped by subsystem
- status badges
- failure and warning counts
- last updated time
- "what needs action" row at the top

Avoid:
- donut charts for pass/warn/fail
- decorative topology unless it exposes a real dependency relation

Rationale:
Health answers "Is it OK, what is wrong, where should I look?" Proportion is secondary.

### Runtime And System State

Use:
- compact readiness strip
- process/service state
- current loops and background workers
- recent event list
- resource trend only when actual time series exists

Avoid:
- generic numeric cards with unexplained keys
- treating readiness strings as chart categories

Rationale:
Runtime state is an operating panel. It should privilege state, freshness, and blocked components.

### Work, Commitments, Plans, And Schedules

Use:
- queues
- agenda timelines
- due-now sections
- blocked/pending/completed filters
- receipts/proof links

Avoid:
- pie or donut charts for task status as the primary view

Rationale:
The user needs to know what exists, what is next, and what is blocked.

### Memory And Cognitive Flow

Use:
- atlas/map for relationships
- chronological activity feed
- selected node detail
- retrieval inspection
- source/provenance labels
- distribution summaries only as secondary filter aids

Avoid:
- a wall of distribution charts as the first screen
- ring charts for data that should drive filtering or detail selection

Rationale:
Memory is for recall, evidence, and activation. Distribution counts can help filter, but they are not the main story.

### Inner Life: Daydream, Reflection, Somatic, Musubi, ToM

Use:
- current state capsule
- recent thought/reflection/proposal stream
- evidence and source-family labels
- route/status columns
- trend lines only when data is genuinely historical

Avoid:
- sentimental or decorative widgets that imply false cognition
- gauges or radars when the user needs text, evidence, or change over time

Rationale:
OpenCAS inner-life surfaces must be truthful and source-grounded. The UI should show what evidence exists and how it affects behavior.

### Usage And Cost

Use:
- tables for recent calls
- time-series bars/lines for tokens/cost
- totals with date window
- provider/model breakdown as secondary grouped bars

Avoid:
- single total donut charts

Rationale:
Usage data is mostly budget and diagnosis. Time and provider dimensions matter more than a proportion ring.

### Configuration

Use:
- forms
- toggles
- editable fields
- validation results
- redaction and provenance labels

Avoid:
- charts

Rationale:
Configuration is an interaction workflow.

### Communication

Use:
- chat transcript
- voice controls
- session list
- attachment/upload controls
- model routing controls where relevant

Avoid:
- summarizing conversation state as generic cards

Rationale:
Communication is a direct interaction surface.

## Program Manager Shell

The main window should be redesigned around a Program Manager metaphor.

### Visual Direction

- gray application background, raised/sunken panel borders, and compact classic controls
- menu bar with `File`, `Programs`, `Windows`, `View`, `Help`
- group windows or group panes with title bars
- icon grid with text labels under icons
- double-click to open programs
- selection rectangle/keyboard navigation where practical
- bottom status strip for target server and service state

This should be inspired by Windows 3.1, not a pixel-perfect clone. It still needs to be readable and usable on a modern Linux desktop.

### Program Groups

Initial groups:
- Agent: Chat/Voice, Expression
- Observe: Overview, Health, Memory, Daydream, Cognition Audit, Logs
- Work: Operations, Schedule, Executive, Shadow
- Configure: Config, Platform, System
- Connect: Phone, Telegram
- Tools: Endpoint Explorer

The current group labels are close, but the shell should make groups feel like program folders rather than dashboard categories.

### Program Tiles

Each program icon should show:
- icon
- program name
- one concise state line
- optional badge: ok, warn, fail, stale, active

The state line must be semantic, not a chart summary. Examples:
- Health: `warn: consolidation stale`
- Memory: `37.7k episodes, live flow idle`
- Schedule: `0 due, 2 upcoming`
- Cognition Audit: `1/9 promise proofs linked`
- Chat: `default session ready`

### Window Management

Keep floating windows. Add:
- tile horizontally
- tile vertically
- cascade
- restore all
- close all
- remember open workspace layout

This supports the "canvas used to configure, observe and communicate" goal without requiring a full MDI rewrite immediately.

## Program Registry

The existing `EndpointManifest` should become the seed of a real registry.

Each program spec should declare:

- `id`
- `title`
- `group`
- `summary`
- `kind`: native, declarative, diagnostic
- `default_size`
- `icon`
- `permissions`: endpoint paths and methods
- `refresh_policy`: manual, interval, live stream, hidden-paused
- `presenters`: ordered presenter declarations
- `actions`: optional POST/PATCH/DELETE actions
- `trust_origin`: built_in, operator_installed, agent_proposed

Built-in native programs continue to map to C++ widgets through `WindowManager`.

Declarative programs use safe presenter types:

- status checklist
- table/list
- timeline
- activity feed
- key-value inspector
- trend chart
- grouped bar chart
- relationship graph
- form
- markdown/text note
- raw JSON fallback

No declarative program should get arbitrary script execution in the first implementation. Agent-created programs should create proposed manifests under OpenCAS state or workspace, then require operator trust before appearing in the manager.

## Generic Visual Window Replacement

`VisualSuiteWindow` should not infer charts from arbitrary JSON. It should be replaced or narrowed into `ProgramSurfaceWindow`, which renders only explicitly declared presenters.

Transitional behavior:

- if a program has no presenter declarations, show a structured endpoint inspector
- endpoint inspector defaults to tree/table/text, not charts
- raw JSON remains one tab
- no donut/radar/chart appears unless the manifest requested it for a named data path

This keeps endpoint coverage while removing misleading visualization.

## Initial Program Redesigns

### Overview

Purpose:
Show current operational posture.

Primary presenters:
- readiness strip
- active work/next obligation list
- latest meaningful event feed
- health action summary

No donut charts.

### Health

Purpose:
Locate readiness problems.

Primary presenters:
- grouped checklist
- warnings/failures pinned first
- health history as event list or sparkline

Remove the donut chart as primary UI.

### Memory

Purpose:
Understand recall, evidence, and live cognitive activity.

Primary presenters:
- atlas as primary
- thought/activity feed beside or below it
- selection detail
- retrieval inspector
- distribution summaries collapsed into filters/side drawer

Do not lead with seven charts.

### Cognition Audit

Purpose:
Show whether OpenCAS is keeping promises and closing loops.

Primary presenters:
- proof coverage table
- continuity measurement status
- proactive channel evidence
- duplicate loop warnings
- gaps requiring action

No generic visual summary.

### Identity

Purpose:
Show current self/user/relationship state and evidence.

Primary presenters:
- state capsule
- musubi dimensions as labeled bars or compact table
- ToM belief table/graph only when relationships are explicit
- continuity notes with evidence links

Avoid decorative radar as default.

### Daydream

Purpose:
Show reflective intake, routed thoughts, keeper memories, conflicts, and proposals.

Primary presenters:
- recent runs
- routed/reflection/proposal feed
- conflict list
- keeper/proposal status

Only use flow diagrams where routes between states are explicit.

### Usage

Purpose:
Understand cost/load.

Primary presenters:
- time-series cost/tokens
- recent usage table
- provider/model grouped bars

### Config

Purpose:
Configure safely.

Primary presenters:
- editable forms
- validation
- redacted values
- restart-required indicators

## Agent-Created Program Path

Long-term workflow:

1. Agent proposes a program manifest with purpose, endpoints, presenters, actions, and trust reason.
2. OpenCAS backend validates endpoint permissions and rejects unsafe or unknown presenter types.
3. Manager lists proposed programs in a `Program Inbox`.
4. Operator can preview, approve, reject, or install.
5. Installed programs appear in a group and persist locally.
6. Later, native-code programs can exist, but only as separately reviewed signed bundles.

First implementation should only support built-in and local declarative manifests. Do not execute agent-supplied code in the manager.

## Implementation Phases

### Phase 1: Design Contract And Shell Direction

- add this spec
- update `docs/DESIGN.md` to reject automatic charting
- define presenter taxonomy in code comments or a small header
- add tests that prove generic endpoint windows do not auto-create donut/radar charts

### Phase 2: Program Manager Shell

- restyle main shell toward Windows 3.1 Program Manager
- add menu bar
- make program groups feel like folders/panes
- move base URL/service controls into a connection/status area
- add tile/restore window commands
- keep current manifest-backed launch behavior

### Phase 3: Semantic Presenter Layer

- add presenter declarations to `EndpointManifest`
- create `ProgramSurfaceWindow`
- replace automatic chart inference with explicit presenters
- keep Endpoint Explorer for raw/debug work

### Phase 4: Redesign Existing Generic Programs

- Overview, Operations, Daydream, Identity, Executive, Platform, System, Shadow, Logs, Phone, Telegram
- each gets presenter declarations based on its actual job
- delete or demote arbitrary metric cards and donut charts

### Phase 5: Memory And Health Cleanup

- remove health donut as primary UI
- move memory distributions into filter/summary affordances
- keep atlas and thought flow as the primary memory surface
- preserve useful specialist widgets only where their data contract is real

### Phase 6: Declarative Program Registry

- load trusted declarative manifests from a local manager config directory
- show proposed/installed state
- add disabled preview for agent-proposed programs
- no arbitrary script execution

## Acceptance Criteria

- No window uses a donut, radar, gauge, graph, or ring chart unless a presenter explicitly declares why that chart type is appropriate.
- Health opens to a checklist with warnings and failures immediately visible.
- Memory opens to atlas/activity/detail, not a chart grid.
- Cognition Audit opens to proof/gap/continuity evidence, not generic metric cards.
- Main window visually reads as a Program Manager style shell with groups and icons.
- Program launch, cascade, tile, close-all, and persisted geometry work.
- Existing custom windows still build and smoke-test.
- Hidden/closed programs do not keep polling.
- Agent-created programs have a manifest/trust path and cannot execute arbitrary code.

## Non-Goals For The First Implementation

- pixel-perfect Windows 3.1 clone
- runtime execution of agent-supplied JavaScript or native code
- replacing every custom widget in one pass
- removing Endpoint Explorer
- changing OpenCAS backend data semantics just to satisfy UI shapes

## Verification Plan

- `cmake --build build --target program_manager_smoke visual_suite_window_smoke memory_window_smoke health_window_smoke opencas-manager`
- `QT_QPA_PLATFORM=offscreen ./build/program_manager_smoke`
- `QT_QPA_PLATFORM=offscreen ./build/visual_suite_window_smoke`
- `QT_QPA_PLATFORM=offscreen ./build/memory_window_smoke`
- `QT_QPA_PLATFORM=offscreen ./build/health_window_smoke`
- live check against `http://127.0.0.1:32147` for health, memory, cognition audit, and manager launch
