#include "widgets/ConfigWindow.h"

#include "ApiClient.h"
#include "Theme.h"
#include "widgets/JsonViewWidget.h"
#include "widgets/MetricCardWidget.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QTabWidget>
#include <QTextEdit>
#include <QUrl>
#include <QVBoxLayout>
#include <utility>

namespace {

QString textValue(const QJsonObject &object, const QString &key, const QString &fallback = QString())
{
    const QString value = object.value(key).toString();
    return value.isEmpty() ? fallback : value;
}

QString boolText(bool value)
{
    return value ? QStringLiteral("on") : QStringLiteral("off");
}

QString escaped(const QString &value)
{
    return value.toHtmlEscaped();
}

QString providerFromModelId(const QString &modelId)
{
    const int slash = modelId.indexOf(QLatin1Char('/'));
    return slash > 0 ? modelId.left(slash) : QString();
}

QString profileLabelFromId(const QString &profileId, const QString &providerId)
{
    const QString prefix = providerId + QLatin1Char(':');
    if (!providerId.isEmpty() && profileId.startsWith(prefix))
        return profileId.mid(prefix.size());
    const int colon = profileId.indexOf(QLatin1Char(':'));
    return colon >= 0 ? profileId.mid(colon + 1) : profileId;
}

bool presetMatchesProvider(const QJsonObject &preset, const QString &providerId)
{
    if (providerId.isEmpty())
        return false;
    if (preset.value(QStringLiteral("provider_id")).toString() == providerId)
        return true;
    return providerFromModelId(preset.value(QStringLiteral("default_model")).toString()) == providerId;
}

} // namespace

