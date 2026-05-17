#include "widgets/BodyDoubleProgramWindow.h"

#include "ApiClient.h"

#include <QCheckBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonValue>
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

namespace {

constexpr int kScreenshotPreviewWidth = 520;
constexpr int kScreenshotPreviewHeight = 292;
constexpr int kRuntimeRefreshMs = 5000;

QString desktopContextRoot()
{
    return QDir::cleanPath(qEnvironmentVariable("OPENCAS_DESKTOP_CONTEXT_ROOT"));
}

QDateTime parseIsoDateTime(const QString &raw)
{
    QString cleaned = raw.trimmed();
    if (cleaned.isEmpty())
        return {};

    QDateTime parsed = QDateTime::fromString(cleaned, Qt::ISODateWithMs);
    if (!parsed.isValid())
        parsed = QDateTime::fromString(cleaned, Qt::ISODate);
    if (parsed.isValid())
        parsed = parsed.toUTC();
    return parsed;
}

QString formatSeconds(qint64 seconds)
{
    seconds = qMax<qint64>(0, seconds);
    const qint64 minutes = seconds / 60;
    const qint64 remainder = seconds % 60;
    if (minutes > 0)
        return QStringLiteral("%1:%2").arg(minutes).arg(remainder, 2, 10, QLatin1Char('0'));
    return QStringLiteral("%1s").arg(remainder);
}

bool jsonBool(const QJsonObject &object, const QString &key, bool fallback)
{
    const QJsonValue value = object.value(key);
    return value.isBool() ? value.toBool() : fallback;
}

int jsonInt(const QJsonObject &object, const QString &key, int fallback)
{
    const QJsonValue value = object.value(key);
    return value.isDouble() ? value.toInt() : fallback;
}

double jsonDouble(const QJsonObject &object, const QString &key, double fallback)
{
    const QJsonValue value = object.value(key);
    return value.isDouble() ? value.toDouble() : fallback;
}

QString jsonString(const QJsonObject &object, const QString &key, const QString &fallback = QString())
{
    const QJsonValue value = object.value(key);
    return value.isString() ? value.toString() : fallback;
}

QJsonValue nullableStringValue(const QString &text)
{
    const QString cleaned = text.trimmed();
    return cleaned.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(cleaned);
}

} // namespace

BodyDoubleProgramWindow::BodyDoubleProgramWindow(const SuiteAppSpec &spec, ApiClient *client, QWidget *parent)
    : ProgramTemplateWindow(spec, client, parent)
{
    setProgramNote(QStringLiteral(
        "Live desktop-context control surface. This program reads Body Double state from the running OpenCAS runtime, "
        "shows the newest screenshot, tracks the next scheduled capture, and applies configuration through the "
        "desktop-context service API."));

    buildBodyDoubleSurface();

    refreshTimer_ = new QTimer(this);
    connect(refreshTimer_, &QTimer::timeout, this, &BodyDoubleProgramWindow::refreshRuntimeStatus);
    refreshTimer_->start(kRuntimeRefreshMs);

    countdownTimer_ = new QTimer(this);
    connect(countdownTimer_, &QTimer::timeout, this, &BodyDoubleProgramWindow::updateCountdown);
    countdownTimer_->start(1000);

    refreshRuntimeStatus();
}

bool BodyDoubleProgramWindow::hasScreenshotPreviewForTest() const
{
    return screenshotPreview_ != nullptr;
}

bool BodyDoubleProgramWindow::hasCountdownForTest() const
{
    return countdownLabel_ != nullptr;
}

bool BodyDoubleProgramWindow::hasConfigurationControlsForTest() const
{
    return configControlCountForTest() > 0 && applyButton_ != nullptr;
}

int BodyDoubleProgramWindow::configControlCountForTest() const
{
    return configControls_.size();
}

QString BodyDoubleProgramWindow::latestScreenshotPathForTest() const
{
    return latestScreenshotPath_;
}

