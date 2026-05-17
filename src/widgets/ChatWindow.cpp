#include "widgets/ChatWindow.h"

#include "ApiClient.h"
#include "VoiceInteractionPolicy.h"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDataStream>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QIODevice>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <QMediaRecorder>
#include <QAudioInput>
#include <QAudioOutput>
#include <QAudioSource>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QHash>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QSplitter>
#include <QTextEdit>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace {

QString htmlEscaped(const QString &value)
{
    return value.toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>"));
}

double numberValue(const QJsonObject &object, const QString &key, double fallback = 0.0)
{
    const QJsonValue value = object.value(key);
    return value.isDouble() ? value.toDouble() : fallback;
}

QString somaticColor(const QJsonObject &somatic)
{
    const double tension = numberValue(somatic, QStringLiteral("tension"));
    const double valence = numberValue(somatic, QStringLiteral("valence"));
    const double energy = numberValue(somatic, QStringLiteral("energy"));
    if (tension >= 0.65)
        return QStringLiteral("#ff6b9d");
    if (valence >= 0.15)
        return QStringLiteral("#00d4aa");
    if (valence <= -0.15)
        return QStringLiteral("#ffaa00");
    if (energy >= 0.75)
        return QStringLiteral("#7cdbff");
    return QStringLiteral("#8ea2b4");
}

QString badge(const QString &text, const QString &color = QStringLiteral("#2b455e"))
{
    if (text.isEmpty())
        return QString();
    return QStringLiteral("<span style='display:inline-block;margin-left:6px;padding:2px 7px;border-radius:4px;"
                          "border:1px solid %1;color:%1;background:rgba(255,255,255,0.03);font-size:10px;'>%2</span>")
        .arg(color, htmlEscaped(text));
}

QString barRow(const QString &label, double value, const QString &color, bool signedValue = false)
{
    const double clamped = std::max(-1.0, std::min(1.0, value));
    const int width = static_cast<int>(std::round(std::abs(clamped) * 100.0));
    const QString sign = signedValue && value >= 0.0 ? QStringLiteral("+") : QString();
    return QStringLiteral("<div style='display:grid;grid-template-columns:72px 1fr 48px;gap:8px;align-items:center;margin:4px 0;'>"
                          "<span style='color:#8ea2b4;'>%1</span>"
                          "<span style='height:8px;background:#102437;border-radius:5px;overflow:hidden;display:block;'>"
                          "<span style='display:block;height:8px;width:%2%;background:%3;'></span></span>"
                          "<span style='color:%3;text-align:right;'>%4%5</span></div>")
        .arg(htmlEscaped(label))
        .arg(width)
        .arg(color)
        .arg(sign)
        .arg(value, 0, 'f', 2);
}

QString textValue(const QJsonObject &object, const QString &key, const QString &fallback = QString())
{
    const QString value = object.value(key).toString();
    return value.isEmpty() ? fallback : value;
}

QString durationText(double seconds)
{
    if (seconds < 60.0)
        return QStringLiteral("%1 seconds").arg(static_cast<int>(std::round(seconds)));
    const int minutes = static_cast<int>(seconds / 60.0);
    const int remainder = static_cast<int>(std::round(seconds)) % 60;
    if (minutes < 60)
        return QStringLiteral("%1m %2s").arg(minutes).arg(remainder);
    const int hours = minutes / 60;
    return QStringLiteral("%1h %2m").arg(hours).arg(minutes % 60);
}

QJsonObject responseDetailObject(const ApiResponse &response)
{
    const QJsonObject root = response.json.object();
    const QJsonValue detail = root.value(QStringLiteral("detail"));
    return detail.isObject() ? detail.toObject() : QJsonObject();
}

bool isChatTurnInProgressResponse(const ApiResponse &response)
{
    const QJsonObject detail = responseDetailObject(response);
    return response.statusCode == 409 &&
           detail.value(QStringLiteral("code")).toString() == QStringLiteral("chat_turn_in_progress");
}

QString chatSendFailureText(const ApiResponse &response)
{
    const QJsonObject detail = responseDetailObject(response);
    if (isChatTurnInProgressResponse(response)) {
        const QJsonObject turn = detail.value(QStringLiteral("turn")).toObject();
        const QString preview = turn.value(QStringLiteral("message_preview")).toString();
        QString elapsed;
        if (turn.value(QStringLiteral("elapsed_seconds")).isDouble())
            elapsed = QStringLiteral(" for %1").arg(durationText(turn.value(QStringLiteral("elapsed_seconds")).toDouble()));
        QString message = QStringLiteral("Still working on the previous message in this chat%1.").arg(elapsed);
        if (!preview.isEmpty())
            message += QStringLiteral(" Current request: \"%1\".").arg(preview);
        const QString guidance = detail.value(QStringLiteral("operator_guidance")).toString();
        if (!guidance.isEmpty())
            message += QStringLiteral(" %1").arg(guidance);
        return message;
    }
    if (!detail.isEmpty()) {
        const QString message = detail.value(QStringLiteral("message")).toString();
        if (!message.isEmpty())
            return message;
    }
    const QString fallback = response.errorString.trimmed();
    if (!fallback.isEmpty())
        return fallback;
    if (response.statusCode > 0)
        return QStringLiteral("HTTP %1").arg(response.statusCode);
    return QStringLiteral("Unknown chat send error");
}

QJsonValue optionalStringValue(const QString &value)
{
    return value.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(value);
}

bool environmentFlag(const char *name, bool fallback)
{
    if (!qEnvironmentVariableIsSet(name))
        return fallback;
    const QString value = qEnvironmentVariable(name).trimmed().toLower();
    return !(value.isEmpty() || value == QStringLiteral("0") || value == QStringLiteral("false") ||
             value == QStringLiteral("no") || value == QStringLiteral("off"));
}

int environmentInt(const char *name, int fallback)
{
    bool ok = false;
    const int value = qEnvironmentVariableIntValue(name, &ok);
    return ok ? value : fallback;
}

QString configuredWakeKeyword(QSettings &settings)
{
    const QString envKeyword = qEnvironmentVariable("OPENCAS_MANAGER_WAKE_KEYWORD").trimmed();
    if (!envKeyword.isEmpty())
        return envKeyword;
    return settings.value(QStringLiteral("voice/wakeKeyword"), QStringLiteral("Bulma")).toString();
}

bool configuredWakeKeywordEnabled(QSettings &settings)
{
    if (qEnvironmentVariableIsSet("OPENCAS_MANAGER_WAKE_KEYWORD_ENABLED"))
        return environmentFlag("OPENCAS_MANAGER_WAKE_KEYWORD_ENABLED", true);
    return settings.value(QStringLiteral("voice/wakeKeywordEnabled"), true).toBool();
}

int sampleBytes(QAudioFormat::SampleFormat format)
{
    switch (format) {
    case QAudioFormat::UInt8:
        return 1;
    case QAudioFormat::Int16:
        return 2;
    case QAudioFormat::Int32:
    case QAudioFormat::Float:
        return 4;
    default:
        return 0;
    }
}

} // namespace

