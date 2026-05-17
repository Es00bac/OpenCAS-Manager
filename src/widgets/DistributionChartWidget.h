#pragma once

#include <QJsonObject>
#include <QWidget>

class DistributionChartWidget : public QWidget {
    Q_OBJECT
public:
    enum ChartMode {
        HorizontalBars,
        Donut,
    };
    Q_ENUM(ChartMode)

    explicit DistributionChartWidget(QWidget *parent = nullptr);

    void setTitle(const QString &title);
    void setDistribution(const QJsonObject &distribution);
    void setMode(ChartMode mode);
    void setEmptyText(const QString &text);

    int barCountForTest() const;
    double totalValueForTest() const;
    QString titleForTest() const;
    ChartMode modeForTest() const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    struct Entry {
        QString label;
        double value = 0.0;
        QColor color;
    };

    void paintBars(QPainter &painter, const QRectF &area);
    void paintDonut(QPainter &painter, const QRectF &area);
    QColor colorForLabel(const QString &label, int index) const;
    QString elide(const QString &text, const QFont &font, int width) const;

    QString title_;
    QString emptyText_ = QStringLiteral("No data");
    QVector<Entry> entries_;
    double total_ = 0.0;
    ChartMode mode_ = HorizontalBars;
};

