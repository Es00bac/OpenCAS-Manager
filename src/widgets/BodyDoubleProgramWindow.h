#pragma once

#include "widgets/ProgramTemplateWindow.h"

#include <QDateTime>
#include <QJsonObject>
#include <QList>

class ApiClient;
class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTimer;
class QWidget;

// First concrete program built on ProgramTemplateWindow. Keep this file as the
// reference implementation for future OpenCAS agent-created Manager programs.
class BodyDoubleProgramWindow : public ProgramTemplateWindow {
    Q_OBJECT
public:
    explicit BodyDoubleProgramWindow(const SuiteAppSpec &spec, ApiClient *client, QWidget *parent = nullptr);

    bool hasScreenshotPreviewForTest() const;
    bool hasCountdownForTest() const;
    bool hasConfigurationControlsForTest() const;
    int configControlCountForTest() const;
    QString latestScreenshotPathForTest() const;

private:
    void buildBodyDoubleSurface();
    void refreshRuntimeStatus();
    void applyRuntimeStatus(const QJsonObject &status);
    void applyConfigToControls(const QJsonObject &config);
    void applyConfiguration();
    void captureNow();
    void updateCountdown();
    void updateScreenshotPreview(const QString &path);
    void loadLocalScreenshotFallback();
    QString latestLocalScreenshotPath() const;
    QJsonObject configFromControls() const;
    void markConfigDirty();
    void setApplyState();
    void trackControl(QWidget *control);

    QLabel *runtimeStatusLabel_ = nullptr;
    QLabel *countdownLabel_ = nullptr;
    QLabel *screenshotPreview_ = nullptr;
    QLabel *screenshotMetaLabel_ = nullptr;
    QLabel *captureMetaLabel_ = nullptr;
    QPushButton *applyButton_ = nullptr;
    QPushButton *captureButton_ = nullptr;

    QCheckBox *enabled_ = nullptr;
    QCheckBox *visionEnabled_ = nullptr;
    QCheckBox *ocrEnabled_ = nullptr;
    QCheckBox *ttsEnabled_ = nullptr;
    QCheckBox *playAudio_ = nullptr;
    QCheckBox *pauseMediaWhileSpeaking_ = nullptr;
    QCheckBox *youtubeTranscripts_ = nullptr;
    QCheckBox *liveTranscription_ = nullptr;
    QCheckBox *mediaCommentary_ = nullptr;
    QCheckBox *proactiveVideoCommentary_ = nullptr;
    QCheckBox *livestreamCatchup_ = nullptr;
    QSpinBox *captureInterval_ = nullptr;
    QSpinBox *minSpeechInterval_ = nullptr;
    QSpinBox *mediaPollInterval_ = nullptr;
    QSpinBox *youtubeTranscriptMaxChars_ = nullptr;
    QSpinBox *maxSpokenChars_ = nullptr;
    QSpinBox *maxOcrChars_ = nullptr;
    QDoubleSpinBox *youtubeLag_ = nullptr;
    QDoubleSpinBox *liveCaptureSeconds_ = nullptr;
    QDoubleSpinBox *liveMinInterval_ = nullptr;
    QDoubleSpinBox *livestreamCatchupRate_ = nullptr;
    QPlainTextEdit *declaredTask_ = nullptr;
    QPlainTextEdit *mediaRequest_ = nullptr;
    QLineEdit *whisperModel_ = nullptr;
    QLineEdit *audioInput_ = nullptr;

    QTimer *refreshTimer_ = nullptr;
    QTimer *countdownTimer_ = nullptr;
    QList<QWidget *> configControls_;
    QDateTime nextCaptureAt_;
    QString latestScreenshotPath_;
    bool runtimeAvailable_ = false;
    bool configDirty_ = false;
    bool applyingConfig_ = false;
};
