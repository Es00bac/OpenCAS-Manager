#include "ApiClient.h"
#include "VoiceInteractionPolicy.h"
#include "widgets/ChatWindow.h"

#include <QApplication>
#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace {

bool require(bool condition, int code)
{
    return condition ? true : (exit(code), false);
}

QJsonDocument sampleOverview()
{
    return QJsonDocument(QJsonObject{
        {QStringLiteral("overview"), QJsonObject{
            {QStringLiteral("current"), QJsonObject{
                {QStringLiteral("default_llm_model"), QStringLiteral("kimi-coding/k2p5")},
                {QStringLiteral("model_routing"), QJsonObject{
                    {QStringLiteral("mode"), QStringLiteral("tiered")},
                    {QStringLiteral("auto_escalation"), true},
                    {QStringLiteral("configured"), QJsonObject{
                        {QStringLiteral("mode"), QStringLiteral("tiered")},
                        {QStringLiteral("single_model"), QStringLiteral("kimi-coding/k2p5")},
                        {QStringLiteral("light_model"), QStringLiteral("zai-coding/glm-4.7-flash")},
                        {QStringLiteral("standard_model"), QStringLiteral("kimi-coding/k2p5")},
                        {QStringLiteral("high_model"), QStringLiteral("zai-coding/glm-5.1")},
                        {QStringLiteral("extra_high_model"), QStringLiteral("zai-coding/glm-5.1")},
                        {QStringLiteral("single_reasoning_effort"), QStringLiteral("medium")},
                        {QStringLiteral("light_reasoning_effort"), QStringLiteral("medium")},
                        {QStringLiteral("standard_reasoning_effort"), QStringLiteral("medium")},
                        {QStringLiteral("high_reasoning_effort"), QStringLiteral("high")},
                        {QStringLiteral("extra_high_reasoning_effort"), QStringLiteral("xhigh")},
                        {QStringLiteral("auto_escalation"), true},
                    }},
                    {QStringLiteral("effective"), QJsonObject{
                        {QStringLiteral("light"), QStringLiteral("zai-coding/glm-4.7-flash")},
                        {QStringLiteral("standard"), QStringLiteral("kimi-coding/k2p5")},
                        {QStringLiteral("high"), QStringLiteral("zai-coding/glm-5.1")},
                        {QStringLiteral("extra_high"), QStringLiteral("zai-coding/glm-5.1")},
                    }},
                    {QStringLiteral("effective_reasoning"), QJsonObject{
                        {QStringLiteral("light"), QStringLiteral("medium")},
                        {QStringLiteral("standard"), QStringLiteral("medium")},
                        {QStringLiteral("high"), QStringLiteral("high")},
                        {QStringLiteral("extra_high"), QStringLiteral("xhigh")},
                    }},
                }},
            }},
            {QStringLiteral("available_models"), QJsonArray{
                QStringLiteral("kimi-coding/k2p5"),
                QStringLiteral("zai-coding/glm-4.7-flash"),
                QStringLiteral("zai-coding/glm-5.1"),
            }},
        }},
    });
}

QJsonDocument sampleContext()
{
    return QJsonDocument(QJsonObject{
        {QStringLiteral("somatic"), QJsonObject{
            {QStringLiteral("somatic_tag"), QStringLiteral("continuity_pressure")},
            {QStringLiteral("valence"), 0.208},
            {QStringLiteral("energy"), 1.0},
            {QStringLiteral("focus"), 0.5},
            {QStringLiteral("tension"), 0.047},
        }},
        {QStringLiteral("lane"), QJsonObject{
            {QStringLiteral("resolved_model"), QStringLiteral("kimi-coding/k2p5")},
            {QStringLiteral("profile_id"), QStringLiteral("kimi-coding:default")},
            {QStringLiteral("reasoning_effort"), QStringLiteral("medium")},
            {QStringLiteral("reasoning_supported"), true},
        }},
        {QStringLiteral("executive"), QJsonObject{
            {QStringLiteral("intention"), QStringLiteral("Revise the chapter with better continuity.")},
            {QStringLiteral("capacity_remaining"), 5},
        }},
    });
}

