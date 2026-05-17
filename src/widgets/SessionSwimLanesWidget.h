#pragma once

#include <QJsonObject>
#include <QVector>
#include <QWidget>

class SessionSwimLanesWidget : public QWidget {
    Q_OBJECT
public:
    explicit SessionSwimLanesWidget(QWidget *parent = nullptr);

    void setSessions(const QJsonObject &data);
    void setEvents(const QJsonObject &data);
    int laneCountForTest() const;
    int segmentCountForTest() const;
    QString laneLabelForTest(int index) const;

protected:
    void paintEvent(QPaintEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    struct SessionLane {
        QString id;
        QString label;
        double start = 0.0;
        double end = 0.0;
        int episodeCount = 0;
    };

    struct EventSegment {
        QString sessionId;
        double start = 0.0;
        double end = 0.0;
        QString kind;
        QString emotion;
    };

    void rebuildLanes();

    QVector<SessionLane> lanes_;
    QVector<EventSegment> segments_;
    double xScroll_ = 0.0;
    double xScale_ = 1.0;
    bool panning_ = false;
    QPoint lastMouse_;
};