void BodyDoubleProgramWindow::buildBodyDoubleSurface()
{
    if (!endpointLayout_)
        return;

    auto *body = new QWidget(this);
    auto *layout = new QVBoxLayout(body);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);

    auto *statusBox = new QGroupBox(QStringLiteral("Live Body Double State"), body);
    auto *statusLayout = new QGridLayout(statusBox);
    statusLayout->setContentsMargins(10, 10, 10, 10);
    statusLayout->setHorizontalSpacing(12);
    statusLayout->setVerticalSpacing(8);

    screenshotPreview_ = new QLabel(statusBox);
    screenshotPreview_->setObjectName(QStringLiteral("BodyDoubleScreenshotPreview"));
    screenshotPreview_->setMinimumSize(kScreenshotPreviewWidth, kScreenshotPreviewHeight);
    screenshotPreview_->setMaximumSize(kScreenshotPreviewWidth, kScreenshotPreviewHeight);
    screenshotPreview_->setAlignment(Qt::AlignCenter);
    screenshotPreview_->setFrameShape(QFrame::StyledPanel);
    screenshotPreview_->setText(QStringLiteral("No screenshot loaded"));
    statusLayout->addWidget(screenshotPreview_, 0, 0, 5, 1);

    runtimeStatusLabel_ = new QLabel(QStringLiteral("Runtime status pending."), statusBox);
    runtimeStatusLabel_->setObjectName(QStringLiteral("SectionLabel"));
    runtimeStatusLabel_->setWordWrap(true);
    statusLayout->addWidget(runtimeStatusLabel_, 0, 1);

    countdownLabel_ = new QLabel(QStringLiteral("Next screenshot: unknown"), statusBox);
    countdownLabel_->setObjectName(QStringLiteral("SectionLabel"));
    statusLayout->addWidget(countdownLabel_, 1, 1);

    screenshotMetaLabel_ = new QLabel(QStringLiteral("Latest screenshot path pending."), statusBox);
    screenshotMetaLabel_->setObjectName(QStringLiteral("MutedLabel"));
    screenshotMetaLabel_->setWordWrap(true);
    statusLayout->addWidget(screenshotMetaLabel_, 2, 1);

    captureMetaLabel_ = new QLabel(QStringLiteral("Capture schedule pending."), statusBox);
    captureMetaLabel_->setObjectName(QStringLiteral("MutedLabel"));
    captureMetaLabel_->setWordWrap(true);
    statusLayout->addWidget(captureMetaLabel_, 3, 1);

    auto *statusButtons = new QHBoxLayout;
    auto *refreshButton = new QPushButton(QStringLiteral("Refresh Status"), statusBox);
    captureButton_ = new QPushButton(QStringLiteral("Capture Now"), statusBox);
    auto *enableExtension = new QPushButton(QStringLiteral("Enable Extension"), statusBox);
    auto *disableExtension = new QPushButton(QStringLiteral("Disable Extension"), statusBox);
    connect(refreshButton, &QPushButton::clicked, this, &BodyDoubleProgramWindow::refreshRuntimeStatus);
    connect(captureButton_, &QPushButton::clicked, this, &BodyDoubleProgramWindow::captureNow);
    connect(enableExtension, &QPushButton::clicked, this, [this]() {
        if (!client_)
            return;
        runtimeStatusLabel_->setText(QStringLiteral("Requesting desktop_context extension enable."));
        client_->post(QStringLiteral("/api/platform/extensions/desktop_context/enable"),
                      QJsonDocument(QJsonObject{}),
                      [this](const ApiResponse &) { refreshRuntimeStatus(); });
    });
    connect(disableExtension, &QPushButton::clicked, this, [this]() {
        if (!client_)
            return;
        runtimeStatusLabel_->setText(QStringLiteral("Requesting desktop_context extension disable."));
        client_->post(QStringLiteral("/api/platform/extensions/desktop_context/disable"),
                      QJsonDocument(QJsonObject{}),
                      [this](const ApiResponse &) { refreshRuntimeStatus(); });
    });
    statusButtons->addWidget(refreshButton);
    statusButtons->addWidget(captureButton_);
    statusButtons->addWidget(enableExtension);
    statusButtons->addWidget(disableExtension);
    statusButtons->addStretch(1);
    statusLayout->addLayout(statusButtons, 4, 1);
    layout->addWidget(statusBox);

    auto *configBox = new QGroupBox(QStringLiteral("Runtime Configuration"), body);
    auto *configLayout = new QVBoxLayout(configBox);
    configLayout->setContentsMargins(10, 10, 10, 10);
    configLayout->setSpacing(8);

    auto *toggleGrid = new QGridLayout;
    toggleGrid->setHorizontalSpacing(14);
    toggleGrid->setVerticalSpacing(6);
    enabled_ = new QCheckBox(QStringLiteral("Enabled"), configBox);
    visionEnabled_ = new QCheckBox(QStringLiteral("Vision"), configBox);
    ocrEnabled_ = new QCheckBox(QStringLiteral("OCR"), configBox);
    ttsEnabled_ = new QCheckBox(QStringLiteral("TTS"), configBox);
    playAudio_ = new QCheckBox(QStringLiteral("Play audio"), configBox);
    pauseMediaWhileSpeaking_ = new QCheckBox(QStringLiteral("Pause media while speaking"), configBox);
    youtubeTranscripts_ = new QCheckBox(QStringLiteral("YouTube transcripts"), configBox);
    liveTranscription_ = new QCheckBox(QStringLiteral("Local Whisper live transcription"), configBox);
    mediaCommentary_ = new QCheckBox(QStringLiteral("Media commentary"), configBox);
    proactiveVideoCommentary_ = new QCheckBox(QStringLiteral("Proactive video commentary"), configBox);
    livestreamCatchup_ = new QCheckBox(QStringLiteral("Livestream catch-up"), configBox);

    const QList<QCheckBox *> toggles{
        enabled_,
        visionEnabled_,
        ocrEnabled_,
        ttsEnabled_,
        playAudio_,
        pauseMediaWhileSpeaking_,
        youtubeTranscripts_,
        liveTranscription_,
        mediaCommentary_,
        proactiveVideoCommentary_,
        livestreamCatchup_,
    };
    for (int index = 0; index < toggles.size(); ++index) {
        toggleGrid->addWidget(toggles.at(index), index / 2, index % 2);
        trackControl(toggles.at(index));
    }
    configLayout->addLayout(toggleGrid);

    auto *form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    captureInterval_ = new QSpinBox(configBox);
    captureInterval_->setRange(0, 3600);
    captureInterval_->setSuffix(QStringLiteral(" s"));
    minSpeechInterval_ = new QSpinBox(configBox);
    minSpeechInterval_->setRange(0, 3600);
    minSpeechInterval_->setSuffix(QStringLiteral(" s"));
    mediaPollInterval_ = new QSpinBox(configBox);
    mediaPollInterval_->setRange(1, 30);
    mediaPollInterval_->setSuffix(QStringLiteral(" s"));
    youtubeLag_ = new QDoubleSpinBox(configBox);
    youtubeLag_->setRange(0.0, 60.0);
    youtubeLag_->setDecimals(1);
    youtubeLag_->setSuffix(QStringLiteral(" s"));
    youtubeTranscriptMaxChars_ = new QSpinBox(configBox);
    youtubeTranscriptMaxChars_->setRange(0, 60000);
    youtubeTranscriptMaxChars_->setSingleStep(500);
    liveCaptureSeconds_ = new QDoubleSpinBox(configBox);
    liveCaptureSeconds_->setRange(1.0, 30.0);
    liveCaptureSeconds_->setDecimals(1);
    liveCaptureSeconds_->setSuffix(QStringLiteral(" s"));
    liveMinInterval_ = new QDoubleSpinBox(configBox);
    liveMinInterval_->setRange(0.0, 120.0);
    liveMinInterval_->setDecimals(1);
    liveMinInterval_->setSuffix(QStringLiteral(" s"));
    livestreamCatchupRate_ = new QDoubleSpinBox(configBox);
    livestreamCatchupRate_->setRange(1.0, 2.0);
    livestreamCatchupRate_->setDecimals(2);
    livestreamCatchupRate_->setSingleStep(0.05);
    maxSpokenChars_ = new QSpinBox(configBox);
    maxSpokenChars_->setRange(80, 1000);
    maxOcrChars_ = new QSpinBox(configBox);
    maxOcrChars_->setRange(0, 24000);
    maxOcrChars_->setSingleStep(500);
    whisperModel_ = new QLineEdit(configBox);
    audioInput_ = new QLineEdit(configBox);

    const QList<QWidget *> numericControls{
        captureInterval_,
        minSpeechInterval_,
        mediaPollInterval_,
        youtubeLag_,
        youtubeTranscriptMaxChars_,
        liveCaptureSeconds_,
        liveMinInterval_,
        livestreamCatchupRate_,
        maxSpokenChars_,
        maxOcrChars_,
        whisperModel_,
        audioInput_,
    };
    for (QWidget *control : numericControls)
        trackControl(control);

    form->addRow(QStringLiteral("Screenshot interval"), captureInterval_);
    form->addRow(QStringLiteral("Minimum speech interval"), minSpeechInterval_);
    form->addRow(QStringLiteral("Media poll interval"), mediaPollInterval_);
    form->addRow(QStringLiteral("Transcript commentary lag"), youtubeLag_);
    form->addRow(QStringLiteral("Transcript max chars"), youtubeTranscriptMaxChars_);
    form->addRow(QStringLiteral("Live capture window"), liveCaptureSeconds_);
    form->addRow(QStringLiteral("Live transcription interval"), liveMinInterval_);
    form->addRow(QStringLiteral("Livestream catch-up rate"), livestreamCatchupRate_);
    form->addRow(QStringLiteral("Max spoken chars"), maxSpokenChars_);
    form->addRow(QStringLiteral("Max OCR chars"), maxOcrChars_);
    form->addRow(QStringLiteral("Whisper model"), whisperModel_);
    form->addRow(QStringLiteral("Audio input"), audioInput_);
    configLayout->addLayout(form);

    declaredTask_ = new QPlainTextEdit(configBox);
    declaredTask_->setMaximumHeight(76);
    mediaRequest_ = new QPlainTextEdit(configBox);
    mediaRequest_->setMaximumHeight(76);
    trackControl(declaredTask_);
    trackControl(mediaRequest_);
    configLayout->addWidget(new QLabel(QStringLiteral("Declared task"), configBox));
    configLayout->addWidget(declaredTask_);
    configLayout->addWidget(new QLabel(QStringLiteral("Media commentary request"), configBox));
    configLayout->addWidget(mediaRequest_);

    auto *applyRow = new QHBoxLayout;
    applyButton_ = new QPushButton(QStringLiteral("Apply Runtime Configuration"), configBox);
    connect(applyButton_, &QPushButton::clicked, this, &BodyDoubleProgramWindow::applyConfiguration);
    applyRow->addStretch(1);
    applyRow->addWidget(applyButton_);
    configLayout->addLayout(applyRow);
    layout->addWidget(configBox);

    endpointLayout_->insertWidget(0, body);
    setApplyState();
}