ChatWindow::ChatWindow(ApiClient *client, QWidget *parent)
    : QWidget(parent), client_(client)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(8);

    auto *header = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("Chat"), this);
    title->setObjectName(QStringLiteral("SectionLabel"));
    somaticBadge_ = new QLabel(QStringLiteral("Somatic: waiting"), this);
    somaticBadge_->setObjectName(QStringLiteral("MutedLabel"));
    auto *refresh = new QPushButton(QStringLiteral("Refresh"), this);
    auto *newSession = new QPushButton(QStringLiteral("New Session"), this);
    connect(refresh, &QPushButton::clicked, this, &ChatWindow::refreshSessions);
    connect(newSession, &QPushButton::clicked, this, &ChatWindow::createSession);
    header->addWidget(title);
    header->addWidget(somaticBadge_);
    header->addStretch(1);
    header->addWidget(refresh);
    header->addWidget(newSession);
    root->addLayout(header);

    auto *routingBox = new QGroupBox(QStringLiteral("Live Model Routing"), this);
    auto *routingLayout = new QGridLayout(routingBox);
    routingLayout->setContentsMargins(10, 10, 10, 10);
    routingLayout->setHorizontalSpacing(8);
    routingLayout->setVerticalSpacing(6);
    routingMode_ = new QComboBox(routingBox);
    routingMode_->addItems({QStringLiteral("single"), QStringLiteral("tiered")});
    autoEscalation_ = new QCheckBox(QStringLiteral("Auto escalation"), routingBox);
    singleModel_ = new QComboBox(routingBox);
    lightModel_ = new QComboBox(routingBox);
    standardModel_ = new QComboBox(routingBox);
    highModel_ = new QComboBox(routingBox);
    extraHighModel_ = new QComboBox(routingBox);
    singleReasoning_ = new QComboBox(routingBox);
    lightReasoning_ = new QComboBox(routingBox);
    standardReasoning_ = new QComboBox(routingBox);
    highReasoning_ = new QComboBox(routingBox);
    extraHighReasoning_ = new QComboBox(routingBox);
    for (QComboBox *combo : {singleReasoning_, lightReasoning_, standardReasoning_, highReasoning_, extraHighReasoning_})
        combo->addItems({QString(), QStringLiteral("low"), QStringLiteral("medium"), QStringLiteral("high"), QStringLiteral("xhigh")});
    auto addPair = [routingLayout](int row, int col, const QString &label, QWidget *widget) {
        auto *caption = new QLabel(label);
        caption->setObjectName(QStringLiteral("MutedLabel"));
        routingLayout->addWidget(caption, row, col);
        routingLayout->addWidget(widget, row + 1, col);
    };
    addPair(0, 0, QStringLiteral("Mode"), routingMode_);
    addPair(0, 1, QStringLiteral("Single"), singleModel_);
    addPair(0, 2, QStringLiteral("Single reasoning"), singleReasoning_);
    addPair(2, 0, QStringLiteral("Light"), lightModel_);
    addPair(2, 1, QStringLiteral("Regular"), standardModel_);
    addPair(2, 2, QStringLiteral("Heavy"), highModel_);
    addPair(2, 3, QStringLiteral("Extra heavy"), extraHighModel_);
    addPair(4, 0, QStringLiteral("Light reasoning"), lightReasoning_);
    addPair(4, 1, QStringLiteral("Regular reasoning"), standardReasoning_);
    addPair(4, 2, QStringLiteral("Heavy reasoning"), highReasoning_);
    addPair(4, 3, QStringLiteral("Extra reasoning"), extraHighReasoning_);
    routingStatus_ = new QLabel(QStringLiteral("Routing follows the shared OpenCAS model-routing config."), routingBox);
    routingStatus_->setObjectName(QStringLiteral("MutedLabel"));
    auto *applyRouting = new QPushButton(QStringLiteral("Apply Routing"), routingBox);
    auto *reloadRouting = new QPushButton(QStringLiteral("Reload"), routingBox);
    auto *routingButtons = new QHBoxLayout;
    routingButtons->addWidget(autoEscalation_);
    routingButtons->addStretch(1);
    routingButtons->addWidget(applyRouting);
    routingButtons->addWidget(reloadRouting);
    routingLayout->addLayout(routingButtons, 6, 0, 1, 4);
    routingLayout->addWidget(routingStatus_, 7, 0, 1, 4);
    connect(routingMode_, &QComboBox::currentTextChanged, this, &ChatWindow::applyChatRoutingMode);
    connect(applyRouting, &QPushButton::clicked, this, &ChatWindow::saveRoutingConfig);
    connect(reloadRouting, &QPushButton::clicked, this, &ChatWindow::loadRoutingConfig);
    root->addWidget(routingBox);

    auto *voiceBox = new QGroupBox(QStringLiteral("Voice Conversation"), this);
    auto *voiceLayout = new QGridLayout(voiceBox);
    voiceLayout->setContentsMargins(10, 10, 10, 10);
    voiceLayout->setHorizontalSpacing(8);
    voiceLayout->setVerticalSpacing(6);
    voiceMode_ = new QComboBox(voiceBox);
    voiceMode_->addItem(QStringLiteral("Local Whisper + Edge TTS"), true);
    voiceMode_->addItem(QStringLiteral("ElevenLabs"), false);
    voiceAutoSpeak_ = new QCheckBox(QStringLiteral("Speak replies"), voiceBox);
    voiceAutoSpeak_->setChecked(true);
    voiceExpressive_ = new QCheckBox(QStringLiteral("Expressive ElevenLabs"), voiceBox);
    voiceExpressive_->setChecked(true);
    voiceConversation_ = new QCheckBox(QStringLiteral("Conversational loop"), voiceBox);
    QSettings voiceSettings;
    voiceWakeEnabled_ = new QCheckBox(QStringLiteral("Wake keyword"), voiceBox);
    voiceWakeEnabled_->setChecked(configuredWakeKeywordEnabled(voiceSettings));
    voiceWakeKeyword_ = new QLineEdit(configuredWakeKeyword(voiceSettings), voiceBox);
    voiceWakeKeyword_->setPlaceholderText(QStringLiteral("Bulma"));
    voiceRecord_ = new QPushButton(QStringLiteral("Start Mic"), voiceBox);
    voiceStop_ = new QPushButton(QStringLiteral("Stop Voice"), voiceBox);
    voiceStatus_ = new QLabel(QStringLiteral("Voice: checking services..."), voiceBox);
    voiceStatus_->setObjectName(QStringLiteral("MutedLabel"));
    voiceStatus_->setWordWrap(true);
    connect(voiceRecord_, &QPushButton::clicked, this, &ChatWindow::toggleVoiceRecording);
    connect(voiceStop_, &QPushButton::clicked, this, &ChatWindow::stopVoice);
    connect(voiceConversation_, &QCheckBox::toggled, this, [this](bool enabled) {
        conversationRestartBlocked_ = !enabled;
        voiceConversationActive_ = enabled && !wakeKeywordEnabled();
        if (enabled) {
            maybeRestartConversation();
        } else {
            stopBargeInMonitor();
            if (voiceRecording_)
                finalizeVoiceRecording(false);
        }
    });
    connect(voiceWakeEnabled_, &QCheckBox::toggled, this, [this](bool enabled) {
        QSettings settings;
        settings.setValue(QStringLiteral("voice/wakeKeywordEnabled"), enabled);
        voiceConversationActive_ = voiceConversation_ && voiceConversation_->isChecked() && !enabled;
        if (voiceConversation_ && voiceConversation_->isChecked())
            setVoiceStatus(enabled
                               ? QStringLiteral("Wake keyword mode enabled. Say \"%1\" to start.").arg(wakeKeyword())
                               : QStringLiteral("Wake keyword disabled. Conversational loop is active."),
                           QStringLiteral("#7cdbff"));
    });
    connect(voiceWakeKeyword_, &QLineEdit::textChanged, this, [](const QString &value) {
        QSettings settings;
        settings.setValue(QStringLiteral("voice/wakeKeyword"), value.trimmed());
    });
    voiceLayout->addWidget(new QLabel(QStringLiteral("Mode"), voiceBox), 0, 0);
    voiceLayout->addWidget(new QLabel(QStringLiteral("Wake"), voiceBox), 0, 1);
    voiceLayout->addWidget(voiceMode_, 1, 0);
    voiceLayout->addWidget(voiceWakeKeyword_, 1, 1);
    voiceLayout->addWidget(voiceWakeEnabled_, 1, 2);
    voiceLayout->addWidget(voiceAutoSpeak_, 1, 3);
    voiceLayout->addWidget(voiceExpressive_, 1, 4);
    voiceLayout->addWidget(voiceConversation_, 2, 0);
    voiceLayout->addWidget(voiceRecord_, 2, 1);
    voiceLayout->addWidget(voiceStop_, 2, 2);
    voiceLayout->addWidget(voiceStatus_, 3, 0, 1, 6);
    root->addWidget(voiceBox);

    captureSession_ = new QMediaCaptureSession(this);
    audioInput_ = new QAudioInput(this);
    recorder_ = new QMediaRecorder(this);
    captureSession_->setAudioInput(audioInput_);
    captureSession_->setRecorder(recorder_);
    connect(recorder_, &QMediaRecorder::recorderStateChanged, this, [this](QMediaRecorder::RecorderState state) {
        if (state == QMediaRecorder::StoppedState && voiceRecording_) {
            voiceRecording_ = false;
            voiceRecord_->setText(QStringLiteral("Start Mic"));
            if (!recordingPath_.isEmpty())
                submitVoiceRecording(recordingPath_);
        }
    });
    connect(recorder_, &QMediaRecorder::errorOccurred, this, [this](QMediaRecorder::Error, const QString &errorString) {
        voiceRecording_ = false;
        voiceRecord_->setText(QStringLiteral("Start Mic"));
        setVoiceStatus(QStringLiteral("Recording failed: %1").arg(errorString), QStringLiteral("#ff6b9d"));
    });

    voiceOutput_ = new QAudioOutput(this);
    voicePlayer_ = new QMediaPlayer(this);
    voicePlayer_->setAudioOutput(voiceOutput_);
    connect(voicePlayer_, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        if (status != QMediaPlayer::EndOfMedia)
            return;
        voicePlaying_ = false;
        stopBargeInMonitor();
        setVoiceStatus(QStringLiteral("Voice reply finished."), QStringLiteral("#00d4aa"));
        maybeRestartConversation();
    });
    connect(voicePlayer_, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString &errorString) {
        voicePlaying_ = false;
        stopBargeInMonitor();
        setVoiceStatus(QStringLiteral("Playback failed: %1").arg(errorString), QStringLiteral("#ff6b9d"));
        maybeRestartConversation();
    });

    auto *splitter = new QSplitter(this);
    sessions_ = new QListWidget(splitter);
    sessions_->setMinimumWidth(220);
    auto *chatPane = new QWidget(splitter);
    auto *chatLayout = new QVBoxLayout(chatPane);
    chatLayout->setContentsMargins(0, 0, 0, 0);
    history_ = new QTextEdit(chatPane);
    history_->setReadOnly(true);
    history_->setAcceptRichText(true);
    composer_ = new QPlainTextEdit(chatPane);
    composer_->setPlaceholderText(QStringLiteral("Message Bulma through the OpenCAS chat API..."));
    composer_->setMinimumHeight(94);
    auto *send = new QPushButton(QStringLiteral("Send"), chatPane);
    connect(send, &QPushButton::clicked, this, &ChatWindow::sendMessage);
    chatLayout->addWidget(history_, 1);
    chatLayout->addWidget(composer_);
    chatLayout->addWidget(send);

    context_ = new QTextEdit(splitter);
    context_->setReadOnly(true);
    context_->setMinimumWidth(260);
    context_->setPlaceholderText(QStringLiteral("Context summary appears here."));
    splitter->addWidget(sessions_);
    splitter->addWidget(chatPane);
    splitter->addWidget(context_);
    splitter->setStretchFactor(1, 1);
    root->addWidget(splitter, 1);

    connect(sessions_, &QListWidget::itemSelectionChanged, this, [this]() {
        const QString sid = selectedSessionId();
        if (sid.isEmpty() || sid == sessionId_)
            return;
        sessionId_ = sid;
        loadHistory(sessionId_);
        loadContextSummary();
    });

    QTimer::singleShot(0, this, &ChatWindow::loadRoutingConfig);
    QTimer::singleShot(0, this, &ChatWindow::loadVoiceStatus);
    QTimer::singleShot(0, this, &ChatWindow::refreshSessions);
}

