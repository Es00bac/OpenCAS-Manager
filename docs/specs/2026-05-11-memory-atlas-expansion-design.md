# Memory Atlas Expansion: 10 New Visualizations

Date: 2026-05-11
Status: Approved

## Summary

Add 10 new visualization widgets to the Memory Atlas, covering OpenCAS data sources not currently displayed: identity/musubi, ToM, somatic state, creative ladder, affective trends, consolidation, sessions, daydream signals, and system health. Includes one QOpenGLWidget-based 3D memory constellation.

## Current State

- 5 atlas layouts: live_flow, radial_flow, timeline_flow, orbit_flow, projection
- 7 distribution charts: Node Types, Kinds, Edge Kinds, Emotion, Embedding Models, Proposal Status, Context Lanes
- 7 color modes: kind, lane, node_type, emotion, salience, somatic_tag, embedding_model
- Thought flow panel, activity beams, node selection/detail

## New Visualizations

### 1. 3D Memory Constellation (QOpenGLWidget)

- Perspective camera with mouse-drag rotation and scroll zoom
- Nodes as GL spheres with depth fog, edges as GL lines
- Z-axis = node age (recent near, old far)
- Color modes inherited from existing atlas
- Glow halos on active nodes
- Data: `/api/memory/landscape`

### 2. Musubi Relational Radar (QPainter)

- Animated spider/radar chart: trust, resonance, presence, attunement axes
- Filled polygon = current composite, ghost polygon = previous for trend
- Score labels at axis endpoints
- Data: `/api/identity/musubi`

### 3. ToM Belief Graph (QPainter)

- Force-directed mini-graph of beliefs
- Node size = confidence, color = topic
- Red dashed = contradiction edges, green solid = supporting
- Side panel for intentions
- Data: `/api/identity/tom`

### 4. Somatic State Gauges (QPainter)

- 4 circular analog gauges: energy, stress, mood, cognitive load
- Animated needle with smooth sweep
- Color zones (green/yellow/red)
- Trend arrows
- Data: `/api/identity/somatic`

### 5. Creative Ladder Pipeline (QPainter)

- Vertical stages: spark → note → artifact → micro-task → project → work stream
- Animated cards flowing between stages
- Count badges per stage
- Data: `/api/daydream/promotions` + `/api/daydream/sparks`

### 6. Affective Heatmap (QPainter)

- Calendar grid: X = days, Y = hours
- Cell intensity = activity volume, hue = dominant emotion
- Tooltip on hover
- Data: `/api/monitor/affective-trends`

### 7. Consolidation River (QPainter)

- Stacked stream/area chart over time
- Layers: episodes, memories, proposals, reflections
- Flowing animation, time zoom/pan
- Data: `/api/memory/episodes` + `/api/daydream/summary`

### 8. Session Swim Lanes (QPainter)

- Horizontal swim-lane timeline
- Each lane = session, bars = episode activity
- Color = dominant kind/emotion
- Data: `/api/telemetry/sessions` + `/api/telemetry/events`

### 9. Daydream Signal Map (QPainter)

- Radial pulse from center hub
- Expanding rings = signals (reflection, conflict, spark, initiative)
- Fades like sonar
- Data: `/api/daydream/signals` + `/api/daydream/summary`

### 10. System Health Topology (QPainter)

- Network of subsystem nodes
- Color: green/yellow/red/gray by health
- Pulse on active data flows
- Data: `/api/monitor/health` + `/api/monitor/runtime`

## New Files

| File | Viz |
|------|-----|
| `src/widgets/MemoryConstellation3D.h/cpp` | #1 |
| `src/widgets/MusubiRadarWidget.h/cpp` | #2 |
| `src/widgets/TomBeliefGraphWidget.h/cpp` | #3 |
| `src/widgets/SomaticGaugeWidget.h/cpp` | #4 |
| `src/widgets/CreativeLadderWidget.h/cpp` | #5 |
| `src/widgets/AffectiveHeatmapWidget.h/cpp` | #6 |
| `src/widgets/ConsolidationRiverWidget.h/cpp` | #7 |
| `src/widgets/SessionSwimLanesWidget.h/cpp` | #8 |
| `src/widgets/DaydreamSignalMapWidget.h/cpp` | #9 |
| `src/widgets/SystemHealthWidget.h/cpp` | #10 |

## Layout Integration

- Existing 7 distribution charts remain in visual grid
- New `QTabWidget` below grid with tabs: "Insights" (widgets 2-10 in 3x3 grid) and "3D Atlas" (widget 1)
- Each widget auto-refreshes on 5-15s timer
- Click any widget to pop out into floating window

## Backend Requirements

No new OpenCAS endpoints needed. All data sources already exist.

## Build Changes

- CMakeLists.txt: add all 20 new source files, link OpenGL (`Qt6::OpenGLWidgets`)
- No new external dependencies beyond Qt OpenGL