void BodyDoubleProgramWindow::refreshRuntimeStatus()
{
    if (!client_) {
        runtimeAvailable_ = false;
        runtimeStatusLabel_->setText(QStringLiteral("Runtime API client is unavailable."));
        loadLocalScreenshotFallback();
        setApplyState();
        return;
    }

    client_->get(QStringLiteral("/api/desktop-context/status"), [this](const ApiResponse &response) {
        if (!response.ok || !response.json.isObject()) {
            runtimeAvailable_ = false;
            const QString reason = response.statusCode > 0
                                       ? QStringLiteral("HTTP %1").arg(response.statusCode)
                                       : response.errorString;
            runtimeStatusLabel_->setText(QStringLiteral("Desktop-context runtime API unavailable: %1").arg(reason));
            loadLocalScreenshotFallback();
            setApplyState();
            return;
        }

        runtimeAvailable_ = true;
        applyRuntimeStatus(response.json.object());
        setApplyState();
    });
}

void BodyDoubleProgramWindow::applyRuntimeStatus(const QJsonObject &status)
{
    const QJsonObject config = status.value(QStringLiteral("config")).toObject();
    const bool enabled = jsonBool(config, QStringLiteral("enabled"), false);
    const bool whisper = jsonBool(status, QStringLiteral("local_whisper_available"), false);
    const bool tts = jsonBool(status, QStringLiteral("local_tts_available"), false);
    const bool captureBackend = jsonBool(status, QStringLiteral("capture_backend_available"), false);
    runtimeStatusLabel_->setText(QStringLiteral("%1. Capture backend: %2. Whisper: %3. Edge TTS: %4.")
                                     .arg(enabled ? QStringLiteral("Enabled") : QStringLiteral("Disabled"),
                                          captureBackend ? QStringLiteral("available") : QStringLiteral("unavailable"),
                                          whisper ? QStringLiteral("available") : QStringLiteral("unavailable"),
                                          tts ? QStringLiteral("available") : QStringLiteral("unavailable")));

    const QJsonObject screenshot = status.value(QStringLiteral("latest_screenshot")).toObject();
    const QString path = jsonString(screenshot, QStringLiteral("path"));
    if (!path.isEmpty()) {
        latestScreenshotPath_ = path;
        updateScreenshotPreview(path);
        const QString capturedAt = jsonString(screenshot, QStringLiteral("captured_at"));
        const QString size = screenshot.value(QStringLiteral("size_bytes")).isDouble()
                                 ? QStringLiteral(" · %1 bytes").arg(screenshot.value(QStringLiteral("size_bytes")).toInt())
                                 : QString();
        screenshotMetaLabel_->setText(QStringLiteral("%1\n%2%3")
                                          .arg(path, capturedAt.isEmpty() ? QStringLiteral("capture time unknown") : capturedAt, size));
    } else {
        loadLocalScreenshotFallback();
    }

    const QJsonObject schedule = status.value(QStringLiteral("capture_schedule")).toObject();
    nextCaptureAt_ = parseIsoDateTime(jsonString(schedule, QStringLiteral("next_capture_at")));
    const QString scheduleStatus = jsonString(schedule, QStringLiteral("status"), QStringLiteral("unknown"));
    const int interval = jsonInt(schedule, QStringLiteral("interval_seconds"), jsonInt(config, QStringLiteral("capture_interval_seconds"), 0));
    captureMetaLabel_->setText(QStringLiteral("Schedule: %1 · interval %2 seconds").arg(scheduleStatus).arg(interval));
    updateCountdown();

    if (!configDirty_)
        applyConfigToControls(config);
}

