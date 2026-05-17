#pragma once

#include <QJsonObject>
#include <QVector>
#include <QWidget>

class QTimer;

class CreativeLadderWidget : public QWidget {
    Q_OBJECT
public:
    explicit CreativeLadderWidget(QWidget *parent = nullptr);

    void setPromotions(const QJsonObject &data);
    void setSparks(const QJsonObject &data);
    int stageCountForTest(const QString &stageName) const;
    int totalItemCountForTest() const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    struct Stage {
        QString name;
        int count = 0;
        QColor color;
    };

    struct WorkItem {
        QString id;
        QString title;
        int stage = 0;
        double age = 0.0;
    };

    void animateTick();

    QVector<Stage> stages_;
    QVector<WorkItem> items_;
    QTimer *animTimer_ = nullptr;
    double animPhase_ = 0.0;
};
