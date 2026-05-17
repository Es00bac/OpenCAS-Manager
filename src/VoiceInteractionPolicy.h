#pragma once

#include <QString>

enum class VoiceTranscriptAction {
    IgnoreUntilWake,
    WakeOnly,
    SendMessage,
    EndConversation,
};

struct VoiceTranscriptDecision {
    VoiceTranscriptAction action = VoiceTranscriptAction::SendMessage;
    QString message;
    QString statusText;
    bool activateConversation = false;
    bool deactivateConversation = false;
};

QString normalizedVoiceKeyword(const QString &keyword);
bool voiceTranscriptContainsWakeKeyword(const QString &transcript, const QString &keyword);
bool voiceTranscriptEndsConversation(const QString &transcript);
VoiceTranscriptDecision classifyVoiceTranscript(const QString &transcript,
                                                const QString &wakeKeyword,
                                                bool wakeKeywordEnabled,
                                                bool conversationActive);