void ChatWindow::applyRoutingForTest(const QJsonDocument &document)
{
    applyRoutingConfig(document, document.toJson(QJsonDocument::Compact));
}

void ChatWindow::applyContextSummaryForTest(const QJsonDocument &document)
{
    applyContextSummary(document, document.toJson(QJsonDocument::Compact));
}

bool ChatWindow::hasModelSelectorForTest() const
{
    return routingMode_ && singleModel_ && lightModel_ && standardModel_ && highModel_ && extraHighModel_ && autoEscalation_;
}

int ChatWindow::availableModelCountForTest() const
{
    return modelIds_.size();
}

QString ChatWindow::selectedChatModelForTest() const
{
    return standardModel_->currentText();
}

QString ChatWindow::somaticSignalTextForTest() const
{
    return somaticSignalText_;
}

QString ChatWindow::somaticSignalStyleForTest() const
{
    return somaticSignalStyle_;
}

bool ChatWindow::hasVoiceControlsForTest() const
{
    return voiceMode_ && voiceAutoSpeak_ && voiceExpressive_ && voiceConversation_ && voiceWakeEnabled_ &&
           voiceWakeKeyword_ && voiceRecord_ && voiceStop_ && voiceStatus_;
}

QString ChatWindow::voiceStatusTextForTest() const
{
    return voiceStatusText_;
}

bool ChatWindow::voiceTranscriptNeedsReviewForTest(const QString &transcript) const
{
    return transcriptNeedsReview(transcript);
}

void ChatWindow::applyVoiceStatusForTest(const QJsonDocument &document)
{
    applyVoiceStatus(document, document.toJson(QJsonDocument::Compact));
}

QJsonDocument ChatWindow::routingPayloadForTest() const
{
    return buildRoutingPayload();
}

void ChatWindow::loadRoutingConfig()
{
    if (!client_)
        return;
    client_->get(QStringLiteral("/api/config/overview"), [this](const ApiResponse &response) {
        if (!response.ok) {
            routingStatus_->setText(QStringLiteral("Unable to load live routing config: %1").arg(response.errorString));
            return;
        }
        applyRoutingConfig(response.json, response.body);
    });
}

void ChatWindow::applyRoutingConfig(const QJsonDocument &document, const QByteArray &body)
{
    Q_UNUSED(body);
    QJsonObject overview = document.object().value(QStringLiteral("overview")).toObject();
    if (overview.isEmpty())
        overview = document.object();
    const QJsonObject current = overview.value(QStringLiteral("current")).toObject();
    const QJsonObject routing = current.value(QStringLiteral("model_routing")).toObject();
    const QJsonObject configured = routing.value(QStringLiteral("configured")).toObject();
    const QJsonObject effective = routing.value(QStringLiteral("effective")).toObject();
    const QJsonObject effectiveReasoning = routing.value(QStringLiteral("effective_reasoning")).toObject();

    modelIds_.clear();
    for (const QJsonValue &value : overview.value(QStringLiteral("available_models")).toArray()) {
        const QString modelId = value.toString();
        if (!modelId.isEmpty() && !modelId.contains(QStringLiteral("embedding"), Qt::CaseInsensitive))
            modelIds_ << modelId;
    }
    defaultModel_ = current.value(QStringLiteral("default_llm_model")).toString(modelIds_.isEmpty() ? QString() : modelIds_.first());
    const QStringList models = availableModels();
    const QString single = textValue(configured, QStringLiteral("single_model"), textValue(effective, QStringLiteral("standard"), defaultModel_));
    const QString standard = textValue(configured, QStringLiteral("standard_model"), textValue(effective, QStringLiteral("standard"), single));
    populateModelCombo(singleModel_, models, single);
    populateModelCombo(lightModel_, models, textValue(configured, QStringLiteral("light_model"), textValue(effective, QStringLiteral("light"), single)));
    populateModelCombo(standardModel_, models, standard);
    populateModelCombo(highModel_, models, textValue(configured, QStringLiteral("high_model"), textValue(effective, QStringLiteral("high"), standard)));
    populateModelCombo(extraHighModel_, models, textValue(configured, QStringLiteral("extra_high_model"), textValue(effective, QStringLiteral("extra_high"), highModel_->currentText())));

    const QString mode = textValue(routing, QStringLiteral("mode"), textValue(configured, QStringLiteral("mode"), QStringLiteral("single")));
    const int modeIndex = routingMode_->findText(mode);
    if (modeIndex >= 0)
        routingMode_->setCurrentIndex(modeIndex);
    autoEscalation_->setChecked(routing.value(QStringLiteral("auto_escalation")).toBool(configured.value(QStringLiteral("auto_escalation")).toBool(true)));

    const auto setReasoning = [](QComboBox *combo, const QString &value) {
        const int index = combo->findText(value);
        combo->setCurrentIndex(index >= 0 ? index : 0);
    };
    setReasoning(singleReasoning_, textValue(configured, QStringLiteral("single_reasoning_effort"), textValue(effectiveReasoning, QStringLiteral("standard"), QStringLiteral("medium"))));
    setReasoning(lightReasoning_, textValue(configured, QStringLiteral("light_reasoning_effort"), textValue(effectiveReasoning, QStringLiteral("light"), QStringLiteral("low"))));
    setReasoning(standardReasoning_, textValue(configured, QStringLiteral("standard_reasoning_effort"), textValue(effectiveReasoning, QStringLiteral("standard"), QStringLiteral("medium"))));
    setReasoning(highReasoning_, textValue(configured, QStringLiteral("high_reasoning_effort"), textValue(effectiveReasoning, QStringLiteral("high"), QStringLiteral("high"))));
    setReasoning(extraHighReasoning_, textValue(configured, QStringLiteral("extra_high_reasoning_effort"), textValue(effectiveReasoning, QStringLiteral("extra_high"), QStringLiteral("xhigh"))));

    routingStatus_->setText(modelIds_.isEmpty()
                                ? QStringLiteral("No chat-capable models are currently available.")
                                : QStringLiteral("Active default: %1").arg(defaultModel_));
}

