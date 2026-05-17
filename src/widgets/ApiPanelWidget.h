#pragma once

#include "EndpointManifest.h"

#include <QWidget>

class ApiClient;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QTimer;
class JsonViewWidget;

class ApiPanelWidget : public QWidget {
    Q_OBJECT
public:
    explicit ApiPanelWidget(const SuiteAppSpec &spec, ApiClient *client, QWidget *parent = nullptr);

public slots:
    void refreshAll();

private:
    struct EndpointCard {
        EndpointSpec spec;
        QLabel *status = nullptr;
        QPlainTextEdit *bodyEditor = nullptr;
        JsonViewWidget *view = nullptr;
        QPushButton *actionButton = nullptr;
        QTimer *timer = nullptr;
        bool inFlight = false;
    };

    QWidget *buildEndpointCard(const EndpointSpec &endpoint, int index);
    void executeEndpoint(int index);
    QJsonDocument bodyForCard(const EndpointCard &card) const;

    SuiteAppSpec spec_;
    ApiClient *client_ = nullptr;
    QVector<EndpointCard> cards_;
};
