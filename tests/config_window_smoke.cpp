#include "ApiClient.h"
#include "widgets/ConfigWindow.h"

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
            {QStringLiteral("config_mode"), QStringLiteral("copied-local")},
            {QStringLiteral("current"), QJsonObject{
                {QStringLiteral("default_llm_model"), QStringLiteral("kimi-coding/k2p5")},
                {QStringLiteral("embedding_model_id"), QStringLiteral("google/embeddinggemma-300m")},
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
                }},
            }},
            {QStringLiteral("credential_health"), QJsonObject{
                {QStringLiteral("profile_count"), 4},
                {QStringLiteral("healthy_profile_count"), 2},
                {QStringLiteral("expired_profile_count"), 2},
                {QStringLiteral("available_model_count"), 24},
                {QStringLiteral("embedding_model_count"), 2},
            }},
            {QStringLiteral("available_models"), QJsonArray{
                QStringLiteral("kimi-coding/k2p5"),
                QStringLiteral("zai-coding/glm-4.7-flash"),
                QStringLiteral("zai-coding/glm-5.1"),
            }},
            {QStringLiteral("available_embedding_models"), QJsonArray{
                QStringLiteral("google/embeddinggemma-300m"),
                QStringLiteral("local-fallback"),
            }},
            {QStringLiteral("auth_profiles"), QJsonArray{
                QJsonObject{{QStringLiteral("profile_id"), QStringLiteral("kimi-coding:default")},
                            {QStringLiteral("provider"), QStringLiteral("kimi-coding")},
                            {QStringLiteral("type"), QStringLiteral("api_key")},
                            {QStringLiteral("expired"), false}},
                QJsonObject{{QStringLiteral("profile_id"), QStringLiteral("openai-codex:chatgpt-plus")},
                            {QStringLiteral("provider"), QStringLiteral("openai-codex")},
                            {QStringLiteral("type"), QStringLiteral("oauth")},
                            {QStringLiteral("expired"), true}},
            }},
            {QStringLiteral("provider_setup_catalog"), QJsonArray{
                QJsonObject{{QStringLiteral("family_id"), QStringLiteral("moonshot")},
                            {QStringLiteral("display_name"), QStringLiteral("Moonshot / Kimi")},
                            {QStringLiteral("presets"), QJsonArray{
                                QJsonObject{{QStringLiteral("preset_id"), QStringLiteral("kimi_coding_api")},
                                            {QStringLiteral("label"), QStringLiteral("Kimi coding API key")},
                                            {QStringLiteral("supports_api_key"), true},
                                            {QStringLiteral("supports_custom_base_url"), true},
                                            {QStringLiteral("supports_custom_models"), true},
                                            {QStringLiteral("default_model"), QStringLiteral("kimi-coding/k2p5")}},
                            }}},
                QJsonObject{{QStringLiteral("family_id"), QStringLiteral("zai")},
                            {QStringLiteral("display_name"), QStringLiteral("Z.ai / GLM")},
                            {QStringLiteral("presets"), QJsonArray{
                                QJsonObject{{QStringLiteral("preset_id"), QStringLiteral("coding_api")},
                                            {QStringLiteral("label"), QStringLiteral("GLM coding API key")},
                                            {QStringLiteral("supports_api_key"), true},
                                            {QStringLiteral("supports_custom_models"), true},
                                            {QStringLiteral("default_model"), QStringLiteral("zai-coding/glm-5.1")}},
                            }}},
            }},
        }},
    });
}

QJsonDocument samplePluginTrust()
{
    return QJsonDocument(QJsonObject{
        {QStringLiteral("available"), true},
        {QStringLiteral("policy_count"), 2},
        {QStringLiteral("entries"), QJsonArray{
            QJsonObject{{QStringLiteral("scope"), QStringLiteral("publisher")},
                        {QStringLiteral("value"), QStringLiteral("phase2 labs")},
                        {QStringLiteral("level"), QStringLiteral("trusted")},
                        {QStringLiteral("source"), QStringLiteral("feed")}},
            QJsonObject{{QStringLiteral("scope"), QStringLiteral("signer")},
                        {QStringLiteral("value"), QStringLiteral("phase2-feed-root")},
                        {QStringLiteral("level"), QStringLiteral("trusted")},
                        {QStringLiteral("source"), QStringLiteral("dashboard")}},
        }},
    });
}

QJsonDocument sampleWebTrust()
{
    return QJsonDocument(QJsonObject{
        {QStringLiteral("available"), true},
        {QStringLiteral("policy_count"), 1},
        {QStringLiteral("observed_domain_count"), 2},
        {QStringLiteral("entries"), QJsonArray{
            QJsonObject{{QStringLiteral("domain"), QStringLiteral("arxiv.org")},
                        {QStringLiteral("policy"), QStringLiteral("trusted")},
                        {QStringLiteral("learned_level"), QStringLiteral("trusted")},
                        {QStringLiteral("certainty"), 1.0},
                        {QStringLiteral("observations"), QJsonObject{{QStringLiteral("success_count"), 18}, {QStringLiteral("failure_count"), 0}}}},
            QJsonObject{{QStringLiteral("domain"), QStringLiteral("example.invalid")},
                        {QStringLiteral("policy"), QJsonValue::Null},
                        {QStringLiteral("learned_level"), QStringLiteral("unknown")},
                        {QStringLiteral("certainty"), 0.1}},
        }},
    });
}

} // namespace

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);

    ApiClient client;
    ConfigWindow window(&client);
    window.applyOverviewForTest(sampleOverview());
    window.applyPluginTrustForTest(samplePluginTrust());
    window.applyWebTrustForTest(sampleWebTrust());

    require(window.hasModelRoutingFormForTest(), 2);
    require(window.hasProviderSetupFormForTest(), 3);
    require(window.hasTrustPolicyFormForTest(), 4);
    require(window.hasWebTrustPolicyFormForTest(), 10);
    require(window.availableModelCountForTest() == 3, 5);
    require(window.providerFamilyCountForTest() == 2, 6);
    require(window.authProfileCountForTest() == 2, 7);
    require(window.pluginTrustEntryCountForTest() == 2, 8);
    require(window.webTrustEntryCountForTest() == 2, 11);
    require(window.modelRoutingPayloadForTest().object().value(QStringLiteral("model_routing")).toObject().value(QStringLiteral("mode")).toString() == QStringLiteral("tiered"), 9);
    require(window.selectedProviderFamilyForTest() == QStringLiteral("moonshot"), 12);
    require(window.selectedProviderPresetForTest() == QStringLiteral("kimi_coding_api"), 13);
    require(window.profileLabelForTest() == QStringLiteral("default"), 14);
    require(window.selectedDefaultModelForTest() == QStringLiteral("kimi-coding/k2p5"), 15);
    require(window.selectedStandardModelForTest() == QStringLiteral("kimi-coding/k2p5"), 16);

    return 0;
}
