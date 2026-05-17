#pragma once

#include <QColor>
#include <QWidget>

class MetricCardWidget : public QWidget {
    Q_OBJECT
public:
    explicit MetricCardWidget(QWidget *parent = nullptr);

    void setMetric(const QString &title,
                   const QString &value,
                   const QString &subtitle = QString(),
                   const QColor &accent = QColor());

    QString titleForTest() const;
    QString valueForTest() const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QString title_;
    QString value_;
    QString subtitle_;
    QColor accent_;
};