ConfigWindow::ConfigWindow(ApiClient *client, QWidget *parent)
    : QWidget(parent), client_(client)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    auto *header = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("Configuration"), this);
    title->setObjectName(QStringLiteral("SectionLabel"));
    status_ = new QLabel(QStringLiteral("Idle"), this);
    status_->setObjectName(QStringLiteral("MutedLabel"));
    auto *refreshButton = new QPushButton(QStringLiteral("Refresh"), this);
    connect(refreshButton, &QPushButton::clicked, this, &ConfigWindow::refresh);
    header->addWidget(title);
    header->addWidget(status_, 1);
    header->addWidget(refreshButton);
    root->addLayout(header);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    auto *page = new QWidget(scroll);
    auto *pageLayout = new QVBoxLayout(page);
    pageLayout->setContentsMargins(0, 0, 0, 0);
    pageLayout->setSpacing(10);

    auto *cardGrid = new QGridLayout;
    const QStringList cardTitles = {
        QStringLiteral("Mode"),
        QStringLiteral("Profiles"),
        QStringLiteral("Healthy"),
        QStringLiteral("Models"),
        QStringLiteral("Embedding"),
        QStringLiteral("Escalation"),
    };
    for (int i = 0; i < cardTitles.size(); ++i) {
        auto *card = new MetricCardWidget(page);
        card->setMetric(cardTitles.at(i), QStringLiteral("--"), QString(), QColor(Theme::blue));
        cards_.append(card);
        cardGrid->addWidget(card, i / 3, i % 3);
    }
    pageLayout->addLayout(cardGrid);

    auto *tabs = new QTabWidget(page);

    auto *routingTab = new QWidget(tabs);
    auto *routingLayout = new QVBoxLayout(routingTab);
    auto *routingForm = new QFormLayout;
    routingMode_ = new QComboBox(routingTab);
    routingMode_->addItems({QStringLiteral("single"), QStringLiteral("tiered")});
    autoEscalation_ = new QCheckBox(QStringLiteral("Allow automatic tier escalation"), routingTab);
    defaultModel_ = new QComboBox(routingTab);
    singleModel_ = new QComboBox(routingTab);
    lightModel_ = new QComboBox(routingTab);
    standardModel_ = new QComboBox(routingTab);
    highModel_ = new QComboBox(routingTab);
    extraHighModel_ = new QComboBox(routingTab);
    singleReasoning_ = new QComboBox(routingTab);
    lightReasoning_ = new QComboBox(routingTab);
    standardReasoning_ = new QComboBox(routingTab);
    highReasoning_ = new QComboBox(routingTab);
    extraHighReasoning_ = new QComboBox(routingTab);
    for (QComboBox *combo : {singleReasoning_, lightReasoning_, standardReasoning_, highReasoning_, extraHighReasoning_})
        combo->addItems({QStringLiteral("low"), QStringLiteral("medium"), QStringLiteral("high"), QStringLiteral("xhigh")});
    routingForm->addRow(QStringLiteral("Routing mode"), routingMode_);
    routingForm->addRow(QStringLiteral("Default model"), defaultModel_);
    routingForm->addRow(QStringLiteral("Single model"), singleModel_);
    routingForm->addRow(QStringLiteral("Light model"), lightModel_);
    routingForm->addRow(QStringLiteral("Standard model"), standardModel_);
    routingForm->addRow(QStringLiteral("High model"), highModel_);
    routingForm->addRow(QStringLiteral("Extra-high model"), extraHighModel_);
    routingForm->addRow(QStringLiteral("Single reasoning"), singleReasoning_);
    routingForm->addRow(QStringLiteral("Light reasoning"), lightReasoning_);
    routingForm->addRow(QStringLiteral("Standard reasoning"), standardReasoning_);
    routingForm->addRow(QStringLiteral("High reasoning"), highReasoning_);
    routingForm->addRow(QStringLiteral("Extra-high reasoning"), extraHighReasoning_);
    routingForm->addRow(QString(), autoEscalation_);
    routingLayout->addLayout(routingForm);
    auto *saveRouting = new QPushButton(QStringLiteral("Save Model Routing"), routingTab);
    connect(saveRouting, &QPushButton::clicked, this, &ConfigWindow::saveModelRouting);
    routingLayout->addWidget(saveRouting);
    routingLayout->addStretch(1);
    tabs->addTab(routingTab, QStringLiteral("Model Routing"));

    auto *providerTab = new QWidget(tabs);
    auto *providerLayout = new QHBoxLayout(providerTab);
    auto *providerForm = new QWidget(providerTab);
    providerForm->setMinimumWidth(340);
    auto *providerFormLayout = new QVBoxLayout(providerForm);
    auto *fields = new QFormLayout;
    providerFamily_ = new QComboBox(providerForm);
    providerPreset_ = new QComboBox(providerForm);
    profileLabel_ = new QLineEdit(QStringLiteral("default"), providerForm);
    apiKey_ = new QLineEdit(providerForm);
    apiKey_->setEchoMode(QLineEdit::Password);
    apiKey_->setPlaceholderText(QStringLiteral("leave blank unless updating"));
    baseUrl_ = new QLineEdit(providerForm);
    customModels_ = new QPlainTextEdit(providerForm);
    customModels_->setPlaceholderText(QStringLiteral("one model id per line"));
    customModels_->setMinimumHeight(82);
    connect(providerFamily_, &QComboBox::currentIndexChanged, this, &ConfigWindow::syncPresetCombo);
    fields->addRow(QStringLiteral("Provider family"), providerFamily_);
    fields->addRow(QStringLiteral("Preset"), providerPreset_);
    fields->addRow(QStringLiteral("Profile label"), profileLabel_);
    fields->addRow(QStringLiteral("API key"), apiKey_);
    fields->addRow(QStringLiteral("Base URL"), baseUrl_);
    fields->addRow(QStringLiteral("Custom models"), customModels_);
    providerFormLayout->addLayout(fields);
    auto *providerButtons = new QHBoxLayout;
    auto *saveProvider = new QPushButton(QStringLiteral("Save Provider"), providerForm);
    auto *testButton = new QPushButton(QStringLiteral("Test Provider"), providerForm);
    connect(saveProvider, &QPushButton::clicked, this, &ConfigWindow::saveProviderSetup);
    connect(testButton, &QPushButton::clicked, this, &ConfigWindow::testProvider);
    providerButtons->addWidget(saveProvider);
    providerButtons->addWidget(testButton);
    providerFormLayout->addLayout(providerButtons);
    providerFormLayout->addStretch(1);
    profileCards_ = new QTextEdit(providerTab);
    profileCards_->setReadOnly(true);
    providerLayout->addWidget(providerForm);
    providerLayout->addWidget(profileCards_, 1);
    tabs->addTab(providerTab, QStringLiteral("Providers"));

    auto *trustTab = new QWidget(tabs);
    auto *trustLayout = new QHBoxLayout(trustTab);
    auto *trustFormWidget = new QWidget(trustTab);
    trustFormWidget->setMinimumWidth(320);
    auto *trustFormLayout = new QVBoxLayout(trustFormWidget);
    auto *trustForm = new QFormLayout;
    trustScope_ = new QComboBox(trustFormWidget);
    trustScope_->addItems({QStringLiteral("publisher"), QStringLiteral("signer"), QStringLiteral("checksum")});
    trustValue_ = new QLineEdit(trustFormWidget);
    trustLevel_ = new QComboBox(trustFormWidget);
    trustLevel_->addItems({QStringLiteral("trusted"), QStringLiteral("neutral"), QStringLiteral("blocked")});
    trustNote_ = new QLineEdit(trustFormWidget);
    trustForm->addRow(QStringLiteral("Scope"), trustScope_);
    trustForm->addRow(QStringLiteral("Value"), trustValue_);
    trustForm->addRow(QStringLiteral("Level"), trustLevel_);
    trustForm->addRow(QStringLiteral("Note"), trustNote_);
    trustFormLayout->addLayout(trustForm);
    auto *trustButtons = new QHBoxLayout;
    auto *saveTrust = new QPushButton(QStringLiteral("Save Policy"), trustFormWidget);
    auto *deleteTrust = new QPushButton(QStringLiteral("Delete Policy"), trustFormWidget);
    connect(saveTrust, &QPushButton::clicked, this, &ConfigWindow::savePluginTrustPolicy);
    connect(deleteTrust, &QPushButton::clicked, this, &ConfigWindow::deletePluginTrustPolicy);
    trustButtons->addWidget(saveTrust);
    trustButtons->addWidget(deleteTrust);
    trustFormLayout->addLayout(trustButtons);
    trustFormLayout->addStretch(1);
    trustCards_ = new QTextEdit(trustTab);
    trustCards_->setReadOnly(true);
    trustLayout->addWidget(trustFormWidget);
    trustLayout->addWidget(trustCards_, 1);
    tabs->addTab(trustTab, QStringLiteral("Plugin Trust"));

    auto *webTrustTab = new QWidget(tabs);
    auto *webTrustLayout = new QHBoxLayout(webTrustTab);
    auto *webTrustFormWidget = new QWidget(webTrustTab);
    webTrustFormWidget->setMinimumWidth(320);
    auto *webTrustFormLayout = new QVBoxLayout(webTrustFormWidget);
    auto *webTrustForm = new QFormLayout;
    webDomain_ = new QLineEdit(webTrustFormWidget);
    webDomain_->setPlaceholderText(QStringLiteral("example.com"));
    webLevel_ = new QComboBox(webTrustFormWidget);
    webLevel_->addItems({QStringLiteral("trusted"), QStringLiteral("gray"), QStringLiteral("blocked"), QStringLiteral("unknown")});
    webNote_ = new QLineEdit(webTrustFormWidget);
    webTrustForm->addRow(QStringLiteral("Domain"), webDomain_);
    webTrustForm->addRow(QStringLiteral("Level"), webLevel_);
    webTrustForm->addRow(QStringLiteral("Note"), webNote_);
    webTrustFormLayout->addLayout(webTrustForm);
    auto *webTrustButtons = new QHBoxLayout;
    auto *saveWebTrust = new QPushButton(QStringLiteral("Save Domain"), webTrustFormWidget);
    auto *deleteWebTrust = new QPushButton(QStringLiteral("Delete Domain"), webTrustFormWidget);
    connect(saveWebTrust, &QPushButton::clicked, this, &ConfigWindow::saveWebTrustPolicy);
    connect(deleteWebTrust, &QPushButton::clicked, this, &ConfigWindow::deleteWebTrustPolicy);
    webTrustButtons->addWidget(saveWebTrust);
    webTrustButtons->addWidget(deleteWebTrust);
    webTrustFormLayout->addLayout(webTrustButtons);
    webTrustFormLayout->addStretch(1);
    webTrustCards_ = new QTextEdit(webTrustTab);
    webTrustCards_->setReadOnly(true);
    webTrustLayout->addWidget(webTrustFormWidget);
    webTrustLayout->addWidget(webTrustCards_, 1);
    tabs->addTab(webTrustTab, QStringLiteral("Web Trust"));

    pathCards_ = new QTextEdit(tabs);
    pathCards_->setReadOnly(true);
    tabs->addTab(pathCards_, QStringLiteral("Paths"));

    raw_ = new JsonViewWidget(tabs);
    tabs->addTab(raw_, QStringLiteral("Raw Diagnostics"));

    pageLayout->addWidget(tabs, 1);
    scroll->setWidget(page);
    root->addWidget(scroll, 1);

    refresh();
}

