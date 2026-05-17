#pragma once

#include <QJsonDocument>
#include <QWidget>

class ApiClient;
class JsonViewWidget;
class QLabel;
class QTableWidget;

class HealthWindow : public QWidget {
    Q_OBJECT
public:
    explicit HealthWindow(ApiClient *client, QWidget *parent = nullptr);

    void applyHealthForTest(const QJsonDocument &document);
    int checkRowCountForTest() const;
    QString overallStatusForTest() const;
    int statusSegmentCountForTest() const;
    QString actionSummaryForTest() const;

private:
    void refresh();
    void refreshHistory();
    void applyHealth(const QJsonDocument &document, const QByteArray &body);
    void setSummary(const QJsonObject &object);
    void addCheckRow(int row, const QJsonObject &check);
    QColor statusColor(const QString &status) const;

    ApiClient *client_ = nullptr;
    QLabel *overall_ = nullptr;
    QLabel *counts_ = nullptr;
    QLabel *actionSummary_ = nullptr;
    QTableWidget *checks_ = nullptr;
    JsonViewWidget *details_ = nullptr;
    JsonViewWidget *history_ = nullptr;
    QString overallStatus_;
};
