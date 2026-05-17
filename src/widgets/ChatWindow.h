#pragma once

#include <QByteArray>
#include <QAudioFormat>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <QWidget>

class ApiClient;
class QCheckBox;
class QComboBox;
class QIODevice;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QAudioInput;
class QAudioSource;
class QAudioOutput;
class QMediaCaptureSession;
class QMediaPlayer;
class QMediaRecorder;
class QPlainTextEdit;
class QPushButton;
class QTextEdit;

class ChatWindow : public QWidget {
    Q_OBJECT
public:
    explicit ChatWindow(ApiClient *client, QWidget *parent = nullptr);

    void applyRoutingForTest(const QJsonDocument &document);
    void applyContextSummaryForTest(const QJsonDocument &document);
    bool hasModelSelectorForTest() const;
    int availableModelCountForTest() const;
    QString selectedChatModelForTest() const;
    QString somaticSignalTextForTest() const;
    QString somaticSignalStyleForTest() const;
    bool hasVoiceControlsForTest() const;
    QString voiceStatusTextForTest() const;
    void applyVoiceStatusForTest(const QJsonDocument &document);
    bool voiceTranscriptNeedsReviewForTest(const QString &transcript) const;
    QJsonDocument routingPayloadForTest() const;

private:
    void loadRoutingConfig();
    void applyRoutingConfig(const QJsonDocument &document, const QByteArray &body);
    void saveRoutingConfig();
    void applyChatRoutingMode();
    void refreshSessions();
    void createSession();
    void loadHistory(const QString &sessionId);
    void loadContextSummary();
    void applyContextSummary(const QJsonDocument &document, const QByteArray &body);
    void sendMessage();
    void sendMessagePayload(QJsonObject payload, const QString &operatorText, const QJsonObject &operatorMeta = QJsonObject());
    void renderHistory(const QJsonArray &messages);
    void appendTranscriptLine(const QString &role,
                              const QString &content,
                              const QString &createdAt = QString(),
                              const QJsonObject &meta = QJsonObject(),
                              const QJsonObject &somatic = QJsonObject());
    void applySomaticSignal(const QJsonObject &somatic);
    void loadVoiceStatus();
    void applyVoiceStatus(const QJsonDocument &document, const QByteArray &body);
    void toggleVoiceRecording();
    void startVoiceRecording();
    void stopVoiceRecording();
    void stopVoice();
    void handleVoiceAudioReady();
    void finalizeVoiceRecording(bool submit);
    void stopVoiceAudioSource();
    void startBargeInMonitor();
    void stopBargeInMonitor();
    void submitVoiceRecording(const QString &path);
    void sendVoiceTranscript(const QString &transcript, const QJsonObject &voiceInput);
    void holdVoiceTranscriptForReview(const QString &transcript);
    void playVoiceOutput(const QJsonObject &voiceOutput);
    void stopVoicePlayback();
    void setVoiceStatus(const QString &text, const QString &color = QString());
    bool preferLocalVoice() const;
    bool wakeKeywordEnabled() const;
    QString wakeKeyword() const;
    void maybeRestartConversation();
    bool chunkContainsSpeech(const QByteArray &chunk) const;
    int audioBytesForMilliseconds(int milliseconds) const;
    bool writeVoiceWavFile(const QString &path, const QByteArray &pcm) const;
    void populateModelCombo(QComboBox *combo, const QStringList &models, const QString &selected);
    QJsonDocument buildRoutingPayload() const;
    QStringList availableModels() const;
    QString selectedSessionId() const;
    static bool transcriptNeedsReview(const QString &transcript);

    ApiClient *client_ = nullptr;
    QLabel *routingStatus_ = nullptr;
    QLabel *somaticBadge_ = nullptr;
    QComboBox *routingMode_ = nullptr;
    QCheckBox *autoEscalation_ = nullptr;
    QComboBox *singleModel_ = nullptr;
    QComboBox *lightModel_ = nullptr;
    QComboBox *standardModel_ = nullptr;
    QComboBox *highModel_ = nullptr;
    QComboBox *extraHighModel_ = nullptr;
    QComboBox *singleReasoning_ = nullptr;
    QComboBox *lightReasoning_ = nullptr;
    QComboBox *standardReasoning_ = nullptr;
    QComboBox *highReasoning_ = nullptr;
    QComboBox *extraHighReasoning_ = nullptr;
    QListWidget *sessions_ = nullptr;
    QTextEdit *history_ = nullptr;
    QTextEdit *context_ = nullptr;
    QPlainTextEdit *composer_ = nullptr;
    QPushButton *voiceRecord_ = nullptr;
    QPushButton *voiceStop_ = nullptr;
    QLabel *voiceStatus_ = nullptr;
    QComboBox *voiceMode_ = nullptr;
    QCheckBox *voiceAutoSpeak_ = nullptr;
    QCheckBox *voiceExpressive_ = nullptr;
    QCheckBox *voiceConversation_ = nullptr;
    QCheckBox *voiceWakeEnabled_ = nullptr;
    QLineEdit *voiceWakeKeyword_ = nullptr;
    QMediaCaptureSession *captureSession_ = nullptr;
    QAudioInput *audioInput_ = nullptr;
    QMediaRecorder *recorder_ = nullptr;
    QAudioSource *voiceSource_ = nullptr;
    QIODevice *voiceDevice_ = nullptr;
    QAudioFormat voiceFormat_;
    QMediaPlayer *voicePlayer_ = nullptr;
    QAudioOutput *voiceOutput_ = nullptr;
    QStringList modelIds_;
    QString defaultModel_;
    QString somaticSignalText_;
    QString somaticSignalStyle_;
    QString voiceStatusText_;
    QString recordingPath_;
    QString sessionId_;
    QByteArray voiceBuffer_;
    QByteArray voicePreSpeechBuffer_;
    qint64 voiceLastSpeechMs_ = 0;
    qint64 voiceBargeInArmedMs_ = 0;
    bool voiceRecording_ = false;
    bool voiceSpeechDetected_ = false;
    bool voiceMonitoringBargeIn_ = false;
    bool voiceConversationActive_ = false;
    bool voiceTranscribing_ = false;
    bool voiceSending_ = false;
    bool voicePlaying_ = false;
    bool voiceServicesAvailable_ = false;
    bool conversationRestartBlocked_ = false;
    bool sessionsRequestInFlight_ = false;
    bool historyRequestInFlight_ = false;
    bool contextRequestInFlight_ = false;
    bool voiceStatusRequestInFlight_ = false;
};