void ConfigWindow::applyOverviewForTest(const QJsonDocument &document)
{
    applyOverview(document, document.toJson(QJsonDocument::Compact));
}

void ConfigWindow::applyPluginTrustForTest(const QJsonDocument &document)
{
    applyPluginTrust(document, document.toJson(QJsonDocument::Compact));
}

void ConfigWindow::applyWebTrustForTest(const QJsonDocument &document)
{
    applyWebTrust(document, document.toJson(QJsonDocument::Compact));
}

bool ConfigWindow::hasModelRoutingFormForTest() const
{
    return routingMode_ && defaultModel_ && lightModel_ && standardModel_ && highModel_ && autoEscalation_;
}

bool ConfigWindow::hasProviderSetupFormForTest() const
{
    return providerFamily_ && providerPreset_ && profileLabel_ && apiKey_ && baseUrl_ && customModels_;
}

bool ConfigWindow::hasTrustPolicyFormForTest() const
{
    return trustScope_ && trustValue_ && trustLevel_ && trustNote_;
}

bool ConfigWindow::hasWebTrustPolicyFormForTest() const
{
    return webDomain_ && webLevel_ && webNote_;
}

int ConfigWindow::availableModelCountForTest() const
{
    return modelIds_.size();
}

int ConfigWindow::providerFamilyCountForTest() const
{
    return providerCatalog_.size();
}

int ConfigWindow::authProfileCountForTest() const
{
    return authProfiles_.size();
}

int ConfigWindow::pluginTrustEntryCountForTest() const
{
    return pluginTrustEntries_.size();
}

int ConfigWindow::webTrustEntryCountForTest() const
{
    return webTrustEntries_.size();
}

QString ConfigWindow::selectedProviderFamilyForTest() const
{
    return providerFamily_->currentData().toJsonObject().value(QStringLiteral("family_id")).toString();
}

