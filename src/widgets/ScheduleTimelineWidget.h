#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QWidget>

class ScheduleTimelineWidget : public QWidget {
    Q_OBJECT
public:
    explicit ScheduleTimelineWidget(QWidget *parent = nullptr);

    void setAgenda(const QJsonObject &agenda);
    int itemCountForTest() const;

signals:
    void scheduleSelected(const QString &scheduleId);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    struct Item {
        QString id;
        QString title;
        QString kind;
        QString status;
        double secondsUntil = 0.0;
        double priority = 0.0;
        bool due = false;
        QRectF rect;
    };

    QColor colorForItem(const Item &item) const;

    QVector<Item> items_;
};