void ChatWindow::saveRoutingConfig()
{
    if (!client_)
        return;
    routingStatus_->setText(QStringLiteral("Applying live routing..."));
    client_->post(QStringLiteral("/api/config/model-routing"), buildRoutingPayload(), [this](const ApiResponse &response) {
        if (!response.ok) {
            routingStatus_->setText(QStringLiteral("Routing update failed: %1").arg(response.errorString));
            return;
        }
        routingStatus_->setText(QStringLiteral("Routing applied."));
        loadRoutingConfig();
        loadContextSummary();
    });
}

void ChatWindow::applyChatRoutingMode()
{
    if (routingMode_->currentText() != QStringLiteral("single"))
        return;
    const QString singleModel = singleModel_->currentText();
    for (QComboBox *combo : {lightModel_, standardModel_, highModel_, extraHighModel_}) {
        const int index = combo->findText(singleModel);
        if (index >= 0)
            combo->setCurrentIndex(index);
    }
}

void ChatWindow::refreshSessions()
{
    if (!client_)
        return;
    if (sessionsRequestInFlight_)
        return;
    sessionsRequestInFlight_ = true;
    client_->get(QStringLiteral("/api/chat/sessions?limit=50&status=active"), [this](const ApiResponse &response) {
        sessionsRequestInFlight_ = false;
        if (!response.ok) {
            history_->append(QStringLiteral("Session refresh failed: %1").arg(response.errorString));
            return;
        }
        sessions_->clear();
        const QJsonArray sessions = response.json.object().value(QStringLiteral("sessions")).toArray();
        for (const QJsonValue &value : sessions) {
            const QJsonObject object = value.toObject();
            const QString sid = object.value(QStringLiteral("session_id")).toString();
            if (sid.isEmpty())
                continue;
            QString title = object.value(QStringLiteral("name")).toString();
            if (title.isEmpty())
                title = object.value(QStringLiteral("title")).toString();
            if (title.isEmpty())
                title = sid.left(8);
            auto *item = new QListWidgetItem(title, sessions_);
            item->setData(Qt::UserRole, sid);
            item->setToolTip(sid);
            if (sid == sessionId_)
                item->setSelected(true);
        }
        if (sessionId_.isEmpty() && sessions_->count() > 0)
            sessions_->setCurrentRow(0);
    });
}

void ChatWindow::createSession()
{
    if (!client_)
        return;
    client_->post(QStringLiteral("/api/chat/sessions"), QJsonDocument(QJsonObject{}), [this](const ApiResponse &response) {
        if (!response.ok) {
            history_->append(QStringLiteral("Create session failed: %1").arg(response.errorString));
            return;
        }
        sessionId_ = response.json.object().value(QStringLiteral("session_id")).toString();
        refreshSessions();
        loadHistory(sessionId_);
        loadContextSummary();
    });
}

void ChatWindow::loadHistory(const QString &sessionId)
{
    if (!client_ || sessionId.isEmpty())
        return;
    if (historyRequestInFlight_)
        return;
    historyRequestInFlight_ = true;
    client_->get(QStringLiteral("/api/chat/sessions/%1/history?limit=200").arg(sessionId), [this](const ApiResponse &response) {
        historyRequestInFlight_ = false;
        if (!response.ok) {
            history_->setPlainText(QStringLiteral("History load failed: %1").arg(response.errorString));
            return;
        }
        renderHistory(response.json.object().value(QStringLiteral("messages")).toArray());
    });
}

void ChatWindow::loadContextSummary()
{
    if (!client_)
        return;
    if (contextRequestInFlight_)
        return;
    contextRequestInFlight_ = true;
    QString path = QStringLiteral("/api/chat/context-summary");
    if (!sessionId_.isEmpty())
        path += QStringLiteral("?session_id=%1").arg(sessionId_);
    client_->get(path, [this](const ApiResponse &response) {
        contextRequestInFlight_ = false;
        if (!response.ok) {
            context_->setPlainText(QStringLiteral("Context summary failed: %1").arg(response.errorString));
            return;
        }
        applyContextSummary(response.json, response.body);
    });
}

void ChatWindow::applyContextSummary(const QJsonDocument &document, const QByteArray &body)
{
    Q_UNUSED(body);
    const QJsonObject object = document.object();
    const QJsonObject somatic = object.value(QStringLiteral("somatic")).toObject();
    const QJsonObject lane = object.value(QStringLiteral("lane")).toObject();
    const QJsonObject executive = object.value(QStringLiteral("executive")).toObject();
    applySomaticSignal(somatic);

    const QString laneModel = lane.value(QStringLiteral("resolved_model")).toString(lane.value(QStringLiteral("model")).toString(QStringLiteral("--")));
    const QString profile = lane.value(QStringLiteral("profile_id")).toString(QStringLiteral("--"));
    const QString reasoning = lane.value(QStringLiteral("reasoning_effort")).toString(QStringLiteral("provider default"));
    const QString intention = executive.value(QStringLiteral("intention")).toString(QStringLiteral("No active intention reported."));
    const QString somaticTag = somatic.value(QStringLiteral("somatic_tag")).toString(QStringLiteral("neutral"));
    const QString color = somaticColor(somatic);
    QString html;
    html += QStringLiteral("<h3 style='margin-top:0;color:#d6f6ff;'>Context</h3>");
    html += QStringLiteral("<div style='padding:10px;border:1px solid #2b455e;border-left:5px solid #7cdbff;border-radius:6px;margin-bottom:8px;'>"
                           "<b>Lane</b><br><span style='color:#8ea2b4'>%1</span><br>%2 %3</div>")
                .arg(htmlEscaped(laneModel),
                     badge(reasoning, QStringLiteral("#7cdbff")),
                     badge(profile, QStringLiteral("#00d4aa")));
    html += QStringLiteral("<div style='padding:10px;border:1px solid #2b455e;border-left:5px solid %1;border-radius:6px;margin-bottom:8px;'>"
                           "<b>Somatic Signal</b> %2"
                           "%3%4%5%6</div>")
                .arg(color,
                     badge(somaticTag, color),
                     barRow(QStringLiteral("valence"), numberValue(somatic, QStringLiteral("valence")), QStringLiteral("#00d4aa"), true),
                     barRow(QStringLiteral("energy"), numberValue(somatic, QStringLiteral("energy")), QStringLiteral("#7cdbff")),
                     barRow(QStringLiteral("focus"), numberValue(somatic, QStringLiteral("focus")), QStringLiteral("#b78cff")),
                     barRow(QStringLiteral("tension"), numberValue(somatic, QStringLiteral("tension")), QStringLiteral("#ff6b9d")));
    html += QStringLiteral("<div style='padding:10px;border:1px solid #2b455e;border-left:5px solid #ffaa00;border-radius:6px;'>"
                           "<b>Executive</b><br><span style='white-space:pre-wrap;'>%1</span><br>"
                           "<span style='color:#8ea2b4'>capacity remaining: %2</span></div>")
                .arg(htmlEscaped(intention))
                .arg(executive.value(QStringLiteral("capacity_remaining")).toInt());
    context_->setHtml(html);
}

