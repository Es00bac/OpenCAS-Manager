#pragma once

#include "EndpointManifest.h"

#include <QJsonDocument>
#include <QWidget>

class ApiClient;
class QLabel;
class QPushButton;
class QTextEdit;
class QTimer;

class VisualSuiteWindow : public QWidget {
    Q_OBJECT
public:
    explicit VisualSuiteWindow(const SuiteAppSpec &spec, ApiClient *client, QWidget *parent = nullptr);

    void applyEndpointForTest(const QString &endpointId, const QJsonDocument &document);
    int endpointCountForTest() const;
    int metricCardCountForTest() const;
    int visualCardCountForTest() const;
    int radarAxisCountForTest(const QString &endpointId) const;
    double radarValueForTest(const QString &endpointId, const QString &label) const;
    QString inspectorTextForTest(const QString &endpointId) const;
    bool usesRawJsonAsPrimaryUiForTest() const;

public slots:
    void refreshAll();

private:
    struct EndpointView {
        EndpointSpec spec;
        QLabel *status = nullptr;
        QTextEdit *inspector = nullptr;
        QPushButton *action = nullptr;
        QTimer *timer = nullptr;
        bool inFlight = false;
    };

    QWidget *buildEndpointPanel(const EndpointSpec &endpoint, int index);
    void executeEndpoint(int index);
    void applyEndpointPayload(int index, const QJsonDocument &document, const QByteArray &body = QByteArray());
    void updateStructuredInspector(EndpointView &view, const QJsonObject &root);
    QJsonArray firstVisualArray(const QJsonObject &root) const;
    QString htmlForInspector(const QJsonObject &root) const;
    QString htmlForObjectRow(const QJsonObject &object, int index) const;
    QString displayValue(const QJsonValue &value) const;
    QString compactNumber(double value) const;
    int endpointIndex(const QString &endpointId) const;

    SuiteAppSpec spec_;
    ApiClient *client_ = nullptr;
    QLabel *summary_ = nullptr;
    QVector<EndpointView> endpoints_;
};
