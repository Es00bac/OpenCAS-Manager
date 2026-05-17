#pragma once

#include <QHash>
#include <QJsonObject>
#include <QPointF>
#include <QVector>
#include <QWidget>

class QTimer;

class SystemHealthWidget : public QWidget {
    Q_OBJECT
public:
    explicit SystemHealthWidget(QWidget *parent = nullptr);

    void setHealth(const QJsonObject &health);
    void setRuntimeStatus(const QJsonObject &status);
    QString subsystemStatusForTest(const QString &name) const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    struct Subsystem {
        QString name;
        QString status; // healthy, degraded, error, offline
        QPointF position;
        double pulsePhase = 0.0;
    };

    struct Flow {
        QString source;
        QString target;
        double strength = 0.0;
        bool active = false;
    };

    void animateTick();
    void setSubsystemStatus(const QString &name, const QString &status);

    QVector<Subsystem> subsystems_;
    QVector<Flow> flows_;
    QHash<QString, int> subsystemIndex_;
    QTimer *animTimer_ = nullptr;
    double animPhase_ = 0.0;
};
