#pragma once

#include <QColor>
#include <QWidget>

class TrendChartWidget : public QWidget {
    Q_OBJECT
public:
    explicit TrendChartWidget(QWidget *parent = nullptr);

    void setTitle(const QString &title);
    void setSeries(const QStringList &labels, const QVector<double> &values, const QColor &accent);
    int pointCountForTest() const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QString title_;
    QStringList labels_;
    QVector<double> values_;
    QColor accent_;
};

