#pragma once

#include <QWidget>

class ApiClient;
class QComboBox;
class QLineEdit;
class QPlainTextEdit;
class JsonViewWidget;

class EndpointExplorerWindow : public QWidget {
    Q_OBJECT
public:
    explicit EndpointExplorerWindow(ApiClient *client, QWidget *parent = nullptr);

private:
    void sendRequest();

    ApiClient *client_ = nullptr;
    QComboBox *method_ = nullptr;
    QComboBox *path_ = nullptr;
    QPlainTextEdit *body_ = nullptr;
    JsonViewWidget *response_ = nullptr;
};