void BodyDoubleProgramWindow::applyConfigToControls(const QJsonObject &config)
{
    applyingConfig_ = true;
    enabled_->setChecked(jsonBool(config, QStringLiteral("enabled"), true));
    visionEnabled_->setChecked(jsonBool(config, QStringLiteral("vision_enabled"), true));
    ocrEnabled_->setChecked(jsonBool(config, QStringLiteral("ocr_enabled"), true));
    ttsEnabled_->setChecked(jsonBool(config, QStringLiteral("tts_enabled"), true));
    playAudio_->setChecked(jsonBool(config, QStringLiteral("play_audio"), true));
    pauseMediaWhileSpeaking_->setChecked(jsonBool(config, QStringLiteral("pause_media_while_speaking"), true));
    youtubeTranscripts_->setChecked(jsonBool(config, QStringLiteral("youtube_transcripts_enabled"), true));
    liveTranscription_->setChecked(jsonBool(config, QStringLiteral("live_transcription_enabled"), false));
    mediaCommentary_->setChecked(jsonBool(config, QStringLiteral("media_commentary_mode_enabled"), false));
    proactiveVideoCommentary_->setChecked(jsonBool(config, QStringLiteral("proactive_video_commentary_enabled"), true));
    livestreamCatchup_->setChecked(jsonBool(config, QStringLiteral("livestream_resume_catchup_enabled"), true));
    captureInterval_->setValue(jsonInt(config, QStringLiteral("capture_interval_seconds"), 60));
    minSpeechInterval_->setValue(jsonInt(config, QStringLiteral("min_speech_interval_seconds"), 60));
    mediaPollInterval_->setValue(jsonInt(config, QStringLiteral("media_state_poll_seconds"), 2));
    youtubeLag_->setValue(jsonDouble(config, QStringLiteral("youtube_transcript_commentary_lag_seconds"), 6.0));
    youtubeTranscriptMaxChars_->setValue(jsonInt(config, QStringLiteral("youtube_transcript_max_chars"), 12000));
    liveCaptureSeconds_->setValue(jsonDouble(config, QStringLiteral("live_transcription_capture_seconds"), 6.0));
    liveMinInterval_->setValue(jsonDouble(config, QStringLiteral("live_transcription_min_interval_seconds"), 12.0));
    livestreamCatchupRate_->setValue(jsonDouble(config, QStringLiteral("livestream_resume_catchup_rate"), 1.5));
    maxSpokenChars_->setValue(jsonInt(config, QStringLiteral("max_spoken_chars"), 360));
    maxOcrChars_->setValue(jsonInt(config, QStringLiteral("max_ocr_chars"), 4000));
    whisperModel_->setText(jsonString(config, QStringLiteral("live_transcription_whisper_model"), QStringLiteral("base")));
    audioInput_->setText(jsonString(config, QStringLiteral("live_transcription_audio_input")));
    declaredTask_->setPlainText(jsonString(config, QStringLiteral("declared_task")));
    mediaRequest_->setPlainText(jsonString(config, QStringLiteral("media_commentary_request"),
                                           jsonString(config, QStringLiteral("media_commentary_request_text"))));
    applyingConfig_ = false;
    configDirty_ = false;
    setApplyState();
}

