#include "VoiceInteractionPolicy.h"

#include <QRegularExpression>
#include <QStringList>

namespace {

QString normalizedSpeechText(const QString &value)
{
    QString text = value.toLower();
    text.replace(QRegularExpression(QStringLiteral("[^\\p{L}\\p{N}' ]+")), QStringLiteral(" "));
    text.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral(" "));
    return text.trimmed();
}

bool containsPhrase(const QString &haystack, const QString &phrase)
{
    const QString needle = normalizedSpeechText(phrase);
    if (needle.isEmpty())
        return false;
    return haystack == needle ||
           haystack.startsWith(needle + QLatin1Char(' ')) ||
           haystack.endsWith(QLatin1Char(' ') + needle) ||
           haystack.contains(QLatin1Char(' ') + needle + QLatin1Char(' '));
}

bool containsAnyPhrase(const QString &text, const QStringList &phrases)
{
    for (const QString &phrase : phrases) {
        if (containsPhrase(text, phrase))
            return true;
    }
    return false;
}

QString stripWakePhrase(const QString &transcript, const QString &wakeKeyword)
{
    const QString keyword = normalizedVoiceKeyword(wakeKeyword);
    if (keyword.isEmpty())
        return transcript.trimmed();

    const QStringList terms = keyword.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (terms.isEmpty())
        return transcript.trimmed();

    QStringList escapedTerms;
    escapedTerms.reserve(terms.size());
    for (const QString &term : terms)
        escapedTerms << QRegularExpression::escape(term);
    const QRegularExpression wakeExpression(
        QStringLiteral("\\b%1\\b").arg(escapedTerms.join(QStringLiteral("[\\s,;:.!?-]+"))),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch match = wakeExpression.match(transcript);
    if (!match.hasMatch())
        return transcript.trimmed();

    QString remainder = transcript.mid(match.capturedEnd()).trimmed();
    remainder.remove(QRegularExpression(QStringLiteral("^[\\s,;:.!?-]+")));
    return remainder.trimmed();
}

} // namespace

QString normalizedVoiceKeyword(const QString &keyword)
{
    return normalizedSpeechText(keyword);
}

bool voiceTranscriptContainsWakeKeyword(const QString &transcript, const QString &keyword)
{
    return containsPhrase(normalizedSpeechText(transcript), keyword);
}

bool voiceTranscriptEndsConversation(const QString &transcript)
{
    const QString text = normalizedSpeechText(transcript);
    if (text.isEmpty())
        return false;

    if (containsAnyPhrase(text, {
            QStringLiteral("not done"),
            QStringLiteral("don't stop"),
            QStringLiteral("do not stop"),
            QStringLiteral("keep listening"),
            QStringLiteral("keep talking"),
            QStringLiteral("don't shut up"),
            QStringLiteral("do not shut up"),
        }))
        return false;

    return containsAnyPhrase(text, {
        QStringLiteral("conversation is over"),
        QStringLiteral("end the conversation"),
        QStringLiteral("end conversation"),
        QStringLiteral("stop the conversation"),
        QStringLiteral("exit voice mode"),
        QStringLiteral("cancel voice mode"),
        QStringLiteral("i'm done talking"),
        QStringLiteral("im done talking"),
        QStringLiteral("done talking"),
        QStringLiteral("i am done talking"),
        QStringLiteral("that's all for now"),
        QStringLiteral("thats all for now"),
        QStringLiteral("that's all"),
        QStringLiteral("thats all"),
        QStringLiteral("we're done"),
        QStringLiteral("were done"),
        QStringLiteral("we are done"),
        QStringLiteral("talk later"),
        QStringLiteral("stop listening"),
        QStringLiteral("go quiet"),
        QStringLiteral("be quiet"),
        QStringLiteral("shut up"),
        QStringLiteral("stop talking"),
        QStringLiteral("go to sleep"),
        QStringLiteral("sleep now"),
    });
}

VoiceTranscriptDecision classifyVoiceTranscript(const QString &transcript,
                                                const QString &wakeKeyword,
                                                bool wakeKeywordEnabled,
                                                bool conversationActive)
{
    VoiceTranscriptDecision decision;
    const QString trimmed = transcript.trimmed();
    const QString keyword = normalizedVoiceKeyword(wakeKeyword);

    if (trimmed.isEmpty()) {
        decision.action = wakeKeywordEnabled && !conversationActive
            ? VoiceTranscriptAction::IgnoreUntilWake
            : VoiceTranscriptAction::SendMessage;
        decision.statusText = wakeKeywordEnabled && !conversationActive
            ? QStringLiteral("Waiting for wake keyword%1.")
                  .arg(keyword.isEmpty() ? QString() : QStringLiteral(" \"%1\"").arg(keyword))
            : QStringLiteral("No speech was detected.");
        return decision;
    }

    if (conversationActive && voiceTranscriptEndsConversation(trimmed)) {
        decision.action = VoiceTranscriptAction::EndConversation;
        decision.deactivateConversation = true;
        decision.statusText = QStringLiteral("Conversation ended. Waiting for the wake keyword.");
        return decision;
    }

    if (wakeKeywordEnabled && !conversationActive) {
        if (!voiceTranscriptContainsWakeKeyword(trimmed, keyword)) {
            decision.action = VoiceTranscriptAction::IgnoreUntilWake;
            decision.statusText = QStringLiteral("Waiting for wake keyword%1.")
                                      .arg(keyword.isEmpty() ? QString() : QStringLiteral(" \"%1\"").arg(keyword));
            return decision;
        }

        decision.activateConversation = true;
        decision.message = stripWakePhrase(trimmed, keyword);
        if (decision.message.isEmpty()) {
            decision.action = VoiceTranscriptAction::WakeOnly;
            decision.statusText = QStringLiteral("Wake keyword heard. Listening.");
            return decision;
        }
        decision.action = VoiceTranscriptAction::SendMessage;
        decision.statusText = QStringLiteral("Wake keyword heard.");
        return decision;
    }

    decision.action = VoiceTranscriptAction::SendMessage;
    decision.message = trimmed;
    return decision;
}