QString ConfigWindow::selectedProviderPresetForTest() const
{
    return providerPreset_->currentData().toJsonObject().value(QStringLiteral("preset_id")).toString();
}

QString ConfigWindow::profileLabelForTest() const
{
    return profileLabel_->text();
}

QString ConfigWindow::selectedDefaultModelForTest() const
{
    return defaultModel_->currentText();
}

QString ConfigWindow::selectedStandardModelForTest() const
{
    return standardModel_->currentText();
}

QJsonDocument ConfigWindow::modelRoutingPayloadForTest() const
{
    return buildModelRoutingPayload();
}

void ConfigWindow::refresh()
{
    if (!client_)
        return;
    status_->setText(QStringLiteral("Refreshing configuration..."));
    client_->get(QStringLiteral("/api/config/overview"), [this](const ApiResponse &response) {
        if (!response.ok) {
            status_->setText(QStringLiteral("Config failed: %1").arg(response.errorString));
            raw_->setError(QStringLiteral("Config failed: HTTP %1 - %2").arg(response.statusCode).arg(response.errorString), response.body);
            return;
        }
        applyOverview(response.json, response.body);
    });
    refreshPluginTrust();
    refreshWebTrust();
}

void ConfigWindow::refreshPluginTrust()
{
    if (!client_)
        return;
    client_->get(QStringLiteral("/api/config/plugin-trust"), [this](const ApiResponse &response) {
        if (response.ok)
            applyPluginTrust(response.json, response.body);
    });
}

void ConfigWindow::refreshWebTrust()
{
    if (!client_)
        return;
    client_->get(QStringLiteral("/api/config/web-trust"), [this](const ApiResponse &response) {
        if (response.ok)
            applyWebTrust(response.json, response.body);
    });
}

void ConfigWindow::applyOverview(const QJsonDocument &document, const QByteArray &body)
{
    lastOverviewBody_ = body;
    overview_ = document.object().value(QStringLiteral("overview")).toObject();
    if (overview_.isEmpty())
        overview_ = document.object();
    providerCatalog_ = overview_.value(QStringLiteral("provider_setup_catalog")).toArray();
    authProfiles_ = overview_.value(QStringLiteral("auth_profiles")).toArray();
    modelIds_.clear();
    for (const QJsonValue &value : overview_.value(QStringLiteral("available_models")).toArray())
        modelIds_ << value.toString();

    populateOverviewCards(overview_);
    populateRoutingForm(overview_);
    populateProviderForm(overview_);
    populateProfileCards(authProfiles_);
    populatePathCards(overview_);
    raw_->setJson(document, body);
    status_->setText(QStringLiteral("Loaded %1 models and %2 profiles").arg(modelIds_.size()).arg(authProfiles_.size()));
}

void ConfigWindow::applyPluginTrust(const QJsonDocument &document, const QByteArray &body)
{
    lastTrustBody_ = body;
    pluginTrustEntries_ = document.object().value(QStringLiteral("entries")).toArray();
    QString html;
    for (const QJsonValue &value : pluginTrustEntries_) {
        const QJsonObject entry = value.toObject();
        const QString title = QStringLiteral("%1 / %2")
            .arg(entry.value(QStringLiteral("scope")).toString(), entry.value(QStringLiteral("level")).toString());
        const QString bodyText = QStringLiteral("<b>%1</b><br><span style='color:#8ea2b4'>source: %2</span><br>%3")
            .arg(escaped(entry.value(QStringLiteral("value")).toString()),
                 escaped(entry.value(QStringLiteral("source")).toString()),
                 escaped(entry.value(QStringLiteral("note")).toString()));
        html += htmlCard(title, bodyText, entry.value(QStringLiteral("level")).toString() == QStringLiteral("blocked") ? QStringLiteral("#ff6b9d") : QStringLiteral("#00d4aa"));
    }
    trustCards_->setHtml(html.isEmpty() ? QStringLiteral("<span style='color:#8ea2b4'>No plugin trust policies.</span>") : html);
}

void ConfigWindow::applyWebTrust(const QJsonDocument &document, const QByteArray &body)
{
    lastWebTrustBody_ = body;
    webTrustEntries_ = document.object().value(QStringLiteral("entries")).toArray();
    QString html;
    for (const QJsonValue &value : webTrustEntries_) {
        const QJsonObject entry = value.toObject();
        const QString policy = entry.value(QStringLiteral("policy")).toString(entry.value(QStringLiteral("learned_level")).toString(QStringLiteral("unknown")));
        const QJsonObject observations = entry.value(QStringLiteral("observations")).toObject();
        const QString bodyText = QStringLiteral("<b>%1</b><br><span style='color:#8ea2b4'>certainty %2 - %3 successes / %4 failures</span>")
            .arg(escaped(entry.value(QStringLiteral("domain")).toString()))
            .arg(entry.value(QStringLiteral("certainty")).toDouble(), 0, 'f', 2)
            .arg(observations.value(QStringLiteral("success_count")).toInt())
            .arg(observations.value(QStringLiteral("failure_count")).toInt());
        const QString color = policy == QStringLiteral("blocked") ? QStringLiteral("#ff6b9d")
            : policy == QStringLiteral("trusted") ? QStringLiteral("#00d4aa")
            : QStringLiteral("#ffaa00");
        html += htmlCard(policy, bodyText, color);
    }
    webTrustCards_->setHtml(html.isEmpty() ? QStringLiteral("<span style='color:#8ea2b4'>No web trust observations.</span>") : html);
}

