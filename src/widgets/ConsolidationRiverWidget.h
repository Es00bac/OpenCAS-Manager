#pragma once

#include <QJsonObject>
#include <QVector>
#include <QWidget>

class QTimer;

class ConsolidationRiverWidget : public QWidget {
    Q_OBJECT
public:
    explicit ConsolidationRiverWidget(QWidget *parent = nullptr);

    void setEpisodeData(const QJsonObject &data);
    void setDaydreamSummary(const QJsonObject &data);
    int binCountForTest() const;

protected:
    void paintEvent(QPaintEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    struct TimeBin {
        QString date;
        int episodes = 0;
        int memories = 0;
        int proposals = 0;
        int reflections = 0;
    };

    void animateTick();
    void binEpisodes(const QJsonArray &episodes);
    void binReflections(const QJsonObject &summary);

    QVector<TimeBin> bins_;
    QTimer *animTimer_ = nullptr;
    double animPhase_ = 0.0;
    double xOffset_ = 0.0;
    double zoom_ = 1.0;
    bool panning_ = false;
    QPoint lastMouse_;
};
