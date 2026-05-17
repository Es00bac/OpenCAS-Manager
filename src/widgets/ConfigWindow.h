#pragma once

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QWidget>

class ApiClient;
class JsonViewWidget;
class MetricCardWidget;
class QLabel;
class QCheckBox;
class QComboBox;
class QLineEdit;
class QPlainTextEdit;
class QTextEdit;

class ConfigWindow : public QWidget {
    Q_OBJECT
public:
    explicit ConfigWindow(ApiClient *client, QWidget *parent = nullptr);

    void applyOverviewForTest(const QJsonDocument &document);
    void applyPluginTrustForTest(const QJsonDocument &document);
    void applyWebTrustForTest(const QJsonDocument &document);
    bool hasModelRoutingFormForTest() const;
    bool hasProviderSetupFormForTest() const;
    bool hasTrustPolicyFormForTest() const;
    bool hasWebTrustPolicyFormForTest() const;
    int availableModelCountForTest() const;
    int providerFamilyCountForTest() const;
    int authProfileCountForTest() const;
    int pluginTrustEntryCountForTest() const;
    int webTrustEntryCountForTest() const;
    QString selectedProviderFamilyForTest() const;
    QString selectedProviderPresetForTest() const;
    QString profileLabelForTest() const;
    QString selectedDefaultModelForTest() const;
    QString selectedStandardModelForTest() const;
    QJsonDocument modelRoutingPayloadForTest() const;

private:
    void refresh();
    void refreshPluginTrust();
    void refreshWebTrust();
    void applyOverview(const QJsonDocument &document, const QByteArray &body);
    void applyPluginTrust(const QJsonDocument &document, const QByteArray &body);
    void applyWebTrust(const QJsonDocument &document, const QByteArray &body);
    void saveModelRouting();
    void saveProviderSetup();
    void testProvider();
    void savePluginTrustPolicy();
    void deletePluginTrustPolicy();
    void saveWebTrustPolicy();
    void deleteWebTrustPolicy();
    void populateModelCombo(QComboBox *combo, const QStringList &models, const QString &selected);
    void populateOverviewCards(const QJsonObject &overview);
    void populateRoutingForm(const QJsonObject &overview);
    void populateProviderForm(const QJsonObject &overview);
    void populateProfileCards(const QJsonArray &profiles);
    void populatePathCards(const QJsonObject &overview);
    void syncPresetCombo();
    QString inferActiveProviderId(const QJsonObject &overview) const;
    QString activeProfileLabelForProvider(const QString &providerId) const;
    QString activeBaseUrlForProvider(const QString &providerId) const;
    QString selectedProviderId() const;
    QString selectedProfileId() const;
    QJsonDocument buildModelRoutingPayload() const;
    QJsonDocument buildProviderSetupPayload() const;
    QJsonDocument buildPluginTrustPayload() const;
    QJsonDocument buildWebTrustPayload() const;
    QString htmlCard(const QString &title, const QString &body, const QString &accent) const;
    QStringList availableModels() const;

    ApiClient *client_ = nullptr;
    QLabel *status_ = nullptr;
    QVector<MetricCardWidget *> cards_;

    QComboBox *routingMode_ = nullptr;
    QCheckBox *autoEscalation_ = nullptr;
    QComboBox *defaultModel_ = nullptr;
    QComboBox *singleModel_ = nullptr;
    QComboBox *lightModel_ = nullptr;
    QComboBox *standardModel_ = nullptr;
    QComboBox *highModel_ = nullptr;
    QComboBox *extraHighModel_ = nullptr;
    QComboBox *singleReasoning_ = nullptr;
    QComboBox *lightReasoning_ = nullptr;
    QComboBox *standardReasoning_ = nullptr;
    QComboBox *highReasoning_ = nullptr;
    QComboBox *extraHighReasoning_ = nullptr;

    QComboBox *providerFamily_ = nullptr;
    QComboBox *providerPreset_ = nullptr;
    QLineEdit *profileLabel_ = nullptr;
    QLineEdit *apiKey_ = nullptr;
    QLineEdit *baseUrl_ = nullptr;
    QPlainTextEdit *customModels_ = nullptr;
    QTextEdit *profileCards_ = nullptr;

    QComboBox *trustScope_ = nullptr;
    QLineEdit *trustValue_ = nullptr;
    QComboBox *trustLevel_ = nullptr;
    QLineEdit *trustNote_ = nullptr;
    QTextEdit *trustCards_ = nullptr;
    QLineEdit *webDomain_ = nullptr;
    QComboBox *webLevel_ = nullptr;
    QLineEdit *webNote_ = nullptr;
    QTextEdit *webTrustCards_ = nullptr;
    QTextEdit *pathCards_ = nullptr;
    JsonViewWidget *raw_ = nullptr;

    QJsonObject overview_;
    QJsonArray providerCatalog_;
    QJsonArray authProfiles_;
    QJsonArray pluginTrustEntries_;
    QJsonArray webTrustEntries_;
    QStringList modelIds_;
    QByteArray lastOverviewBody_;
    QByteArray lastTrustBody_;
    QByteArray lastWebTrustBody_;
};