void ChatWindow::sendMessage()
{
    if (!client_)
        return;
    const QString message = composer_->toPlainText().trimmed();
    if (message.isEmpty())
        return;

    QJsonObject payload;
    if (!sessionId_.isEmpty())
        payload.insert(QStringLiteral("session_id"), sessionId_);
    payload.insert(QStringLiteral("message"), message);
    payload.insert(QStringLiteral("speak_response"), false);

    composer_->clear();
    sendMessagePayload(payload, message);
}

void ChatWindow::sendMessagePayload(QJsonObject payload, const QString &operatorText, const QJsonObject &operatorMeta)
{
    if (!client_)
        return;
    appendTranscriptLine(QStringLiteral("operator"), operatorText, QString(), operatorMeta);
    voiceSending_ = payload.value(QStringLiteral("voice_input")).isObject();
    if (voiceSending_)
        setVoiceStatus(QStringLiteral("Thinking from voice transcript..."), QStringLiteral("#7cdbff"));
    client_->post(QStringLiteral("/api/chat/send"), QJsonDocument(payload), [this](const ApiResponse &response) {
        voiceSending_ = false;
        if (!response.ok) {
            const QString message = chatSendFailureText(response);
            if (isChatTurnInProgressResponse(response)) {
                appendTranscriptLine(QStringLiteral("system"), message);
                setVoiceStatus(message, QStringLiteral("#ffaa00"));
                loadContextSummary();
                return;
            }
            appendTranscriptLine(QStringLiteral("system"), QStringLiteral("Send failed: %1").arg(message));
            setVoiceStatus(QStringLiteral("Voice/chat send failed: %1").arg(message), QStringLiteral("#ff6b9d"));
            return;
        }
        const QJsonObject object = response.json.object();
        sessionId_ = object.value(QStringLiteral("session_id")).toString(sessionId_);
        QJsonObject meta;
        if (object.value(QStringLiteral("lane")).isObject())
            meta.insert(QStringLiteral("lane"), object.value(QStringLiteral("lane")).toObject());
        if (object.value(QStringLiteral("voice_output")).isObject())
            meta.insert(QStringLiteral("voice_output"), object.value(QStringLiteral("voice_output")).toObject());
        const QJsonObject somatic = object.value(QStringLiteral("somatic")).toObject();
        appendTranscriptLine(QStringLiteral("assistant"), object.value(QStringLiteral("response")).toString(), QString(), meta, somatic);
        if (!somatic.isEmpty())
            applySomaticSignal(somatic);
        if (object.value(QStringLiteral("voice_output")).isObject())
            playVoiceOutput(object.value(QStringLiteral("voice_output")).toObject());
        else if (voiceAutoSpeak_ && voiceAutoSpeak_->isChecked())
            maybeRestartConversation();
        loadContextSummary();
        refreshSessions();
    });
}

void ChatWindow::renderHistory(const QJsonArray &messages)
{
    history_->clear();
    for (const QJsonValue &value : messages) {
        const QJsonObject object = value.toObject();
        appendTranscriptLine(object.value(QStringLiteral("role")).toString(),
                             object.value(QStringLiteral("content")).toString(),
                             object.value(QStringLiteral("created_at")).toString(),
                             object.value(QStringLiteral("meta")).toObject(),
                             object.value(QStringLiteral("somatic")).toObject());
    }
}

void ChatWindow::appendTranscriptLine(const QString &role,
                                      const QString &content,
                                      const QString &createdAt,
                                      const QJsonObject &meta,
                                      const QJsonObject &somatic)
{
    QString prefix = role.isEmpty() ? QStringLiteral("message") : role;
    const QString time = createdAt.isEmpty() ? QString() : htmlEscaped(createdAt);
    const QJsonObject lane = meta.value(QStringLiteral("lane")).toObject();
    const QJsonObject voiceInput = meta.value(QStringLiteral("voice_input")).toObject();
    const QJsonObject voiceOutput = meta.value(QStringLiteral("voice_output")).toObject();
    const QString model = lane.value(QStringLiteral("resolved_model")).toString();
    const QString reasoning = lane.value(QStringLiteral("reasoning_effort")).toString();
    const QString roleColor = prefix == QStringLiteral("assistant") ? QStringLiteral("#00d4aa")
        : prefix == QStringLiteral("operator") || prefix == QStringLiteral("user") ? QStringLiteral("#7cdbff")
        : prefix == QStringLiteral("tool") ? QStringLiteral("#ffaa00")
        : QStringLiteral("#8ea2b4");
    QString badges;
    if (!model.isEmpty())
        badges += badge(model, QStringLiteral("#7cdbff"));
    if (!reasoning.isEmpty())
        badges += badge(QStringLiteral("reasoning: %1").arg(reasoning), QStringLiteral("#b78cff"));
    if (!voiceInput.isEmpty())
        badges += badge(QStringLiteral("voice in: %1").arg(voiceInput.value(QStringLiteral("provider")).toString(QStringLiteral("audio"))), QStringLiteral("#7cdbff"));
    if (!voiceOutput.isEmpty())
        badges += badge(QStringLiteral("voice out: %1").arg(voiceOutput.value(QStringLiteral("provider")).toString(QStringLiteral("tts"))), QStringLiteral("#00d4aa"));
    if (prefix == QStringLiteral("assistant") && model.isEmpty())
        badges += badge(QStringLiteral("legacy / unlabeled"), QStringLiteral("#ffaa00"));
    if (!somatic.isEmpty()) {
        const QString tag = somatic.value(QStringLiteral("somatic_tag")).toString(QStringLiteral("neutral"));
        badges += badge(tag, somaticColor(somatic));
    }
    history_->append(QStringLiteral("<div style='margin:0 0 12px 0;padding:10px;border-left:4px solid %1;border-radius:6px;background:rgba(255,255,255,0.025);'>"
                                   "<div style='font-size:11px;color:#8ea2b4;margin-bottom:6px;'><b style='color:%1;text-transform:uppercase;'>%2</b> %3 %4</div>"
                                   "<div style='white-space:pre-wrap;color:#d6f6ff;'>%5</div></div>")
                         .arg(roleColor,
                              htmlEscaped(prefix),
                              time,
                              badges,
                              htmlEscaped(content)));
}

void ChatWindow::applySomaticSignal(const QJsonObject &somatic)
{
    if (somatic.isEmpty())
        return;
    const QString tag = somatic.value(QStringLiteral("somatic_tag")).toString(QStringLiteral("neutral"));
    const QString color = somaticColor(somatic);
    somaticSignalText_ = QStringLiteral("%1  V %2  E %3  T %4")
                             .arg(tag)
                             .arg(numberValue(somatic, QStringLiteral("valence")), 0, 'f', 2)
                             .arg(numberValue(somatic, QStringLiteral("energy")), 0, 'f', 2)
                             .arg(numberValue(somatic, QStringLiteral("tension")), 0, 'f', 2);
    somaticSignalStyle_ = QStringLiteral("padding:4px 9px;border-radius:5px;border:1px solid %1;background:rgba(255,255,255,0.04);color:%1;").arg(color);
    somaticBadge_->setText(somaticSignalText_);
    somaticBadge_->setStyleSheet(somaticSignalStyle_);
}

void ChatWindow::loadVoiceStatus()
{
    if (!client_)
        return;
    if (voiceStatusRequestInFlight_)
        return;
    voiceStatusRequestInFlight_ = true;
    client_->get(QStringLiteral("/api/chat/voice/status"), [this](const ApiResponse &response) {
        voiceStatusRequestInFlight_ = false;
        if (!response.ok) {
            voiceServicesAvailable_ = false;
            setVoiceStatus(QStringLiteral("Voice services unavailable: %1").arg(response.errorString), QStringLiteral("#ff6b9d"));
            return;
        }
        applyVoiceStatus(response.json, response.body);
    });
}

