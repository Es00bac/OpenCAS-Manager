#include "widgets/DistributionChartWidget.h"
#include "widgets/RadarChartWidget.h"

#include <QApplication>
#include <QByteArray>
#include <QJsonObject>

namespace {

bool require(bool condition, int code)
{
    return condition ? true : (exit(code), false);
}

} // namespace

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);

    DistributionChartWidget bars;
    bars.setTitle(QStringLiteral("Kinds"));
    bars.setDistribution(QJsonObject{
        {QStringLiteral("turn"), 7},
        {QStringLiteral("action"), 3},
        {QStringLiteral("memory"), 2},
    });
    bars.resize(360, 220);
    bars.show();
    QApplication::processEvents();

    require(bars.titleForTest() == QStringLiteral("Kinds"), 2);
    require(bars.barCountForTest() == 3, 3);
    require(qFuzzyCompare(bars.totalValueForTest(), 12.0), 4);
    require(bars.modeForTest() == DistributionChartWidget::HorizontalBars, 5);

    DistributionChartWidget donut;
    donut.setMode(DistributionChartWidget::Donut);
    donut.setDistribution(QJsonObject{
        {QStringLiteral("pass"), 12},
        {QStringLiteral("warn"), 2},
        {QStringLiteral("fail"), 1},
    });
    require(donut.modeForTest() == DistributionChartWidget::Donut, 6);
    require(donut.barCountForTest() == 3, 7);

    RadarChartWidget radar;
    radar.setTitle(QStringLiteral("Somatic Shape"));
    radar.setAxes({
        {QStringLiteral("Valence"), 0.70},
        {QStringLiteral("Arousal"), 0.35},
        {QStringLiteral("Energy"), 1.0},
        {QStringLiteral("Focus"), 0.52},
        {QStringLiteral("Tension"), 0.08},
        {QStringLiteral("Certainty"), 0.62},
    });
    radar.resize(360, 260);
    radar.show();
    QApplication::processEvents();

    require(radar.titleForTest() == QStringLiteral("Somatic Shape"), 8);
    require(radar.axisCountForTest() == 6, 9);
    require(qFuzzyCompare(radar.valueForTest(QStringLiteral("Energy")), 1.0), 10);
    require(qFuzzyCompare(radar.valueForTest(QStringLiteral("Missing")), 0.0), 11);

    return 0;
}
