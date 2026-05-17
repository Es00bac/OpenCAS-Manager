#include "ApiClient.h"

#include <QFile>
#include <QFileInfo>
#include <QHttpMultiPart>
#include <QJsonParseError>
#include <QNetworkRequest>
#include <QTimer>

namespace {

constexpr int kDefaultRequestTimeoutMs = 30000;
constexpr int kPollingRequestTimeoutMs = 8000;
constexpr int kChatSendTimeoutMs = 900000;
constexpr int kUploadTimeoutMs = 180000;

QUrl normalizeBaseUrl(QUrl url)
{
    if (!url.isValid() || url.scheme().isEmpty() || url.host().isEmpty())
        url = QUrl(QStringLiteral("http://127.0.0.1:8080"));
    url.setPath(QString());
    url.setQuery(QString());
    url.setFragment(QString());
    return url;
}

int timeoutForRequest(const QByteArray &verb, const QString &path)
{
    const QString normalizedPath = path.toLower();
    if (normalizedPath.contains(QStringLiteral("/api/chat/send")) ||
        normalizedPath.contains(QStringLiteral("/api/chat/voice/transcribe")))
        return kChatSendTimeoutMs;
    if (normalizedPath.contains(QStringLiteral("/api/chat/upload")))
        return kUploadTimeoutMs;
    if (verb == "GET" &&
        (normalizedPath.contains(QStringLiteral("/api/memory/activity")) ||
         normalizedPath.contains(QStringLiteral("/api/memory/cognitive-flow")) ||
         normalizedPath.contains(QStringLiteral("/api/telemetry/events")) ||
         normalizedPath.contains(QStringLiteral("/api/daydream/")) ||
         normalizedPath.contains(QStringLiteral("/api/chat/voice/status")) ||
         normalizedPath.contains(QStringLiteral("/api/monitor")) ||
         normalizedPath.contains(QStringLiteral("/health"))))
        return kPollingRequestTimeoutMs;
    return kDefaultRequestTimeoutMs;
}

} // namespace

ApiClient::ApiClient(QObject *parent)
    : QObject(parent), baseUrl_(QStringLiteral("http://127.0.0.1:8080"))
{
}

QUrl ApiClient::baseUrl() const
{
    return baseUrl_;
}

void ApiClient::setBaseUrl(const QUrl &url)
{
    const QUrl normalized = normalizeBaseUrl(url);
    if (normalized == baseUrl_)
        return;
    baseUrl_ = normalized;
    getCache_.clear();
    pendingGetHandlers_.clear();
    emit baseUrlChanged(baseUrl_);
}

QUrl ApiClient::buildUrl(const QString &path) const
{
    QString normalizedPath = path.trimmed();
    if (normalizedPath.isEmpty())
        normalizedPath = QStringLiteral("/");
    if (!normalizedPath.startsWith(QLatin1Char('/')))
        normalizedPath.prepend(QLatin1Char('/'));

    QUrl url = baseUrl_;
    const int queryIndex = normalizedPath.indexOf(QLatin1Char('?'));
    if (queryIndex >= 0) {
        url.setPath(normalizedPath.left(queryIndex));
        url.setQuery(normalizedPath.mid(queryIndex + 1));
    } else {
        url.setPath(normalizedPath);
        url.setQuery(QString());
    }
    return url;
}

QString ApiClient::cacheKeyForGet(const QString &path) const
{
    return buildUrl(path).toString(QUrl::FullyEncoded);
}

int ApiClient::cacheTtlMsForGet(const QString &path) const
{
    const QString normalizedPath = path.toLower();
    if (normalizedPath.contains(QStringLiteral("/api/monitor/health")))
        return 10000;
    if (normalizedPath.contains(QStringLiteral("/api/memory/landscape")) ||
        normalizedPath.contains(QStringLiteral("/api/memory/embedding-projection")))
        return 5000;
    if (normalizedPath.contains(QStringLiteral("/api/monitor/runtime")) ||
        normalizedPath.contains(QStringLiteral("/api/memory/stats")) ||
        normalizedPath.contains(QStringLiteral("/api/schedule/agenda")) ||
        normalizedPath.contains(QStringLiteral("/api/usage/overview")))
        return 3000;
    if (normalizedPath.contains(QStringLiteral("/api/identity/")) ||
        normalizedPath.contains(QStringLiteral("/api/memory/activity")) ||
        normalizedPath.contains(QStringLiteral("/api/memory/cognitive-flow")) ||
        normalizedPath.contains(QStringLiteral("/api/telemetry/events")) ||
        normalizedPath.contains(QStringLiteral("/api/monitor/events")) ||
        normalizedPath.contains(QStringLiteral("/api/daydream/")))
        return 2500;
    return 1500;
}

