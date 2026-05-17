#pragma once

#include <QJsonObject>
#include <QHash>
#include <QPointF>
#include <QVector>
#include <QWidget>

class MemoryAtlasView : public QWidget {
    Q_OBJECT
public:
    struct Node {
        QString id;
        QString type;
        QString label;
        QString kind;
        QString proposalKind;
        QString emotion;
        QString somaticTag;
        QString modelId;
        QString sourceLane;
        double x = 0.0;
        double y = 0.0;
        double projectedX = 0.0;
        double projectedY = 0.0;
        double vx = 0.0;
        double vy = 0.0;
        double fx = 0.0;
        double fy = 0.0;
        double salience = 0.0;
        double confidence = 0.0;
        double age = 0.0;
        qint64 timestampMs = 0;
        int connections = 0;
        QJsonObject raw;
        bool hasProjection = false;
        bool synthetic = false;
        bool hasTemporalMetadata = false;
    };

    explicit MemoryAtlasView(QWidget *parent = nullptr);

    void setLandscape(const QJsonObject &landscape);
    void setActivity(const QJsonObject &activity);
    void resetView();
    void setShowEdges(bool showEdges);
    void setColorMode(const QString &mode);
    void setLayoutMode(const QString &mode);

    int nodeCount() const;
    int edgeCount() const;
    int activityNodeCountForTest() const;
    int flowPulseCountForTest() const;
    QString selectedNodeId() const;
    bool selectNodeForTest(const QString &nodeId);
    QPointF nodePositionForTest(const QString &nodeId) const;
    QPointF nodeProjectionForTest(const QString &nodeId) const;
    void advancePhysicsForTest(int ticks = 1);

signals:
    void nodeSelected(const QJsonObject &node);

protected:
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    struct Edge {
        QString source;
        QString target;
        QString kind;
        double strength = 0.0;
        QJsonObject raw;
    };

    struct Activity {
        double intensity = 0.0;
        int eventCount = 0;
        QString source;
        QString query;
        QJsonObject raw;
    };

    struct FlowPulse {
        QString sourceNodeId;
        QString targetNodeId;
        QString sourceLane;
        double intensity = 0.0;
        double age = 0.0;
        double duration = 1.4;
    };

    QPointF nodeToView(const Node &node) const;
    QPointF normalizedToView(double x, double y) const;
    double nodeRadius(const Node &node) const;
    QColor colorForNode(const Node &node) const;
    QColor colorForText() const;
    int nodeIndexAt(const QPointF &pos) const;
    void physicsTick();
    void updateBounds();
    void selectNode(int index);
    void drawLegend(QPainter &painter);
    void rebuildNodeIndex();
    int ensureActivityNode(const QJsonObject &event, int order);

    QVector<Node> nodes_;
    QVector<Edge> edges_;
    QHash<QString, int> nodeIndex_;
    QHash<QString, Activity> activity_;
    QVector<FlowPulse> flowPulses_;
    QRectF bounds_;
    QString selectedId_;
    QString colorMode_ = QStringLiteral("kind");
    QString layoutMode_ = QStringLiteral("live_flow");
    QString projectionMethod_;
    QPointF pan_;
    QPoint lastMouse_;
    double zoom_ = 1.0;
    double animationPhase_ = 0.0;
    double maxAge_ = 1.0;
    int baseNodeCount_ = 0;
    bool panning_ = false;
    bool showEdges_ = true;
};
