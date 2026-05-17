#include "EmotionMapper.h"
#include "ApiClient.h"
#include "widgets/EmotionFaceWindow.h"

#include <QApplication>
#include <QByteArray>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>

namespace {

bool require(bool condition, int code)
{
    return condition ? true : (exit(code), false);
}

int visibleFacePixelCount(const QImage &image)
{
    int count = 0;
    const QRect centerBand(image.width() * 0.18, image.height() * 0.18, image.width() * 0.38, image.height() * 0.58);
    for (int y = centerBand.top(); y <= centerBand.bottom(); ++y) {
        for (int x = centerBand.left(); x <= centerBand.right(); ++x) {
            const QColor color(image.pixelColor(x, y));
            if (color.red() > 95 && color.green() > 70 && color.blue() > 45 &&
                color.red() > color.blue() + 20) {
                ++count;
            }
        }
    }
    return count;
}

} // namespace

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);

    require(mapEmotionExpression(QStringLiteral("fear")).expression == QStringLiteral("anxious"), 2);
    require(mapEmotionExpression(QStringLiteral("anticipation")).expression == QStringLiteral("curious"), 3);
    require(mapEmotionExpression(QStringLiteral("trust")).expression == QStringLiteral("caring"), 4);
    require(isExpressionAsset(QStringLiteral("focused")), 5);

    ApiClient client;
    EmotionFaceWindow window(&client);
    window.applySomaticForTest(QJsonDocument(QJsonObject{
        {QStringLiteral("primary_emotion"), QStringLiteral("fear")},
        {QStringLiteral("somatic_tag"), QStringLiteral("continuity_pressure")},
        {QStringLiteral("valence"), -0.4},
        {QStringLiteral("arousal"), 0.7},
        {QStringLiteral("energy"), 0.6},
        {QStringLiteral("focus"), 0.5},
        {QStringLiteral("tension"), 0.8},
        {QStringLiteral("fatigue"), 0.2},
        {QStringLiteral("certainty"), 0.4},
        {QStringLiteral("updated_at"), QStringLiteral("2026-05-02T00:00:00Z")},
    }));

    require(window.currentExpressionForTest() == QStringLiteral("anxious"), 6);
    require(window.statusTextForTest().contains(QStringLiteral("Anxious")), 7);
    require(!window.assetRootForTest().isEmpty(), 8);
    require(window.hasAvatarPixmapForTest(), 9);
    require(!window.usesNativeVideoSurfaceForTest(), 10);
    require(window.radarAxisCountForTest() == 7, 11);
    require(qFuzzyCompare(window.radarValueForTest(QStringLiteral("Energy")), 0.6), 12);
    require(qFuzzyCompare(window.radarValueForTest(QStringLiteral("Valence")), 0.3), 13);

    window.resize(960, 660);
    window.show();
    QApplication::processEvents();
    const QImage render = window.grab().toImage();
    require(visibleFacePixelCount(render) > 800, 14);

    return 0;
}