void ChatWindow::applyVoiceStatus(const QJsonDocument &document, const QByteArray &body)
{
    Q_UNUSED(body);
    const QJsonObject object = document.object();
    const bool localStt = object.value(QStringLiteral("local_stt_available")).toBool();
    const bool localTts = object.value(QStringLiteral("local_tts_available")).toBool();
    const bool eleven = object.value(QStringLiteral("elevenlabs_available")).toBool();
    voiceServicesAvailable_ = localStt || eleven;
    if (voiceRecord_)
        voiceRecord_->setEnabled(voiceServicesAvailable_);
    if (voiceExpressive_)
        voiceExpressive_->setEnabled(eleven);
    const QString edgeVoice = object.value(QStringLiteral("local_voice_resolved")).toString();
    setVoiceStatus(QStringLiteral("Voice ready: STT %1, local TTS %2, ElevenLabs %3%4")
                       .arg(localStt ? QStringLiteral("local") : (eleven ? QStringLiteral("ElevenLabs") : QStringLiteral("unavailable")),
                            localTts ? QStringLiteral("ready") : QStringLiteral("missing"),
                            eleven ? QStringLiteral("ready") : QStringLiteral("missing"),
                            edgeVoice.isEmpty() ? QString() : QStringLiteral(" - %1").arg(edgeVoice)),
                   voiceServicesAvailable_ ? QStringLiteral("#00d4aa") : QStringLiteral("#ff6b9d"));
}

void ChatWindow::toggleVoiceRecording()
{
    if (voiceRecording_)
        stopVoiceRecording();
    else
        startVoiceRecording();
}

void ChatWindow::startVoiceRecording()
{
    if (!voiceServicesAvailable_) {
        setVoiceStatus(QStringLiteral("Voice capture is not ready."), QStringLiteral("#ffaa00"));
        return;
    }
    if (voicePlaying_)
        stopVoicePlayback();
    conversationRestartBlocked_ = false;
    voiceMonitoringBargeIn_ = false;
    voiceSpeechDetected_ = false;
    voiceBuffer_.clear();
    voicePreSpeechBuffer_.clear();
    voiceLastSpeechMs_ = QDateTime::currentMSecsSinceEpoch();

    stopVoiceAudioSource();
    const QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    recordingPath_ = QDir(tempDir).filePath(QStringLiteral("opencas_voice_%1.wav").arg(QDateTime::currentMSecsSinceEpoch()));

    QAudioFormat format;
    format.setSampleRate(environmentInt("OPENCAS_MANAGER_VOICE_SAMPLE_RATE", 16000));
    format.setChannelCount(1);
    format.setSampleFormat(QAudioFormat::Int16);
    const QAudioDevice inputDevice = QMediaDevices::defaultAudioInput();
    if (!inputDevice.isNull() && !inputDevice.isFormatSupported(format))
        format = inputDevice.preferredFormat();
    if (inputDevice.isNull() || sampleBytes(format.sampleFormat()) <= 0) {
        setVoiceStatus(QStringLiteral("No usable microphone input was found."), QStringLiteral("#ff6b9d"));
        return;
    }

    voiceFormat_ = format;
    voiceSource_ = new QAudioSource(inputDevice, format, this);
    voiceDevice_ = voiceSource_->start();
    if (!voiceDevice_) {
        stopVoiceAudioSource();
        setVoiceStatus(QStringLiteral("Could not start microphone capture."), QStringLiteral("#ff6b9d"));
        return;
    }
    connect(voiceDevice_, &QIODevice::readyRead, this, &ChatWindow::handleVoiceAudioReady);
    voiceRecording_ = true;
    voiceRecord_->setText(QStringLiteral("Stop Mic"));
    setVoiceStatus(wakeKeywordEnabled() && !voiceConversationActive_
                       ? QStringLiteral("Waiting for \"%1\"...").arg(wakeKeyword())
                       : QStringLiteral("Listening..."),
                   QStringLiteral("#7cdbff"));
}

void ChatWindow::stopVoiceRecording()
{
    if (!voiceRecording_)
        return;
    finalizeVoiceRecording(voiceSpeechDetected_ && !voiceBuffer_.isEmpty());
}

void ChatWindow::stopVoice()
{
    conversationRestartBlocked_ = true;
    voiceConversationActive_ = false;
    if (voiceConversation_)
        voiceConversation_->setChecked(false);
    if (voiceRecording_)
        finalizeVoiceRecording(false);
    stopBargeInMonitor();
    stopVoicePlayback();
    voiceTranscribing_ = false;
    voiceSending_ = false;
    if (voiceRecord_)
        voiceRecord_->setText(QStringLiteral("Start Mic"));
    setVoiceStatus(QStringLiteral("Voice stopped."), QStringLiteral("#8ea2b4"));
}

void ChatWindow::handleVoiceAudioReady()
{
    if (!voiceDevice_)
        return;
    const QByteArray chunk = voiceDevice_->readAll();
    if (chunk.isEmpty())
        return;

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const bool speech = chunkContainsSpeech(chunk);
    const int maxPreSpeechBytes = audioBytesForMilliseconds(environmentInt("OPENCAS_MANAGER_VOICE_PREROLL_MS", 450));
    if (!voiceSpeechDetected_) {
        voicePreSpeechBuffer_.append(chunk);
        if (maxPreSpeechBytes > 0 && voicePreSpeechBuffer_.size() > maxPreSpeechBytes)
            voicePreSpeechBuffer_.remove(0, voicePreSpeechBuffer_.size() - maxPreSpeechBytes);
    }

    if (voiceMonitoringBargeIn_ && voicePlaying_ && now < voiceBargeInArmedMs_)
        return;

    if (speech) {
        if (voiceMonitoringBargeIn_ && voicePlaying_) {
            stopVoicePlayback();
            voiceMonitoringBargeIn_ = false;
            voiceRecording_ = true;
            voiceRecord_->setText(QStringLiteral("Stop Mic"));
            setVoiceStatus(QStringLiteral("Heard you. Listening..."), QStringLiteral("#7cdbff"));
        }
        if (!voiceSpeechDetected_) {
            voiceSpeechDetected_ = true;
            voiceBuffer_ = voicePreSpeechBuffer_;
            voicePreSpeechBuffer_.clear();
        }
        voiceBuffer_.append(chunk);
        voiceLastSpeechMs_ = now;
        return;
    }

    if (!voiceSpeechDetected_)
        return;

    voiceBuffer_.append(chunk);
    const int silenceMs = environmentInt("OPENCAS_MANAGER_VOICE_SILENCE_MS", 900);
    if (now - voiceLastSpeechMs_ >= silenceMs)
        finalizeVoiceRecording(true);
}

void ChatWindow::finalizeVoiceRecording(bool submit)
{
    const QString path = recordingPath_;
    const QByteArray pcm = voiceBuffer_;
    stopVoiceAudioSource();
    voiceRecording_ = false;
    voiceMonitoringBargeIn_ = false;
    voiceSpeechDetected_ = false;
    voiceBuffer_.clear();
    voicePreSpeechBuffer_.clear();
    if (voiceRecord_)
        voiceRecord_->setText(QStringLiteral("Start Mic"));
    if (!submit || pcm.isEmpty() || path.isEmpty()) {
        if (voiceConversation_ && voiceConversation_->isChecked() && !conversationRestartBlocked_)
            maybeRestartConversation();
        return;
    }
    if (!writeVoiceWavFile(path, pcm)) {
        setVoiceStatus(QStringLiteral("Could not save voice recording."), QStringLiteral("#ff6b9d"));
        return;
    }
    setVoiceStatus(QStringLiteral("Speech captured. Transcribing..."), QStringLiteral("#7cdbff"));
    submitVoiceRecording(path);
}

void ChatWindow::stopVoiceAudioSource()
{
    if (voiceSource_) {
        voiceSource_->stop();
        voiceSource_->deleteLater();
        voiceSource_ = nullptr;
    }
    voiceDevice_ = nullptr;
}