void ConfigWindow::saveModelRouting()
{
    if (!client_)
        return;
    status_->setText(QStringLiteral("Saving model routing..."));
    client_->post(QStringLiteral("/api/config/model-routing"), buildModelRoutingPayload(), [this](const ApiResponse &response) {
        status_->setText(response.ok ? QStringLiteral("Model routing saved") : QStringLiteral("Model routing failed: %1").arg(response.errorString));
        raw_->setJson(response.json, response.body);
        if (response.ok)
            refresh();
    });
}

void ConfigWindow::saveProviderSetup()
{
    if (!client_)
        return;
    status_->setText(QStringLiteral("Saving provider setup..."));
    client_->post(QStringLiteral("/api/config/provider-setups"), buildProviderSetupPayload(), [this](const ApiResponse &response) {
        status_->setText(response.ok ? QStringLiteral("Provider saved") : QStringLiteral("Provider save failed: %1").arg(response.errorString));
        raw_->setJson(response.json, response.body);
        if (response.ok)
            refresh();
    });
}

void ConfigWindow::testProvider()
{
    if (!client_)
        return;
    const QJsonObject preset = providerPreset_->currentData().toJsonObject();
    const QString providerId = selectedProviderId();
    status_->setText(QStringLiteral("Testing %1...").arg(providerId));
    client_->post(QStringLiteral("/api/config/provider-test"),
                  QJsonDocument(QJsonObject{{QStringLiteral("provider_id"), providerId},
                                            {QStringLiteral("profile_id"), selectedProfileId()},
                                            {QStringLiteral("model_ref"), preset.value(QStringLiteral("default_model")).toString()}}),
                  [this](const ApiResponse &response) {
                      status_->setText(response.ok ? QStringLiteral("Provider test complete") : QStringLiteral("Provider test failed: %1").arg(response.errorString));
                      raw_->setJson(response.json, response.body);
                  });
}

void ConfigWindow::savePluginTrustPolicy()
{
    if (!client_ || trustValue_->text().trimmed().isEmpty())
        return;
    status_->setText(QStringLiteral("Saving trust policy..."));
    client_->post(QStringLiteral("/api/config/plugin-trust/policies"), buildPluginTrustPayload(), [this](const ApiResponse &response) {
        status_->setText(response.ok ? QStringLiteral("Trust policy saved") : QStringLiteral("Trust policy failed: %1").arg(response.errorString));
        raw_->setJson(response.json, response.body);
        if (response.ok)
            refreshPluginTrust();
    });
}

void ConfigWindow::deletePluginTrustPolicy()
{
    if (!client_ || trustValue_->text().trimmed().isEmpty())
        return;
    const QString encoded = QString::fromLatin1(QUrl::toPercentEncoding(trustValue_->text().trimmed(), QByteArray(), "/"));
    const QString path = QStringLiteral("/api/config/plugin-trust/policies/%1/%2")
        .arg(trustScope_->currentText(), encoded);
    status_->setText(QStringLiteral("Deleting trust policy..."));
    client_->deleteResource(path, [this](const ApiResponse &response) {
        status_->setText(response.ok ? QStringLiteral("Trust policy deleted") : QStringLiteral("Trust delete failed: %1").arg(response.errorString));
        raw_->setJson(response.json, response.body);
        if (response.ok)
            refreshPluginTrust();
    });
}

void ConfigWindow::saveWebTrustPolicy()
{
    if (!client_ || webDomain_->text().trimmed().isEmpty())
        return;
    status_->setText(QStringLiteral("Saving web trust policy..."));
    client_->post(QStringLiteral("/api/config/web-trust/policies"), buildWebTrustPayload(), [this](const ApiResponse &response) {
        status_->setText(response.ok ? QStringLiteral("Web trust policy saved") : QStringLiteral("Web trust failed: %1").arg(response.errorString));
        raw_->setJson(response.json, response.body);
        if (response.ok)
            refreshWebTrust();
    });
}

void ConfigWindow::deleteWebTrustPolicy()
{
    if (!client_ || webDomain_->text().trimmed().isEmpty())
        return;
    const QString encoded = QString::fromLatin1(QUrl::toPercentEncoding(webDomain_->text().trimmed(), QByteArray(), "/"));
    status_->setText(QStringLiteral("Deleting web trust policy..."));
    client_->deleteResource(QStringLiteral("/api/config/web-trust/policies/%1").arg(encoded), [this](const ApiResponse &response) {
        status_->setText(response.ok ? QStringLiteral("Web trust policy deleted") : QStringLiteral("Web trust delete failed: %1").arg(response.errorString));
        raw_->setJson(response.json, response.body);
        if (response.ok)
            refreshWebTrust();
    });
}