void BodyDoubleProgramWindow::applyConfiguration()
{
    if (!client_)
        return;
    runtimeStatusLabel_->setText(QStringLiteral("Applying Body Double runtime configuration."));
    applyButton_->setEnabled(false);
    client_->patch(QStringLiteral("/api/desktop-context/config"), QJsonDocument(configFromControls()), [this](const ApiResponse &response) {
        if (!response.ok || !response.json.isObject()) {
            runtimeAvailable_ = false;
            runtimeStatusLabel_->setText(QStringLiteral("Configuration was not applied: HTTP %1 %2")
                                             .arg(response.statusCode)
                                             .arg(response.errorString));
            setApplyState();
            return;
        }
        configDirty_ = false;
        const QJsonObject payload = response.json.object();
        const QJsonObject status = payload.value(QStringLiteral("status")).toObject();
        if (!status.isEmpty())
            applyRuntimeStatus(status);
        else
            refreshRuntimeStatus();
        runtimeStatusLabel_->setText(QStringLiteral("Configuration applied through the live desktop-context service."));
        setApplyState();
    });
}

void BodyDoubleProgramWindow::captureNow()
{
    if (!client_)
        return;
    runtimeStatusLabel_->setText(QStringLiteral("Requesting immediate desktop-context capture."));
    captureButton_->setEnabled(false);
    client_->post(QStringLiteral("/api/desktop-context/capture"),
                  QJsonDocument(QJsonObject{{QStringLiteral("force"), true}}),
                  [this](const ApiResponse &response) {
                      captureButton_->setEnabled(runtimeAvailable_);
                      if (!response.ok || !response.json.isObject()) {
                          runtimeStatusLabel_->setText(QStringLiteral("Capture request failed: HTTP %1 %2")
                                                           .arg(response.statusCode)
                                                           .arg(response.errorString));
                          return;
                      }
                      const QJsonObject payload = response.json.object();
                      const QJsonObject status = payload.value(QStringLiteral("status")).toObject();
                      if (!status.isEmpty())
                          applyRuntimeStatus(status);
                      else
                          refreshRuntimeStatus();
                  });
}

