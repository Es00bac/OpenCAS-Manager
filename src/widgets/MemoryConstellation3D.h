#pragma once

#include <QHash>
#include <QJsonObject>
#include <QVector>
#include <QOpenGLWidget>
#include <QMatrix4x4>
#include <QString>

class QTimer;

class MemoryConstellation3D : public QOpenGLWidget {
    Q_OBJECT
public:
    explicit MemoryConstellation3D(QWidget *parent = nullptr);
    ~MemoryConstellation3D() override;

    void setLandscape(const QJsonObject &landscape);
    void setActivity(const QJsonObject &activity);
    void setColorMode(const QString &mode);

signals:
    void nodeSelected(const QJsonObject &node);

protected:
    void initializeGL() override;
    void paintGL() override;
    void resizeGL(int w, int h) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    struct Node3D {
        QString id;
        QString type;
        QString label;
        QString kind;
        QString sourceLane;
        QString somaticTag;
        QString emotion;
        QString embeddingModel;
        double x = 0.0;
        double y = 0.0;
        double z = 0.0;
        double salience = 0.0;
        double age = 0.0;
        qint64 timestampMs = 0;
        int connections = 0;
        bool active = false;
        bool synthetic = false;
        bool hasTemporalMetadata = false;
        double pulseIntensity = 0.0;
        QString pulseSourceLane;
        QJsonObject raw;
    };

    struct Edge3D {
        int source = -1;
        int target = -1;
        double strength = 0.0;
    };

    struct FlowPulse {
        int sourceNodeIndex = -1;
        int targetNodeIndex = -1;
        double age = 0.0;
        double duration = 1.8;
        double intensity = 0.0;
        QString sourceLane;
    };

    QColor colorForNode(const Node3D &node) const;
    QColor colorForLane(const QString &sourceLane) const;
    QPointF projectToScreen(const Node3D &node) const;
    int nodeAtPosition(const QPointF &screenPos) const;
    int ensureActivityNode(const QJsonObject &event, int order);
    void rebuildNodeIndex();
    void tickFlowAnimation();

    QVector<Node3D> nodes_;
    QVector<Edge3D> edges_;
    QHash<QString, int> nodeIndex_;
    QVector<FlowPulse> flowPulses_;
    QString colorMode_ = QStringLiteral("kind");
    double maxAge_ = 1.0;
    int baseNodeCount_ = 0;
    // Camera
    float rotX_ = 25.0f;
    float rotY_ = 0.0f;
    float zoom_ = -6.0f;
    QPoint lastMouse_;
    bool dragging_ = false;
    QString selectedId_;
    QTimer *flowTimer_ = nullptr;

    QMatrix4x4 projection_;
    QMatrix4x4 modelView_;
};