void ChatWindow::startBargeInMonitor()
{
    if (!voiceConversation_ || !voiceConversation_->isChecked() || !voiceServicesAvailable_)
        return;
    if (!environmentFlag("OPENCAS_MANAGER_BARGE_IN", true))
        return;
    if (voiceRecording_ || voiceMonitoringBargeIn_)
        return;

    stopVoiceAudioSource();
    QAudioFormat format;
    format.setSampleRate(environmentInt("OPENCAS_MANAGER_VOICE_SAMPLE_RATE", 16000));
    format.setChannelCount(1);
    format.setSampleFormat(QAudioFormat::Int16);
    const QAudioDevice inputDevice = QMediaDevices::defaultAudioInput();
    if (!inputDevice.isNull() && !inputDevice.isFormatSupported(format))
        format = inputDevice.preferredFormat();
    if (inputDevice.isNull() || sampleBytes(format.sampleFormat()) <= 0)
        return;

    voiceFormat_ = format;
    const QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    recordingPath_ = QDir(tempDir).filePath(QStringLiteral("opencas_voice_%1.wav").arg(QDateTime::currentMSecsSinceEpoch()));
    voiceSource_ = new QAudioSource(inputDevice, format, this);
    voiceDevice_ = voiceSource_->start();
    if (!voiceDevice_) {
        stopVoiceAudioSource();
        return;
    }
    connect(voiceDevice_, &QIODevice::readyRead, this, &ChatWindow::handleVoiceAudioReady);
    voiceMonitoringBargeIn_ = true;
    voiceSpeechDetected_ = false;
    voiceBuffer_.clear();
    voicePreSpeechBuffer_.clear();
    voiceLastSpeechMs_ = QDateTime::currentMSecsSinceEpoch();
    voiceBargeInArmedMs_ = voiceLastSpeechMs_ + environmentInt("OPENCAS_MANAGER_BARGE_ARM_MS", 900);
}

void ChatWindow::stopBargeInMonitor()
{
    if (!voiceMonitoringBargeIn_)
        return;
    voiceMonitoringBargeIn_ = false;
    stopVoiceAudioSource();
    voiceSpeechDetected_ = false;
    voiceBuffer_.clear();
    voicePreSpeechBuffer_.clear();
}

void ChatWindow::submitVoiceRecording(const QString &path)
{
    if (!client_ || path.isEmpty())
        return;
    voiceTranscribing_ = true;
    setVoiceStatus(QStringLiteral("Transcribing voice..."), QStringLiteral("#7cdbff"));
    client_->postMultipartFile(
        QStringLiteral("/api/chat/voice/transcribe"),
        QStringLiteral("file"),
        path,
        QMap<QString, QString>{
            {QStringLiteral("prefer_local"), preferLocalVoice() ? QStringLiteral("true") : QStringLiteral("false")},
        },
        [this](const ApiResponse &response) {
            voiceTranscribing_ = false;
            if (!response.ok) {
                setVoiceStatus(QStringLiteral("Transcription failed: %1").arg(response.errorString), QStringLiteral("#ff6b9d"));
                maybeRestartConversation();
                return;
            }
            const QJsonObject object = response.json.object();
            const QString transcript = object.value(QStringLiteral("transcript")).toString().trimmed();
            const QJsonObject voiceInput = object.value(QStringLiteral("voice_input")).toObject();
            if (transcript.isEmpty()) {
                setVoiceStatus(QStringLiteral("No transcript was returned."), QStringLiteral("#ffaa00"));
                maybeRestartConversation();
                return;
            }
            if (transcriptNeedsReview(transcript)) {
                holdVoiceTranscriptForReview(transcript);
                return;
            }
            sendVoiceTranscript(transcript, voiceInput);
        });
}

bool ChatWindow::transcriptNeedsReview(const QString &transcript)
{
    const QString simplified = transcript.simplified();
    if (simplified.isEmpty())
        return false;
    if (simplified.size() > 700)
        return true;

    const QStringList words = simplified.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (words.size() > 120)
        return true;

    QHash<QString, int> sentenceCounts;
    const QStringList sentences = simplified.split(QRegularExpression(QStringLiteral("[.!?]+")), Qt::SkipEmptyParts);
    for (const QString &sentence : sentences) {
        const QString key = sentence.simplified().toLower();
        if (key.split(QLatin1Char(' '), Qt::SkipEmptyParts).size() < 5)
            continue;
        const int count = sentenceCounts.value(key) + 1;
        sentenceCounts.insert(key, count);
        if (count >= 3)
            return true;
    }

    QHash<QString, int> windowCounts;
    constexpr int windowSize = 6;
    for (int i = 0; i + windowSize <= words.size(); ++i) {
        QStringList window;
        window.reserve(windowSize);
        for (int j = 0; j < windowSize; ++j)
            window.append(words.at(i + j).toLower());
        const QString key = window.join(QLatin1Char(' '));
        const int count = windowCounts.value(key) + 1;
        windowCounts.insert(key, count);
        if (count >= 4)
            return true;
    }
    return false;
}

void ChatWindow::holdVoiceTranscriptForReview(const QString &transcript)
{
    conversationRestartBlocked_ = true;
    if (voiceConversation_)
        voiceConversation_->setChecked(false);
    if (composer_) {
        const QString existing = composer_->toPlainText().trimmed();
        if (existing.isEmpty())
            composer_->setPlainText(transcript);
        else
            composer_->setPlainText(existing + QStringLiteral("\n\n[Held voice transcript]\n") + transcript);
    }
    setVoiceStatus(QStringLiteral("Voice transcript held for review. Edit and press Send if intentional."), QStringLiteral("#ffaa00"));
}

void ChatWindow::sendVoiceTranscript(const QString &transcript, const QJsonObject &voiceInput)
{
    const VoiceTranscriptDecision decision = classifyVoiceTranscript(
        transcript,
        wakeKeyword(),
        wakeKeywordEnabled(),
        voiceConversationActive_);

    if (decision.activateConversation)
        voiceConversationActive_ = true;
    if (decision.deactivateConversation)
        voiceConversationActive_ = false;

    if (decision.action == VoiceTranscriptAction::IgnoreUntilWake) {
        setVoiceStatus(decision.statusText, QStringLiteral("#8ea2b4"));
        maybeRestartConversation();
        return;
    }
    if (decision.action == VoiceTranscriptAction::WakeOnly) {
        setVoiceStatus(decision.statusText, QStringLiteral("#00d4aa"));
        maybeRestartConversation();
        return;
    }
    if (decision.action == VoiceTranscriptAction::EndConversation) {
        setVoiceStatus(decision.statusText, QStringLiteral("#8ea2b4"));
        conversationRestartBlocked_ = false;
        maybeRestartConversation();
        return;
    }

    const QString message = decision.message.trimmed().isEmpty() ? transcript.trimmed() : decision.message.trimmed();
    QJsonObject payload;
    if (!sessionId_.isEmpty())
        payload.insert(QStringLiteral("session_id"), sessionId_);
    payload.insert(QStringLiteral("message"), message);
    payload.insert(QStringLiteral("voice_input"), voiceInput);
    payload.insert(QStringLiteral("speak_response"), voiceAutoSpeak_ && voiceAutoSpeak_->isChecked());
    payload.insert(QStringLiteral("voice_prefer_local"), preferLocalVoice());
    payload.insert(QStringLiteral("voice_expressive"), voiceExpressive_ && voiceExpressive_->isChecked());

    QJsonObject operatorMeta;
    operatorMeta.insert(QStringLiteral("voice_input"), voiceInput);
    sendMessagePayload(payload, message, operatorMeta);
}

void ChatWindow::playVoiceOutput(const QJsonObject &voiceOutput)
{
    const QString url = voiceOutput.value(QStringLiteral("url")).toString();
    if (!voicePlayer_ || url.isEmpty()) {
        maybeRestartConversation();
        return;
    }
    voicePlaying_ = true;
    setVoiceStatus(QStringLiteral("Speaking reply via %1...").arg(voiceOutput.value(QStringLiteral("provider")).toString(QStringLiteral("voice"))), QStringLiteral("#00d4aa"));
    voicePlayer_->setSource(client_ ? client_->buildUrl(url) : QUrl(url));
    voicePlayer_->play();
    QTimer::singleShot(250, this, [this]() {
        if (voicePlaying_)
            startBargeInMonitor();
    });
}