QJsonDocument sampleVoiceStatus()
{
    return QJsonDocument(QJsonObject{
        {QStringLiteral("elevenlabs_available"), true},
        {QStringLiteral("local_stt_available"), true},
        {QStringLiteral("local_tts_available"), true},
        {QStringLiteral("elevenlabs_voice_id"), QStringLiteral("voice-1")},
        {QStringLiteral("local_voice_name"), QStringLiteral("Aira")},
        {QStringLiteral("local_voice_resolved"), QStringLiteral("en-US-AriaNeural")},
        {QStringLiteral("expressive_supported"), true},
    });
}

} // namespace

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);

    ApiClient client;
    ChatWindow window(&client);
    window.applyRoutingForTest(sampleOverview());
    window.applyContextSummaryForTest(sampleContext());
    window.applyVoiceStatusForTest(sampleVoiceStatus());

    require(window.hasModelSelectorForTest(), 2);
    require(window.hasVoiceControlsForTest(), 8);
    require(window.availableModelCountForTest() == 3, 3);
    require(window.selectedChatModelForTest() == QStringLiteral("kimi-coding/k2p5"), 4);
    require(window.routingPayloadForTest().object().value(QStringLiteral("model_routing")).toObject().value(QStringLiteral("mode")).toString() == QStringLiteral("tiered"), 5);
    require(window.somaticSignalTextForTest().contains(QStringLiteral("continuity_pressure")), 6);
    require(window.somaticSignalStyleForTest().contains(QStringLiteral("background")), 7);
    require(window.voiceStatusTextForTest().contains(QStringLiteral("Voice ready")), 9);
    require(!window.voiceTranscriptNeedsReviewForTest(QStringLiteral("I just started watching this new anime.")), 10);

    QString repeatedTranscript;
    for (int i = 0; i < 8; ++i)
        repeatedTranscript += QStringLiteral("I'm not going to have any left to watch. ");
    require(window.voiceTranscriptNeedsReviewForTest(repeatedTranscript), 11);

    QString longTranscript;
    for (int i = 0; i < 140; ++i)
        longTranscript += QStringLiteral("word ");
    require(window.voiceTranscriptNeedsReviewForTest(longTranscript), 12);

    const VoiceTranscriptDecision dormant =
        classifyVoiceTranscript(QStringLiteral("Can you hear me?"), QStringLiteral("Bulma"), true, false);
    require(dormant.action == VoiceTranscriptAction::IgnoreUntilWake, 13);

    const VoiceTranscriptDecision wakeWithRequest =
        classifyVoiceTranscript(QStringLiteral("Hey Bulma, can you check the logs?"), QStringLiteral("Bulma"), true, false);
    require(wakeWithRequest.action == VoiceTranscriptAction::SendMessage, 14);
    require(wakeWithRequest.activateConversation, 15);
    require(wakeWithRequest.message == QStringLiteral("can you check the logs?"), 16);

    const VoiceTranscriptDecision wakeOnly =
        classifyVoiceTranscript(QStringLiteral("hey bulma"), QStringLiteral("Bulma"), true, false);
    require(wakeOnly.action == VoiceTranscriptAction::WakeOnly, 17);
    require(wakeOnly.activateConversation, 18);

    const VoiceTranscriptDecision activeFollowup =
        classifyVoiceTranscript(QStringLiteral("Can you keep going?"), QStringLiteral("Bulma"), true, true);
    require(activeFollowup.action == VoiceTranscriptAction::SendMessage, 19);
    require(activeFollowup.message == QStringLiteral("Can you keep going?"), 20);

    const VoiceTranscriptDecision endIntent =
        classifyVoiceTranscript(QStringLiteral("Okay, I'm done talking for now."), QStringLiteral("Bulma"), true, true);
    require(endIntent.action == VoiceTranscriptAction::EndConversation, 21);
    require(endIntent.deactivateConversation, 22);

    const VoiceTranscriptDecision negatedEndIntent =
        classifyVoiceTranscript(QStringLiteral("I'm not done talking about this."), QStringLiteral("Bulma"), true, true);
    require(negatedEndIntent.action == VoiceTranscriptAction::SendMessage, 23);

    return 0;
}
