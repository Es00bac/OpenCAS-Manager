#pragma once

#include <QColor>
#include <QVector>
#include <QWidget>

#include <initializer_list>

class RadarChartWidget : public QWidget {
    Q_OBJECT
public:
    struct Axis {
        QString label;
        double value = 0.0;
    };

    explicit RadarChartWidget(QWidget *parent = nullptr);

    void setTitle(const QString &title);
    void setAxes(const QVector<Axis> &axes);
    void setAxes(std::initializer_list<Axis> axes);
    void setEmptyText(const QString &text);
    void setAccent(const QColor &accent);

    QString titleForTest() const;
    int axisCountForTest() const;
    double valueForTest(const QString &label) const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QVector<QPointF> polygonForRadius(const QPointF &center, double radius) const;
    QPointF pointForAxis(const QPointF &center, double radius, int index, double scale = 1.0) const;
    double clampedValue(double value) const;

    QString title_;
    QString emptyText_ = QStringLiteral("No radar data");
    QVector<Axis> axes_;
    QColor accent_;
};
