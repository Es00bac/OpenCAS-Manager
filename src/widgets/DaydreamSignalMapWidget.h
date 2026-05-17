#pragma once

#include <QJsonObject>
#include <QVector>
#include <QWidget>

class QTimer;

class DaydreamSignalMapWidget : public QWidget {
    Q_OBJECT
public:
    explicit DaydreamSignalMapWidget(QWidget *parent = nullptr);

    void setData(const QJsonObject &signalsData);
    void setSummary(const QJsonObject &summary);
    int signalCountForTest() const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    struct Signal {
        QString type;
        double strength = 0.0;
        double angle = 0.0;
        double radius = 0.0;
        double age = 0.0;
        QString label;
    };

    void animateTick();

    QVector<Signal> signals_;
    QTimer *animTimer_ = nullptr;
    double animPhase_ = 0.0;
};