void ConfigWindow::populateModelCombo(QComboBox *combo, const QStringList &models, const QString &selected)
{
    if (!combo)
        return;
    combo->blockSignals(true);
    combo->clear();
    combo->addItems(models);
    if (!selected.isEmpty() && combo->findText(selected) < 0)
        combo->addItem(selected);
    const int index = combo->findText(selected);
    if (index >= 0)
        combo->setCurrentIndex(index);
    combo->blockSignals(false);
}

void ConfigWindow::populateOverviewCards(const QJsonObject &overview)
{
    const QJsonObject current = overview.value(QStringLiteral("current")).toObject();
    const QJsonObject routing = current.value(QStringLiteral("model_routing")).toObject();
    const QJsonObject health = overview.value(QStringLiteral("credential_health")).toObject();
    cards_[0]->setMetric(QStringLiteral("Mode"), overview.value(QStringLiteral("config_mode")).toString(QStringLiteral("--")), QStringLiteral("config material"), QColor(Theme::blue));
    cards_[1]->setMetric(QStringLiteral("Profiles"), QString::number(health.value(QStringLiteral("profile_count")).toInt()), QStringLiteral("auth profiles"), QColor(Theme::green));
    cards_[2]->setMetric(QStringLiteral("Healthy"), QString::number(health.value(QStringLiteral("healthy_profile_count")).toInt()), QStringLiteral("ready profiles"), QColor(Theme::green));
    cards_[3]->setMetric(QStringLiteral("Models"), QString::number(health.value(QStringLiteral("available_model_count")).toInt(modelIds_.size())), QStringLiteral("chat-capable"), QColor(Theme::amber));
    cards_[4]->setMetric(QStringLiteral("Embedding"), current.value(QStringLiteral("embedding_model_id")).toString(QStringLiteral("--")), QStringLiteral("selected"), QColor(Theme::pink));
    cards_[5]->setMetric(QStringLiteral("Escalation"), boolText(routing.value(QStringLiteral("auto_escalation")).toBool()), routing.value(QStringLiteral("mode")).toString(), QColor(Theme::blue));
}

void ConfigWindow::populateRoutingForm(const QJsonObject &overview)
{
    const QJsonObject current = overview.value(QStringLiteral("current")).toObject();
    const QJsonObject routing = current.value(QStringLiteral("model_routing")).toObject();
    const QJsonObject configured = routing.value(QStringLiteral("configured")).toObject();
    const QStringList models = availableModels();
    populateModelCombo(defaultModel_, models, current.value(QStringLiteral("default_llm_model")).toString());
    populateModelCombo(singleModel_, models, configured.value(QStringLiteral("single_model")).toString());
    populateModelCombo(lightModel_, models, configured.value(QStringLiteral("light_model")).toString());
    populateModelCombo(standardModel_, models, configured.value(QStringLiteral("standard_model")).toString());
    populateModelCombo(highModel_, models, configured.value(QStringLiteral("high_model")).toString());
    populateModelCombo(extraHighModel_, models, configured.value(QStringLiteral("extra_high_model")).toString());
    const QString mode = configured.value(QStringLiteral("mode")).toString(routing.value(QStringLiteral("mode")).toString(QStringLiteral("tiered")));
    const int modeIndex = routingMode_->findText(mode);
    if (modeIndex >= 0)
        routingMode_->setCurrentIndex(modeIndex);
    autoEscalation_->setChecked(configured.value(QStringLiteral("auto_escalation")).toBool(routing.value(QStringLiteral("auto_escalation")).toBool()));
    for (const auto &[combo, key] : {
             std::pair<QComboBox *, QString>{singleReasoning_, QStringLiteral("single_reasoning_effort")},
             std::pair<QComboBox *, QString>{lightReasoning_, QStringLiteral("light_reasoning_effort")},
             std::pair<QComboBox *, QString>{standardReasoning_, QStringLiteral("standard_reasoning_effort")},
             std::pair<QComboBox *, QString>{highReasoning_, QStringLiteral("high_reasoning_effort")},
             std::pair<QComboBox *, QString>{extraHighReasoning_, QStringLiteral("extra_high_reasoning_effort")},
         }) {
        const int index = combo->findText(configured.value(key).toString(QStringLiteral("medium")));
        if (index >= 0)
            combo->setCurrentIndex(index);
    }
}

