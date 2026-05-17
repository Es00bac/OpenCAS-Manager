#pragma once

#include <QHash>
#include <QJsonObject>
#include <QPointF>
#include <QVector>
#include <QWidget>

class QTimer;

class TomBeliefGraphWidget : public QWidget {
    Q_OBJECT
public:
    explicit TomBeliefGraphWidget(QWidget *parent = nullptr);

    void setData(const QJsonObject &tomSummary);
    int beliefCountForTest() const;
    int intentionCountForTest() const;
    int contradictionCountForTest() const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    struct BeliefNode {
        QString id;
        QString topic;
        QString content;
        double confidence = 0.0;
        double x = 0.0;
        double y = 0.0;
        double vx = 0.0;
        double vy = 0.0;
        QString category;
    };

    struct IntentionCard {
        QString id;
        QString description;
        QString status;
    };

    struct Contradiction {
        QString beliefA;
        QString beliefB;
        double severity = 0.0;
    };

    void physicsTick();
    QPointF beliefToView(const BeliefNode &node) const;

    QVector<BeliefNode> beliefs_;
    QVector<IntentionCard> intentions_;
    QVector<Contradiction> contradictions_;
    QHash<QString, int> beliefIndex_;
    QTimer *animTimer_ = nullptr;
    QRectF bounds_;
    double animPhase_ = 0.0;
};
