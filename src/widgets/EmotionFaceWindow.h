#pragma once

#include <QJsonDocument>
#include <QJsonObject>
#include <QWidget>

class ApiClient;
class EmotionAvatarWidget;
class QLabel;
class QMediaPlayer;
class QProgressBar;
class RadarChartWidget;
class QStackedLayout;
class QTimer;
class QVideoSink;
class VideoFrameWidget;

class EmotionFaceWindow : public QWidget {
    Q_OBJECT
public:
    explicit EmotionFaceWindow(ApiClient *client, QWidget *parent = nullptr);

    void applySomaticForTest(const QJsonDocument &document);
    QString currentExpressionForTest() const;
    QString statusTextForTest() const;
    QString assetRootForTest() const;
    bool hasAvatarPixmapForTest() const;
    bool usesNativeVideoSurfaceForTest() const;
    int radarAxisCountForTest() const;
    double radarValueForTest(const QString &label) const;

private:
    void refresh();
    void applySomatic(const QJsonObject &somatic);
    void setExpressionDisplay(const QString &expression, const QString &imagePath, const QString &label, const QColor &accent);
    void playNextTransition();
    void finishTransition();
    void setMetric(QProgressBar *bar, QLabel *label, double value, bool signedValue = false);
    QWidget *metricRow(const QString &name, QProgressBar **barOut, QLabel **labelOut, bool signedValue = false);
    QString staleText(const QString &updatedAt) const;

    ApiClient *client_ = nullptr;
    EmotionAvatarWidget *avatar_ = nullptr;
    VideoFrameWidget *transitionVideo_ = nullptr;
    QMediaPlayer *transitionPlayer_ = nullptr;
    QVideoSink *transitionSink_ = nullptr;
    QStackedLayout *avatarStack_ = nullptr;
    QLabel *status_ = nullptr;
    QLabel *emotion_ = nullptr;
    QLabel *source_ = nullptr;
    QLabel *assetStatus_ = nullptr;
    QProgressBar *valence_ = nullptr;
    QProgressBar *arousal_ = nullptr;
    QProgressBar *energy_ = nullptr;
    QProgressBar *focus_ = nullptr;
    QProgressBar *tension_ = nullptr;
    QProgressBar *fatigue_ = nullptr;
    QProgressBar *certainty_ = nullptr;
    RadarChartWidget *somaticRadar_ = nullptr;
    QLabel *valenceLabel_ = nullptr;
    QLabel *arousalLabel_ = nullptr;
    QLabel *energyLabel_ = nullptr;
    QLabel *focusLabel_ = nullptr;
    QLabel *tensionLabel_ = nullptr;
    QLabel *fatigueLabel_ = nullptr;
    QLabel *certaintyLabel_ = nullptr;
    QTimer *timer_ = nullptr;
    QString assetRoot_;
    QString currentExpression_ = QStringLiteral("neutral");
    QString statusText_;
    QStringList transitionQueue_;
    QString pendingImagePath_;
    QString pendingLabel_;
    QColor pendingAccent_;
};