void ConfigWindow::populateProviderForm(const QJsonObject &overview)
{
    const QString providerId = inferActiveProviderId(overview);
    providerFamily_->blockSignals(true);
    providerFamily_->clear();
    int activeFamilyIndex = -1;
    for (const QJsonValue &value : providerCatalog_) {
        const QJsonObject family = value.toObject();
        bool matchesActiveProvider = family.value(QStringLiteral("family_id")).toString() == providerId;
        for (const QJsonValue &presetValue : family.value(QStringLiteral("presets")).toArray()) {
            if (presetMatchesProvider(presetValue.toObject(), providerId)) {
                matchesActiveProvider = true;
                break;
            }
        }
        providerFamily_->addItem(textValue(family, QStringLiteral("display_name"), family.value(QStringLiteral("family_id")).toString()), family);
        if (matchesActiveProvider && activeFamilyIndex < 0)
            activeFamilyIndex = providerFamily_->count() - 1;
    }
    if (activeFamilyIndex >= 0)
        providerFamily_->setCurrentIndex(activeFamilyIndex);
    providerFamily_->blockSignals(false);
    syncPresetCombo();
    for (int i = 0; i < providerPreset_->count(); ++i) {
        if (presetMatchesProvider(providerPreset_->itemData(i).toJsonObject(), providerId)) {
            providerPreset_->setCurrentIndex(i);
            break;
        }
    }
    profileLabel_->setText(activeProfileLabelForProvider(providerId));
    baseUrl_->setText(activeBaseUrlForProvider(providerId));
}

void ConfigWindow::populateProfileCards(const QJsonArray &profiles)
{
    QString html;
    for (const QJsonValue &value : profiles) {
        const QJsonObject profile = value.toObject();
        const bool expired = profile.value(QStringLiteral("expired")).toBool();
        const QString body = QStringLiteral("<b>%1</b><br><span style='color:#8ea2b4'>%2 / %3</span>")
            .arg(escaped(profile.value(QStringLiteral("profile_id")).toString()),
                 escaped(profile.value(QStringLiteral("provider")).toString()),
                 escaped(profile.value(QStringLiteral("type")).toString()));
        html += htmlCard(expired ? QStringLiteral("Expired") : QStringLiteral("Ready"), body, expired ? QStringLiteral("#ffaa00") : QStringLiteral("#00d4aa"));
    }
    profileCards_->setHtml(html.isEmpty() ? QStringLiteral("<span style='color:#8ea2b4'>No auth profiles.</span>") : html);
}

void ConfigWindow::populatePathCards(const QJsonObject &overview)
{
    QString html;
    const QJsonObject status = overview.value(QStringLiteral("path_status")).toObject();
    for (auto it = status.begin(); it != status.end(); ++it) {
        const QJsonObject path = it.value().toObject();
        const bool exists = path.value(QStringLiteral("exists")).toBool();
        const QString body = QStringLiteral("<b>%1</b><br><span style='color:#8ea2b4'>%2</span>")
            .arg(escaped(path.value(QStringLiteral("path")).toString(QStringLiteral("(not configured)"))),
                 escaped(path.value(QStringLiteral("kind")).toString(QStringLiteral("missing"))));
        html += htmlCard(it.key(), body, exists ? QStringLiteral("#00d4aa") : QStringLiteral("#8ea2b4"));
    }
    pathCards_->setHtml(html.isEmpty() ? QStringLiteral("<span style='color:#8ea2b4'>No path status.</span>") : html);
}

void ConfigWindow::syncPresetCombo()
{
    if (!providerPreset_)
        return;
    providerPreset_->clear();
    const QJsonObject family = providerFamily_->currentData().toJsonObject();
    for (const QJsonValue &value : family.value(QStringLiteral("presets")).toArray()) {
        const QJsonObject preset = value.toObject();
        providerPreset_->addItem(textValue(preset, QStringLiteral("label"), preset.value(QStringLiteral("preset_id")).toString()), preset);
    }
}

QString ConfigWindow::inferActiveProviderId(const QJsonObject &overview) const
{
    const QJsonObject current = overview.value(QStringLiteral("current")).toObject();
    const QJsonObject routing = current.value(QStringLiteral("model_routing")).toObject();
    const QJsonObject configured = routing.value(QStringLiteral("configured")).toObject();
    const QStringList candidates{
        current.value(QStringLiteral("default_llm_model")).toString(),
        configured.value(QStringLiteral("standard_model")).toString(),
        configured.value(QStringLiteral("single_model")).toString(),
        configured.value(QStringLiteral("light_model")).toString(),
        configured.value(QStringLiteral("high_model")).toString(),
    };
    for (const QString &modelId : candidates) {
        const QString providerId = providerFromModelId(modelId);
        if (!providerId.isEmpty())
            return providerId;
    }
    for (const QJsonValue &value : authProfiles_) {
        const QJsonObject profile = value.toObject();
        if (!profile.value(QStringLiteral("expired")).toBool()) {
            const QString providerId = profile.value(QStringLiteral("provider")).toString();
            if (!providerId.isEmpty())
                return providerId;
        }
    }
    return QString();
}

QString ConfigWindow::activeProfileLabelForProvider(const QString &providerId) const
{
    for (const QJsonValue &value : authProfiles_) {
        const QJsonObject profile = value.toObject();
        if (profile.value(QStringLiteral("provider")).toString() != providerId)
            continue;
        const QString profileId = profile.value(QStringLiteral("profile_id")).toString();
        const QString label = profileLabelFromId(profileId, providerId);
        if (!label.isEmpty())
            return label;
    }
    return QStringLiteral("default");
}

