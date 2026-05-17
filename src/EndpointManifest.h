#pragma once

#include <QSize>
#include <QString>
#include <QStringList>
#include <QVector>

struct EndpointSpec {
    QString id;
    QString title;
    QString method;
    QString path;
    int pollSeconds = 0;
    bool primary = false;
    QString description;
};

struct SuiteAppSpec {
    QString id;
    QString title;
    QString group;
    QString summary;
    QSize defaultSize = QSize(720, 520);
    QVector<EndpointSpec> endpoints;
    bool chatWindow = false;
    bool endpointExplorer = false;
};

const QVector<SuiteAppSpec> &suiteManifest();
QStringList manifestIds();
const SuiteAppSpec *findSuiteApp(const QString &id);
QVector<EndpointSpec> allManifestEndpoints();

