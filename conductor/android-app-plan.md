# Implementation Plan: Native Android OpenCAS Manager

## Goal
Create a native Android version of OpenCAS Manager that acts as an executive assistant, adapts desktop features for mobile, and integrates periodic location reporting to the OpenCAS agent.

## Tech Stack
- **Language:** Kotlin
- **UI Framework:** Jetpack Compose
- **Architecture:** MVVM / Clean Architecture
- **Concurrency:** Coroutines & Flows
- **Network:** Retrofit or Ktor (will check existing usage)
- **Background Tasks:** Android Foreground Service (for Location & Assistant/Wake-word)
- **Permissions:** ACCESS_FINE_LOCATION, ACCESS_COARSE_LOCATION, RECORD_AUDIO, POST_NOTIFICATIONS (Android 13+)

## Core Features

### 1. Device Assistant & Wake-Word
- Register as a `VoiceInteractionService` or use a background listener for a configurable wake word.
- Integrate with the OpenCAS `/api/chat/voice/transcribe` and `/api/chat/send` endpoints.
- Support natural conversation loops and "barge-in" detection (stopping playback when user speaks).

### 2. Location Tracking
- Foreground service to periodically poll GPS coordinates.
- Reporting interval should be configurable (e.g., every 5-30 minutes).
- Send location data to a new or existing OpenCAS endpoint (to be confirmed, e.g., `/api/identity/location`).

### 3. Expression & Emotion Avatar
- Display the `Expression` (Emotion Face) using the existing assets.
- Subtle animations (pulsing/eye-blinks) and mapping somatic states to PNG/MP4 assets.
- Floating "Chat Bubbles" or a persistent "Assistant Avatar" on the home screen.

### 4. Chat & Messaging
- A streamlined chat interface for text/voice interaction.
- Support for streaming responses if the API supports it.

### 5. Configuration
- UI to configure:
  - OpenCAS Server URL & API Key.
  - Wake-word choice.
  - Location reporting frequency.
  - Voice/Speech settings.

## Phased Approach

### Phase 1: Project Scaffolding & Configuration
- Create the Android project structure.
- Implement the settings screen to connect to the backend.
- Define the `EndpointManifest` equivalent in Kotlin.

### Phase 2: Location Reporting Service
- Implement the `LocationReportService`.
- Request and handle background location permissions.
- Validate reporting to the backend.

### Phase 3: Expression & Chat UI
- Adapt the `EmotionAvatarWidget` to Compose.
- Implement the `ChatScreen` with text-to-speech and speech-to-text integration.

### Phase 4: Assistant & Wake-Word Service
- Implement the `WakeWordService`.
- Register the app as a system assistant.

## Adaptations from Desktop
- **Omit:** Detailed chart widgets (Radar, Trend) unless specifically requested later. Focus on the core assistant experience.
- **Omit:** Heavy-duty "Memory Atlas" (pan/zoom scene) - replace with a simplified list or condensed view if needed.
- **Focus:** Proactive assistance based on location and intent.

## Verification Strategy
- **Unit Tests:** API Client, Location logic, Emotion mapping.
- **UI Tests:** Compose tests for Chat and Config screens.
- **End-to-End:** Verify location updates appear on the agent's side (logs) and assistant responds to the wake word.
