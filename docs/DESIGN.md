# OpenCAS Manager Design

## Goal

OpenCAS Manager is a native Qt6 application, not a webview wrapper. It is one program that behaves like a suite of focused management apps: each OpenCAS subsystem opens as a floating widget window with its own refresh cadence and API surface.

The product direction is now defined by [2026-05-15-first-principles-manager-redesign.md](specs/2026-05-15-first-principles-manager-redesign.md): the manager is a Program Manager style workspace for configuring, observing, and communicating with OpenCAS. Data must be displayed according to its purpose, not because arbitrary JSON fields can be converted into charts.

## Program Registry Model

The web dashboard remains useful reference material, but native manager programs are not obligated to mimic dashboard panels. `EndpointManifest` is the seed of the program registry: each program should declare its purpose, endpoints, refresh behavior, actions, and semantic presenters. New endpoints should be exposed through raw Endpoint Explorer first, then promoted into a program only when the program has a clear operator job.

Generic display must default to structured endpoint inspection. It must not infer donut charts, radar charts, gauges, or graph views from arbitrary numeric fields.

## Current Native Windows

- Chat
- Overview
- Health
- Operations
- Schedule
- Usage
- Daydream
- Memory
- Identity
- Expression
- Executive
- Platform
- System
- Shadow
- Logs
- Phone
- Telegram
- Config
- Endpoint Explorer

## Native Memory Atlas

The Memory window is not a JSON fallback. It has a custom `MemoryAtlasView` scene that renders nodes and edges from `/api/memory/landscape`, supports wheel zoom, pan, click selection, color modes, distilled-memory diamonds, animated edge-flow dots, pulsing selected nodes, node detail via `/api/memory/node-detail`, timeline loading, and retrieval inspection via `/api/memory/retrieval-inspect`.

The visual hierarchy should keep raw JSON last, but visual summaries must be purposeful. Memory should lead with atlas, activity flow, selection detail, and retrieval inspection. Distribution summaries belong behind filters or secondary context. Health should lead with a checklist and action summary, not a donut chart.

## Native Voice And Expression

The Chat window keeps provider logic in OpenCAS and uses Qt only for capture, transport, playback, and controls. Microphone audio is recorded through Qt Multimedia, uploaded to `/api/chat/voice/transcribe`, sent through `/api/chat/send` with `voice_input` metadata, and played from the returned `voice_output` URL when speech is enabled. The conversational loop supports a configurable wake keyword, keeps the conversation active after wake so follow-up utterances do not repeat the keyword, recognizes natural stop/end intents, and uses microphone level monitoring to stop playback when the user barges in.

The Expression window is grounded in live somatic state. It polls `/api/identity/somatic`, maps `primary_emotion` or `somatic_tag` to the closest bundled expression asset, and renders the face with continuous subtle animation plus visual somatic bars. Missing OpenCAS emotions map to nearest available assets instead of inventing fake expression states.

## Update Rule

When OpenCAS gains a new dashboard feature:

1. Add its endpoint to Endpoint Explorer or a program manifest.
2. Define the operator question the surface answers.
3. Choose explicit semantic presenters for that question: checklist, table, timeline, activity feed, form, trend, relationship graph, or raw inspector.
4. Add or update a smoke-test assertion if it is a required management surface.
5. If the workflow needs custom interaction, add a focused widget instead of expanding a generic helper into a god object.
