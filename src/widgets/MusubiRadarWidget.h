#pragma once

#include <QJsonObject>
#include <QPointF>
#include <QWidget>

class QTimer;

class MusubiRadarWidget : public QWidget {
    Q_OBJECT
public:
    explicit MusubiRadarWidget(QWidget *parent = nullptr);

    void setData(const QJsonObject &musubi);
    double axisValueForTest(const QString &key) const;
    double compositeScoreForTest() const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    struct Axis {
        QString key;
        QString label;
        double current = 0.0;
        double previous = 0.0;
        double displayed = 0.0;
    };

    void animateTick();

    QVector<Axis> axes_;
    double compositeScore_ = 0.0;
    QTimer *animTimer_ = nullptr;
    double animPhase_ = 0.0;
};
