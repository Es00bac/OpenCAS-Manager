#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QJsonDocument>
#include <QMap>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QUrl>
#include <QVector>

#include <functional>

struct ApiResponse {
    bool ok = false;
    int statusCode = 0;
    QNetworkReply::NetworkError networkError = QNetworkReply::NoError;
    QString errorString;
    QByteArray body;
    QJsonDocument json;
};

class ApiClient : public QObject {
    Q_OBJECT
public:
    using ResponseHandler = std::function<void(const ApiResponse &)>;

    explicit ApiClient(QObject *parent = nullptr);

    QUrl baseUrl() const;
    void setBaseUrl(const QUrl &url);
    QUrl buildUrl(const QString &path) const;

    QNetworkReply *request(const QString &method,
                           const QString &path,
                           const QJsonDocument &body,
                           ResponseHandler handler);
    QNetworkReply *get(const QString &path, ResponseHandler handler);
    QNetworkReply *post(const QString &path, const QJsonDocument &body, ResponseHandler handler);
    QNetworkReply *postMultipartFile(const QString &path,
                                     const QString &fieldName,
                                     const QString &filePath,
                                     const QMap<QString, QString> &fields,
                                     ResponseHandler handler);
    QNetworkReply *patch(const QString &path, const QJsonDocument &body, ResponseHandler handler);
    QNetworkReply *deleteResource(const QString &path, ResponseHandler handler);

signals:
    void baseUrlChanged(const QUrl &url);

private:
    struct CachedGetResponse {
        ApiResponse response;
        qint64 expiresAtMs = 0;
    };

    QString cacheKeyForGet(const QString &path) const;
    int cacheTtlMsForGet(const QString &path) const;

    QNetworkAccessManager manager_;
    QUrl baseUrl_;
    QHash<QString, CachedGetResponse> getCache_;
    QHash<QString, QVector<ResponseHandler>> pendingGetHandlers_;
};
