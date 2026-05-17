#pragma once

#include <QJsonObject>
#include <QVector>
#include <QWidget>

class QTimer;

class SomaticGaugeWidget : public QWidget {
    Q_OBJECT
public:
    explicit SomaticGaugeWidget(QWidget *parent = nullptr);

    void setData(const QJsonObject &somatic);
    double gaugeValueForTest(const QString &key) const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    struct Gauge {
        QString key;
        QString label;
        double value = 0.0;
        double displayed = 0.0;
        double min = 0.0;
        double max = 1.0;
        bool highIsGood = true;
    };

    void animateTick();

    QVector<Gauge> gauges_;
    QTimer *animTimer_ = nullptr;
};