void BodyDoubleProgramWindow::updateCountdown()
{
    if (!enabled_ || !countdownLabel_)
        return;
    if (!enabled_->isChecked()) {
        countdownLabel_->setText(QStringLiteral("Next screenshot: disabled"));
        return;
    }
    if (captureInterval_ && captureInterval_->value() == 0) {
        countdownLabel_->setText(QStringLiteral("Next screenshot: manual capture only"));
        return;
    }
    if (!nextCaptureAt_.isValid()) {
        countdownLabel_->setText(QStringLiteral("Next screenshot: due when the runtime loop runs"));
        return;
    }
    const qint64 seconds = QDateTime::currentDateTimeUtc().secsTo(nextCaptureAt_);
    if (seconds <= 0) {
        countdownLabel_->setText(QStringLiteral("Next screenshot: due now"));
        return;
    }
    countdownLabel_->setText(QStringLiteral("Next screenshot in %1").arg(formatSeconds(seconds)));
}

void BodyDoubleProgramWindow::updateScreenshotPreview(const QString &path)
{
    if (!screenshotPreview_)
        return;
    QPixmap screenshot(path);
    if (screenshot.isNull()) {
        screenshotPreview_->setPixmap(QPixmap());
        screenshotPreview_->setText(QStringLiteral("Screenshot unavailable"));
        return;
    }
    screenshotPreview_->setText(QString());
    screenshotPreview_->setPixmap(screenshot.scaled(screenshotPreview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

void BodyDoubleProgramWindow::loadLocalScreenshotFallback()
{
    const QString path = latestLocalScreenshotPath();
    if (path.isEmpty()) {
        screenshotPreview_->setPixmap(QPixmap());
        screenshotPreview_->setText(QStringLiteral("No local screenshot found"));
        screenshotMetaLabel_->setText(
            QStringLiteral("Desktop-context runtime API is unavailable and no local fallback was configured. "
                           "Set OPENCAS_DESKTOP_CONTEXT_ROOT to a desktop_context state directory to enable local screenshot preview."));
        return;
    }
    latestScreenshotPath_ = path;
    updateScreenshotPreview(path);
    const QFileInfo info(path);
    screenshotMetaLabel_->setText(QStringLiteral("Local fallback screenshot\n%1\nmodified %2")
                                      .arg(path, info.lastModified().toUTC().toString(Qt::ISODateWithMs)));
}

QString BodyDoubleProgramWindow::latestLocalScreenshotPath() const
{
    const QString root = desktopContextRoot();
    if (root.isEmpty())
        return {};

    QDir dir(root + QStringLiteral("/screenshots"));
    const QFileInfoList files = dir.entryInfoList(QStringList{QStringLiteral("*.png")},
                                                  QDir::Files,
                                                  QDir::Time | QDir::Reversed);
    QFileInfo newest;
    for (const QFileInfo &file : files) {
        if (!newest.exists() || file.lastModified() > newest.lastModified())
            newest = file;
    }
    return newest.exists() ? newest.absoluteFilePath() : QString();
}

QJsonObject BodyDoubleProgramWindow::configFromControls() const
{
    return QJsonObject{
        {QStringLiteral("enabled"), enabled_->isChecked()},
        {QStringLiteral("vision_enabled"), visionEnabled_->isChecked()},
        {QStringLiteral("ocr_enabled"), ocrEnabled_->isChecked()},
        {QStringLiteral("tts_enabled"), ttsEnabled_->isChecked()},
        {QStringLiteral("play_audio"), playAudio_->isChecked()},
        {QStringLiteral("pause_media_while_speaking"), pauseMediaWhileSpeaking_->isChecked()},
        {QStringLiteral("youtube_transcripts_enabled"), youtubeTranscripts_->isChecked()},
        {QStringLiteral("live_transcription_enabled"), liveTranscription_->isChecked()},
        {QStringLiteral("media_commentary_mode_enabled"), mediaCommentary_->isChecked()},
        {QStringLiteral("proactive_video_commentary_enabled"), proactiveVideoCommentary_->isChecked()},
        {QStringLiteral("livestream_resume_catchup_enabled"), livestreamCatchup_->isChecked()},
        {QStringLiteral("capture_interval_seconds"), captureInterval_->value()},
        {QStringLiteral("min_speech_interval_seconds"), minSpeechInterval_->value()},
        {QStringLiteral("media_state_poll_seconds"), mediaPollInterval_->value()},
        {QStringLiteral("youtube_transcript_commentary_lag_seconds"), youtubeLag_->value()},
        {QStringLiteral("youtube_transcript_max_chars"), youtubeTranscriptMaxChars_->value()},
        {QStringLiteral("live_transcription_capture_seconds"), liveCaptureSeconds_->value()},
        {QStringLiteral("live_transcription_min_interval_seconds"), liveMinInterval_->value()},
        {QStringLiteral("livestream_resume_catchup_rate"), livestreamCatchupRate_->value()},
        {QStringLiteral("max_spoken_chars"), maxSpokenChars_->value()},
        {QStringLiteral("max_ocr_chars"), maxOcrChars_->value()},
        {QStringLiteral("declared_task"), nullableStringValue(declaredTask_->toPlainText())},
        {QStringLiteral("media_commentary_request"), nullableStringValue(mediaRequest_->toPlainText())},
        {QStringLiteral("media_commentary_request_text"), nullableStringValue(mediaRequest_->toPlainText())},
        {QStringLiteral("live_transcription_whisper_model"), nullableStringValue(whisperModel_->text())},
        {QStringLiteral("live_transcription_audio_input"), nullableStringValue(audioInput_->text())},
    };
}

void BodyDoubleProgramWindow::markConfigDirty()
{
    if (applyingConfig_)
        return;
    configDirty_ = true;
    setApplyState();
}

void BodyDoubleProgramWindow::setApplyState()
{
    if (applyButton_)
        applyButton_->setEnabled(runtimeAvailable_ && configDirty_);
    if (captureButton_)
        captureButton_->setEnabled(runtimeAvailable_);
}

void BodyDoubleProgramWindow::trackControl(QWidget *control)
{
    if (!control)
        return;
    configControls_.append(control);
    if (auto *check = qobject_cast<QCheckBox *>(control)) {
        connect(check, &QCheckBox::toggled, this, &BodyDoubleProgramWindow::markConfigDirty);
    } else if (auto *spin = qobject_cast<QSpinBox *>(control)) {
        connect(spin, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged), this, [this]() {
            markConfigDirty();
        });
    } else if (auto *doubleSpin = qobject_cast<QDoubleSpinBox *>(control)) {
        connect(doubleSpin,
                static_cast<void (QDoubleSpinBox::*)(double)>(&QDoubleSpinBox::valueChanged),
                this,
                [this]() { markConfigDirty(); });
    } else if (auto *line = qobject_cast<QLineEdit *>(control)) {
        connect(line, &QLineEdit::textChanged, this, &BodyDoubleProgramWindow::markConfigDirty);
    } else if (auto *plain = qobject_cast<QPlainTextEdit *>(control)) {
        connect(plain, &QPlainTextEdit::textChanged, this, &BodyDoubleProgramWindow::markConfigDirty);
    }
}
