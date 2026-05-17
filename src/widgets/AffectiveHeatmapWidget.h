#pragma once

#include <QHash>
#include <QJsonObject>
#include <QWidget>

class AffectiveHeatmapWidget : public QWidget {
    Q_OBJECT
public:
    explicit AffectiveHeatmapWidget(QWidget *parent = nullptr);

    void setData(const QJsonObject &affectiveTrends);
    int populatedCellCountForTest() const;

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;

private:
    struct Cell {
        double intensity = 0.0;
        QString dominantEmotion;
        int eventCount = 0;
    };

    int days_ = 28;
    int hours_ = 24;
    QHash<QString, Cell> grid_;
    QString hoverKey_;
};