QString ConfigWindow::activeBaseUrlForProvider(const QString &providerId) const
{
    for (const QJsonValue &value : authProfiles_) {
        const QJsonObject profile = value.toObject();
        if (profile.value(QStringLiteral("provider")).toString() == providerId)
            return profile.value(QStringLiteral("base_url")).toString();
    }
    return QString();
}

QString ConfigWindow::selectedProviderId() const
{
    const QJsonObject preset = providerPreset_->currentData().toJsonObject();
    const QString presetProvider = preset.value(QStringLiteral("provider_id")).toString();
    if (!presetProvider.isEmpty())
        return presetProvider;
    const QString modelProvider = providerFromModelId(preset.value(QStringLiteral("default_model")).toString());
    if (!modelProvider.isEmpty())
        return modelProvider;
    return providerFamily_->currentData().toJsonObject().value(QStringLiteral("family_id")).toString();
}

QString ConfigWindow::selectedProfileId() const
{
    const QString providerId = selectedProviderId();
    const QString label = profileLabel_->text().trimmed().isEmpty() ? QStringLiteral("default") : profileLabel_->text().trimmed();
    if (label.contains(QLatin1Char(':')))
        return label;
    return providerId.isEmpty() ? label : QStringLiteral("%1:%2").arg(providerId, label);
}

QJsonDocument ConfigWindow::buildModelRoutingPayload() const
{
    const QJsonObject routing{
        {QStringLiteral("mode"), routingMode_->currentText()},
        {QStringLiteral("single_model"), singleModel_->currentText()},
        {QStringLiteral("light_model"), lightModel_->currentText()},
        {QStringLiteral("standard_model"), standardModel_->currentText()},
        {QStringLiteral("high_model"), highModel_->currentText()},
        {QStringLiteral("extra_high_model"), extraHighModel_->currentText()},
        {QStringLiteral("single_reasoning_effort"), singleReasoning_->currentText()},
        {QStringLiteral("light_reasoning_effort"), lightReasoning_->currentText()},
        {QStringLiteral("standard_reasoning_effort"), standardReasoning_->currentText()},
        {QStringLiteral("high_reasoning_effort"), highReasoning_->currentText()},
        {QStringLiteral("extra_high_reasoning_effort"), extraHighReasoning_->currentText()},
        {QStringLiteral("auto_escalation"), autoEscalation_->isChecked()},
    };
    return QJsonDocument(QJsonObject{
        {QStringLiteral("default_llm_model"), defaultModel_->currentText()},
        {QStringLiteral("model_routing"), routing},
    });
}

QJsonDocument ConfigWindow::buildProviderSetupPayload() const
{
    const QJsonObject family = providerFamily_->currentData().toJsonObject();
    const QJsonObject preset = providerPreset_->currentData().toJsonObject();
    QJsonArray modelArray;
    for (const QString &line : customModels_->toPlainText().split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const QString model = line.trimmed();
        if (!model.isEmpty())
            modelArray.append(model);
    }
    QJsonObject payload{
        {QStringLiteral("family_id"), family.value(QStringLiteral("family_id")).toString()},
        {QStringLiteral("preset_id"), preset.value(QStringLiteral("preset_id")).toString()},
        {QStringLiteral("profile_label"), profileLabel_->text().trimmed().isEmpty() ? QStringLiteral("default") : profileLabel_->text().trimmed()},
        {QStringLiteral("base_url"), baseUrl_->text().trimmed()},
        {QStringLiteral("custom_model_ids"), modelArray},
    };
    if (!apiKey_->text().isEmpty())
        payload.insert(QStringLiteral("api_key"), apiKey_->text());
    return QJsonDocument(payload);
}

QJsonDocument ConfigWindow::buildPluginTrustPayload() const
{
    return QJsonDocument(QJsonObject{
        {QStringLiteral("scope"), trustScope_->currentText()},
        {QStringLiteral("value"), trustValue_->text().trimmed()},
        {QStringLiteral("level"), trustLevel_->currentText()},
        {QStringLiteral("note"), trustNote_->text().trimmed()},
        {QStringLiteral("source"), QStringLiteral("native-qt6")},
        {QStringLiteral("metadata"), QJsonObject{{QStringLiteral("surface"), QStringLiteral("opencas-manager")}}},
    });
}

QJsonDocument ConfigWindow::buildWebTrustPayload() const
{
    return QJsonDocument(QJsonObject{
        {QStringLiteral("domain"), webDomain_->text().trimmed()},
        {QStringLiteral("level"), webLevel_->currentText()},
        {QStringLiteral("note"), webNote_->text().trimmed()},
        {QStringLiteral("source"), QStringLiteral("native-qt6")},
    });
}

QString ConfigWindow::htmlCard(const QString &title, const QString &body, const QString &accent) const
{
    return QStringLiteral("<div style='margin:8px 0;padding:10px;border:1px solid #2b455e;border-left:6px solid %1;border-radius:6px;'>"
                          "<b style='color:%1'>%2</b><br>%3</div>")
        .arg(accent, escaped(title), body);
}

QStringList ConfigWindow::availableModels() const
{
    return modelIds_.isEmpty() ? QStringList{QStringLiteral("kimi-coding/k2p5")} : modelIds_;
}