void ChatWindow::stopVoicePlayback()
{
    if (!voicePlayer_)
        return;
    voicePlayer_->stop();
    voicePlaying_ = false;
}

void ChatWindow::setVoiceStatus(const QString &text, const QString &color)
{
    voiceStatusText_ = text;
    if (!voiceStatus_)
        return;
    voiceStatus_->setText(text);
    if (!color.isEmpty())
        voiceStatus_->setStyleSheet(QStringLiteral("color:%1;").arg(color));
}

bool ChatWindow::preferLocalVoice() const
{
    if (!voiceMode_)
        return true;
    const QVariant value = voiceMode_->currentData();
    return value.isValid() ? value.toBool() : true;
}

bool ChatWindow::wakeKeywordEnabled() const
{
    return voiceWakeEnabled_ && voiceWakeEnabled_->isChecked() && !wakeKeyword().isEmpty();
}

QString ChatWindow::wakeKeyword() const
{
    if (!voiceWakeKeyword_)
        return QStringLiteral("Bulma");
    const QString configured = voiceWakeKeyword_->text().trimmed();
    return configured.isEmpty() ? QStringLiteral("Bulma") : configured;
}

bool ChatWindow::chunkContainsSpeech(const QByteArray &chunk) const
{
    const int threshold = environmentInt("OPENCAS_MANAGER_SPEECH_RMS_THRESHOLD", 650);
    const QAudioFormat::SampleFormat format = voiceFormat_.sampleFormat();
    const int bytes = sampleBytes(format);
    if (chunk.isEmpty() || bytes <= 0)
        return false;

    double sumSquares = 0.0;
    int samples = 0;
    const char *data = chunk.constData();
    const int size = chunk.size();
    if (format == QAudioFormat::Int16) {
        samples = size / 2;
        const auto *values = reinterpret_cast<const qint16 *>(data);
        for (int i = 0; i < samples; ++i) {
            const double sample = values[i];
            sumSquares += sample * sample;
        }
    } else if (format == QAudioFormat::UInt8) {
        samples = size;
        const auto *values = reinterpret_cast<const quint8 *>(data);
        for (int i = 0; i < samples; ++i) {
            const double sample = static_cast<int>(values[i]) - 128;
            sumSquares += sample * sample;
        }
    } else if (format == QAudioFormat::Int32) {
        samples = size / 4;
        const auto *values = reinterpret_cast<const qint32 *>(data);
        for (int i = 0; i < samples; ++i) {
            const double sample = values[i] / 65536.0;
            sumSquares += sample * sample;
        }
    } else if (format == QAudioFormat::Float) {
        samples = size / 4;
        const auto *values = reinterpret_cast<const float *>(data);
        for (int i = 0; i < samples; ++i) {
            const double sample = values[i] * 32768.0;
            sumSquares += sample * sample;
        }
    }
    if (samples <= 0)
        return false;
    const double rms = std::sqrt(sumSquares / samples);
    return rms >= threshold;
}

int ChatWindow::audioBytesForMilliseconds(int milliseconds) const
{
    const int bytes = sampleBytes(voiceFormat_.sampleFormat());
    if (milliseconds <= 0 || bytes <= 0 || voiceFormat_.sampleRate() <= 0 || voiceFormat_.channelCount() <= 0)
        return 0;
    return (voiceFormat_.sampleRate() * voiceFormat_.channelCount() * bytes * milliseconds) / 1000;
}

bool ChatWindow::writeVoiceWavFile(const QString &path, const QByteArray &pcm) const
{
    if (path.isEmpty() || pcm.isEmpty())
        return false;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;

    const int bytes = sampleBytes(voiceFormat_.sampleFormat());
    if (bytes <= 0)
        return false;
    const quint16 bitsPerSample = static_cast<quint16>(bytes * 8);
    const quint16 channels = static_cast<quint16>(std::max(1, voiceFormat_.channelCount()));
    const quint32 sampleRate = static_cast<quint32>(std::max(1, voiceFormat_.sampleRate()));
    const quint16 blockAlign = static_cast<quint16>(channels * bytes);
    const quint32 byteRate = sampleRate * blockAlign;
    const quint16 audioFormat = voiceFormat_.sampleFormat() == QAudioFormat::Float ? 3 : 1;
    const quint32 dataSize = static_cast<quint32>(pcm.size());

    QDataStream out(&file);
    out.setByteOrder(QDataStream::LittleEndian);
    file.write("RIFF", 4);
    out << static_cast<quint32>(36 + dataSize);
    file.write("WAVE", 4);
    file.write("fmt ", 4);
    out << static_cast<quint32>(16);
    out << audioFormat;
    out << channels;
    out << sampleRate;
    out << byteRate;
    out << blockAlign;
    out << bitsPerSample;
    file.write("data", 4);
    out << dataSize;
    file.write(pcm);
    return file.error() == QFile::NoError;
}

void ChatWindow::maybeRestartConversation()
{
    if (!voiceConversation_ || !voiceConversation_->isChecked() || conversationRestartBlocked_)
        return;
    if (voiceRecording_ || voiceMonitoringBargeIn_ || voiceTranscribing_ || voiceSending_ || voicePlaying_)
        return;
    QTimer::singleShot(650, this, [this]() {
        if (voiceConversation_ && voiceConversation_->isChecked() && !conversationRestartBlocked_)
            startVoiceRecording();
    });
}

void ChatWindow::populateModelCombo(QComboBox *combo, const QStringList &models, const QString &selected)
{
    if (!combo)
        return;
    combo->blockSignals(true);
    combo->clear();
    combo->addItems(models);
    if (!selected.isEmpty() && combo->findText(selected) < 0)
        combo->addItem(selected);
    const int index = combo->findText(selected);
    if (index >= 0)
        combo->setCurrentIndex(index);
    combo->blockSignals(false);
}

QJsonDocument ChatWindow::buildRoutingPayload() const
{
    const QString mode = routingMode_->currentText() == QStringLiteral("tiered") ? QStringLiteral("tiered") : QStringLiteral("single");
    const QString single = singleModel_->currentText();
    const QString standard = standardModel_->currentText().isEmpty() ? single : standardModel_->currentText();
    const QJsonObject routing{
        {QStringLiteral("mode"), mode},
        {QStringLiteral("single_model"), single},
        {QStringLiteral("light_model"), lightModel_->currentText().isEmpty() ? standard : lightModel_->currentText()},
        {QStringLiteral("standard_model"), standard},
        {QStringLiteral("high_model"), highModel_->currentText().isEmpty() ? standard : highModel_->currentText()},
        {QStringLiteral("extra_high_model"), extraHighModel_->currentText().isEmpty() ? highModel_->currentText() : extraHighModel_->currentText()},
        {QStringLiteral("single_reasoning_effort"), optionalStringValue(singleReasoning_->currentText())},
        {QStringLiteral("light_reasoning_effort"), optionalStringValue(lightReasoning_->currentText())},
        {QStringLiteral("standard_reasoning_effort"), optionalStringValue(standardReasoning_->currentText())},
        {QStringLiteral("high_reasoning_effort"), optionalStringValue(highReasoning_->currentText())},
        {QStringLiteral("extra_high_reasoning_effort"), optionalStringValue(extraHighReasoning_->currentText())},
        {QStringLiteral("auto_escalation"), autoEscalation_->isChecked()},
    };
    return QJsonDocument(QJsonObject{
        {QStringLiteral("default_llm_model"), mode == QStringLiteral("single") ? single : standard},
        {QStringLiteral("model_routing"), routing},
    });
}

QStringList ChatWindow::availableModels() const
{
    if (!modelIds_.isEmpty())
        return modelIds_;
    if (!defaultModel_.isEmpty())
        return QStringList{defaultModel_};
    return QStringList{QStringLiteral("kimi-coding/k2p5")};
}

QString ChatWindow::selectedSessionId() const
{
    QListWidgetItem *item = sessions_->currentItem();
    if (!item)
        return QString();
    return item->data(Qt::UserRole).toString();
}