QNetworkReply *ApiClient::request(const QString &method,
                                  const QString &path,
                                  const QJsonDocument &body,
                                  ResponseHandler handler)
{
    const QByteArray verb = method.toUpper().toUtf8();
    const bool cacheableGet = verb == "GET" && body.isNull();
    QString getKey;
    int getCacheTtlMs = 0;
    ResponseHandler directHandler;
    if (cacheableGet) {
        getKey = cacheKeyForGet(path);
        getCacheTtlMs = cacheTtlMsForGet(path);
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto cached = getCache_.constFind(getKey);
        if (cached != getCache_.constEnd() && cached->expiresAtMs > now) {
            const ApiResponse cachedResponse = cached->response;
            QTimer::singleShot(0, this, [handler = std::move(handler), cachedResponse]() mutable {
                if (handler)
                    handler(cachedResponse);
            });
            return nullptr;
        }
        auto pending = pendingGetHandlers_.find(getKey);
        if (pending != pendingGetHandlers_.end()) {
            pending->append(std::move(handler));
            return nullptr;
        }
        QVector<ResponseHandler> handlers;
        handlers.append(std::move(handler));
        pendingGetHandlers_.insert(getKey, std::move(handlers));
    } else {
        directHandler = std::move(handler);
    }

    QNetworkRequest request(buildUrl(path));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setRawHeader("Accept", "application/json");

    request.setTransferTimeout(timeoutForRequest(verb, path));
    QByteArray payload;
    if (!body.isNull())
        payload = body.toJson(QJsonDocument::Compact);

    QNetworkReply *reply = nullptr;
    if (verb == "GET")
        reply = manager_.get(request);
    else if (verb == "POST")
        reply = manager_.post(request, payload);
    else if (verb == "PATCH")
        reply = manager_.sendCustomRequest(request, "PATCH", payload);
    else if (verb == "DELETE")
        reply = manager_.deleteResource(request);
    else
        reply = manager_.sendCustomRequest(request, verb, payload);

    QObject::connect(reply, &QNetworkReply::finished, this, [this,
                                                              reply,
                                                              directHandler = std::move(directHandler),
                                                              cacheableGet,
                                                              getKey,
                                                              getCacheTtlMs]() mutable {
        ApiResponse response;
        response.statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        response.networkError = reply->error();
        response.errorString = reply->errorString();
        response.body = reply->readAll();
        response.ok = response.networkError == QNetworkReply::NoError &&
                      response.statusCode >= 200 &&
                      response.statusCode < 300;

        QJsonParseError parseError;
        response.json = QJsonDocument::fromJson(response.body, &parseError);
        if (parseError.error != QJsonParseError::NoError && response.errorString.isEmpty())
            response.errorString = parseError.errorString();

        if (cacheableGet) {
            if (response.ok && getCacheTtlMs > 0) {
                getCache_.insert(getKey, CachedGetResponse{
                                             response,
                                             QDateTime::currentMSecsSinceEpoch() + getCacheTtlMs,
                                         });
            } else {
                getCache_.remove(getKey);
            }
            const QVector<ResponseHandler> handlers = pendingGetHandlers_.take(getKey);
            for (const ResponseHandler &pendingHandler : handlers) {
                if (pendingHandler)
                    pendingHandler(response);
            }
        } else if (directHandler) {
            directHandler(response);
        }
        reply->deleteLater();
    });

    return reply;
}

QNetworkReply *ApiClient::get(const QString &path, ResponseHandler handler)
{
    return request(QStringLiteral("GET"), path, QJsonDocument(), std::move(handler));
}

QNetworkReply *ApiClient::post(const QString &path, const QJsonDocument &body, ResponseHandler handler)
{
    return request(QStringLiteral("POST"), path, body, std::move(handler));
}

QNetworkReply *ApiClient::postMultipartFile(const QString &path,
                                            const QString &fieldName,
                                            const QString &filePath,
                                            const QMap<QString, QString> &fields,
                                            ResponseHandler handler)
{
    auto *file = new QFile(filePath, this);
    if (!file->open(QIODevice::ReadOnly)) {
        const QString error = QStringLiteral("Unable to open upload file: %1").arg(filePath);
        file->deleteLater();
        QTimer::singleShot(0, this, [handler = std::move(handler), error]() {
            ApiResponse response;
            response.errorString = error;
            if (handler)
                handler(response);
        });
        return nullptr;
    }

    auto *multiPart = new QHttpMultiPart(QHttpMultiPart::FormDataType);
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
        QHttpPart part;
        part.setHeader(QNetworkRequest::ContentDispositionHeader,
                       QStringLiteral("form-data; name=\"%1\"").arg(it.key()));
        part.setBody(it.value().toUtf8());
        multiPart->append(part);
    }

    QHttpPart filePart;
    const QString safeName = QFileInfo(filePath).fileName();
    filePart.setHeader(QNetworkRequest::ContentDispositionHeader,
                       QStringLiteral("form-data; name=\"%1\"; filename=\"%2\"").arg(fieldName, safeName));
    filePart.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/octet-stream"));
    filePart.setBodyDevice(file);
    file->setParent(multiPart);
    multiPart->append(filePart);

    QNetworkRequest request(buildUrl(path));
    request.setRawHeader("Accept", "application/json");
    request.setTransferTimeout(timeoutForRequest("POST", path));
    QNetworkReply *reply = manager_.post(request, multiPart);
    multiPart->setParent(reply);

    QObject::connect(reply, &QNetworkReply::finished, this, [reply, handler = std::move(handler)]() {
        ApiResponse response;
        response.statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        response.networkError = reply->error();
        response.errorString = reply->errorString();
        response.body = reply->readAll();
        response.ok = response.networkError == QNetworkReply::NoError &&
                      response.statusCode >= 200 &&
                      response.statusCode < 300;

        QJsonParseError parseError;
        response.json = QJsonDocument::fromJson(response.body, &parseError);
        if (parseError.error != QJsonParseError::NoError && response.errorString.isEmpty())
            response.errorString = parseError.errorString();

        if (handler)
            handler(response);
        reply->deleteLater();
    });

    return reply;
}

QNetworkReply *ApiClient::patch(const QString &path, const QJsonDocument &body, ResponseHandler handler)
{
    return request(QStringLiteral("PATCH"), path, body, std::move(handler));
}

QNetworkReply *ApiClient::deleteResource(const QString &path, ResponseHandler handler)
{
    return request(QStringLiteral("DELETE"), path, QJsonDocument(), std::move(handler));
}
