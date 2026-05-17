#include "widgets/EmotionFaceWindow.h"

#include "ApiClient.h"
#include "EmotionMapper.h"
#include "Theme.h"
#include "widgets/EmotionAvatarWidget.h"
#include "widgets/RadarChartWidget.h"

#include <QDateTime>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QImage>
#include <QJsonObject>
#include <QLabel>
#include <QMediaPlayer>
#include <QPainter>
#include <QPaintEvent>
#include <QProgressBar>
#include <QPushButton>
#include <QStackedLayout>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QVideoFrame>
#include <QVideoSink>

#include <algorithm>
#include <cmath>

class VideoFrameWidget : public QWidget {
public:
    explicit VideoFrameWidget(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setMinimumSize(260, 260);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    void setFrame(const QVideoFrame &frame)
    {
        image_ = frame.toImage();
        update();
    }

    void clearFrame()
    {
        image_ = QImage();
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);

        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.fillRect(rect(), QColor(Theme::bg));
        if (image_.isNull())
            return;

        QSize scaled = image_.size();
        scaled.scale(size(), Qt::KeepAspectRatio);
        const QRect target((width() - scaled.width()) / 2,
                           (height() - scaled.height()) / 2,
                           scaled.width(),
                           scaled.height());
        painter.drawImage(target, image_);
    }

private:
    QImage image_;
};

namespace {

double numberValue(const QJsonObject &object, const QString &key, double fallback = 0.0)
{
    const QJsonValue value = object.value(key);
    return value.isDouble() ? value.toDouble() : fallback;
}

QString fmt(double value)
{
    return QString::number(value, 'f', 2);
}

double clamp01(double value)
{
    return std::max(0.0, std::min(1.0, value));
}

double signedToUnit(double value)
{
    return clamp01((std::max(-1.0, std::min(1.0, value)) + 1.0) / 2.0);
}

QStringList transitionSequence(const QString &assetRoot, const QString &fromExpression, const QString &toExpression)
{
    if (assetRoot.isEmpty() || fromExpression == toExpression)
        return {};
    const QString direct = emotionTransitionPath(assetRoot, fromExpression, toExpression);
    if (!direct.isEmpty())
        return {direct};
    if (fromExpression != QStringLiteral("neutral") && toExpression != QStringLiteral("neutral")) {
        QStringList paths;
        const QString out = emotionTransitionPath(assetRoot, fromExpression, QStringLiteral("neutral"));
        const QString in = emotionTransitionPath(assetRoot, QStringLiteral("neutral"), toExpression);
        if (!out.isEmpty())
            paths << out;
        if (!in.isEmpty())
            paths << in;
        return paths;
    }
    return {};
}

} // namespace

EmotionFaceWindow::EmotionFaceWindow(ApiClient *client, QWidget *parent)
    : QWidget(parent), client_(client), timer_(new QTimer(this))
{
    assetRoot_ = findEmotionAssetRoot();

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    auto *header = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("Live Expression"), this);
    title->setObjectName(QStringLiteral("SectionLabel"));
    auto *refreshButton = new QPushButton(QStringLiteral("Refresh"), this);
    connect(refreshButton, &QPushButton::clicked, this, &EmotionFaceWindow::refresh);
    header->addWidget(title);
    header->addStretch(1);
    header->addWidget(refreshButton);
    root->addLayout(header);

    status_ = new QLabel(QStringLiteral("Waiting for somatic state..."), this);
    status_->setObjectName(QStringLiteral("MutedLabel"));
    status_->setWordWrap(true);
    root->addWidget(status_);

    auto *main = new QHBoxLayout;
    auto *avatarHost = new QWidget(this);
    avatarStack_ = new QStackedLayout(avatarHost);
    avatarStack_->setContentsMargins(0, 0, 0, 0);
    avatar_ = new EmotionAvatarWidget(avatarHost);
    transitionVideo_ = new VideoFrameWidget(avatarHost);
    avatarStack_->addWidget(avatar_);
    avatarStack_->addWidget(transitionVideo_);
    avatarStack_->setCurrentWidget(avatar_);
    main->addWidget(avatarHost, 3);

    transitionPlayer_ = new QMediaPlayer(this);
    transitionSink_ = new QVideoSink(this);
    transitionPlayer_->setVideoSink(transitionSink_);
    connect(transitionSink_, &QVideoSink::videoFrameChanged, transitionVideo_, &VideoFrameWidget::setFrame);
    connect(transitionPlayer_, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        if (status == QMediaPlayer::EndOfMedia)
            playNextTransition();
    });
    connect(transitionPlayer_, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString &) {
        finishTransition();
    });

    auto *side = new QVBoxLayout;
    emotion_ = new QLabel(QStringLiteral("neutral"), this);
    emotion_->setObjectName(QStringLiteral("TitleLabel"));
    source_ = new QLabel(QStringLiteral("primary: neutral"), this);
    source_->setObjectName(QStringLiteral("MutedLabel"));
    source_->setWordWrap(true);
    assetStatus_ = new QLabel(assetRoot_.isEmpty()
                                  ? QStringLiteral("Expression assets not found.")
                                  : QStringLiteral("Assets: %1").arg(assetRoot_),
                              this);
    assetStatus_->setObjectName(QStringLiteral("MutedLabel"));
    assetStatus_->setWordWrap(true);
    side->addWidget(emotion_);
    side->addWidget(source_);
    side->addWidget(assetStatus_);

    somaticRadar_ = new RadarChartWidget(this);
    somaticRadar_->setTitle(QStringLiteral("Somatic Shape"));
    somaticRadar_->setMinimumHeight(210);
    side->addWidget(somaticRadar_, 1);

    auto *metrics = new QGroupBox(QStringLiteral("Somatic Vitals"), this);
    auto *metricsLayout = new QVBoxLayout(metrics);
    metricsLayout->setSpacing(7);
    metricsLayout->addWidget(metricRow(QStringLiteral("Valence"), &valence_, &valenceLabel_, true));
    metricsLayout->addWidget(metricRow(QStringLiteral("Arousal"), &arousal_, &arousalLabel_));
    metricsLayout->addWidget(metricRow(QStringLiteral("Energy"), &energy_, &energyLabel_));
    metricsLayout->addWidget(metricRow(QStringLiteral("Focus"), &focus_, &focusLabel_));
    metricsLayout->addWidget(metricRow(QStringLiteral("Tension"), &tension_, &tensionLabel_));
    metricsLayout->addWidget(metricRow(QStringLiteral("Fatigue"), &fatigue_, &fatigueLabel_));
    metricsLayout->addWidget(metricRow(QStringLiteral("Certainty"), &certainty_, &certaintyLabel_));
    side->addWidget(metrics);
    side->addStretch(1);
    main->addLayout(side, 2);
    root->addLayout(main, 1);

    avatar_->setExpression(emotionImagePath(assetRoot_, QStringLiteral("neutral")), QStringLiteral("Neutral"), emotionAccentColor(QStringLiteral("neutral")));

    timer_->setInterval(3000);
    connect(timer_, &QTimer::timeout, this, &EmotionFaceWindow::refresh);
    timer_->start();
    QTimer::singleShot(0, this, &EmotionFaceWindow::refresh);
}

void EmotionFaceWindow::applySomaticForTest(const QJsonDocument &document)
{
    applySomatic(document.object());
}

QString EmotionFaceWindow::currentExpressionForTest() const
{
    return currentExpression_;
}

QString EmotionFaceWindow::statusTextForTest() const
{
    return statusText_;
}

QString EmotionFaceWindow::assetRootForTest() const
{
    return assetRoot_;
}

bool EmotionFaceWindow::hasAvatarPixmapForTest() const
{
    return avatar_ && avatar_->hasPixmapForTest();
}

bool EmotionFaceWindow::usesNativeVideoSurfaceForTest() const
{
    return false;
}

int EmotionFaceWindow::radarAxisCountForTest() const
{
    return somaticRadar_ ? somaticRadar_->axisCountForTest() : 0;
}

double EmotionFaceWindow::radarValueForTest(const QString &label) const
{
    return somaticRadar_ ? somaticRadar_->valueForTest(label) : 0.0;
}

void EmotionFaceWindow::refresh()
{
    if (!client_)
        return;
    client_->get(QStringLiteral("/api/identity/somatic"), [this](const ApiResponse &response) {
        if (!response.ok) {
            statusText_ = QStringLiteral("Expression offline: %1").arg(response.errorString);
            status_->setText(statusText_);
            return;
        }
        applySomatic(response.json.object());
    });
}

void EmotionFaceWindow::applySomatic(const QJsonObject &somatic)
{
    const QString primary = somatic.value(QStringLiteral("primary_emotion")).toString();
    const QString tag = somatic.value(QStringLiteral("somatic_tag")).toString();
    const EmotionExpression mapped = mapEmotionExpression(primary, tag);
    const QColor accent(mapped.accent);
    setExpressionDisplay(mapped.expression, emotionImagePath(assetRoot_, mapped.expression), mapped.label, accent);
    emotion_->setText(mapped.label);
    emotion_->setStyleSheet(QStringLiteral("color:%1;").arg(mapped.accent));
    source_->setText(QStringLiteral("primary: %1  tag: %2  display: %3\n%4")
                         .arg(primary.isEmpty() ? QStringLiteral("neutral") : primary,
                              tag.isEmpty() ? QStringLiteral("-") : tag,
                              mapped.expression,
                              mapped.reason));

    const QString stale = staleText(somatic.value(QStringLiteral("updated_at")).toString());
    statusText_ = QStringLiteral("%1 expression is live from somatic state%2")
                      .arg(mapped.label, stale.isEmpty() ? QString() : QStringLiteral(" - %1").arg(stale));
    status_->setText(statusText_);

    setMetric(valence_, valenceLabel_, numberValue(somatic, QStringLiteral("valence")), true);
    setMetric(arousal_, arousalLabel_, numberValue(somatic, QStringLiteral("arousal")));
    setMetric(energy_, energyLabel_, numberValue(somatic, QStringLiteral("energy")));
    setMetric(focus_, focusLabel_, numberValue(somatic, QStringLiteral("focus")));
    setMetric(tension_, tensionLabel_, numberValue(somatic, QStringLiteral("tension")));
    setMetric(fatigue_, fatigueLabel_, numberValue(somatic, QStringLiteral("fatigue")));
    setMetric(certainty_, certaintyLabel_, numberValue(somatic, QStringLiteral("certainty")));

    if (somaticRadar_) {
        somaticRadar_->setAccent(accent);
        somaticRadar_->setAxes({
            {QStringLiteral("Valence"), signedToUnit(numberValue(somatic, QStringLiteral("valence")))},
            {QStringLiteral("Arousal"), clamp01(numberValue(somatic, QStringLiteral("arousal")))},
            {QStringLiteral("Energy"), clamp01(numberValue(somatic, QStringLiteral("energy")))},
            {QStringLiteral("Focus"), clamp01(numberValue(somatic, QStringLiteral("focus")))},
            {QStringLiteral("Tension"), clamp01(numberValue(somatic, QStringLiteral("tension")))},
            {QStringLiteral("Fatigue"), clamp01(numberValue(somatic, QStringLiteral("fatigue")))},
            {QStringLiteral("Certainty"), clamp01(numberValue(somatic, QStringLiteral("certainty")))},
        });
    }
}

void EmotionFaceWindow::setExpressionDisplay(const QString &expression, const QString &imagePath, const QString &label, const QColor &accent)
{
    const QString previous = currentExpression_;
    currentExpression_ = expression;
    pendingImagePath_ = imagePath;
    pendingLabel_ = label;
    pendingAccent_ = accent;

    const bool offscreen = QGuiApplication::platformName() == QStringLiteral("offscreen") ||
                           QGuiApplication::platformName() == QStringLiteral("minimal");
    transitionQueue_ = offscreen ? QStringList() : transitionSequence(assetRoot_, previous, expression);
    if (transitionQueue_.isEmpty()) {
        finishTransition();
        return;
    }
    playNextTransition();
}

void EmotionFaceWindow::playNextTransition()
{
    if (!transitionPlayer_ || !avatarStack_ || !transitionVideo_ || transitionQueue_.isEmpty()) {
        finishTransition();
        return;
    }
    const QString next = transitionQueue_.takeFirst();
    transitionVideo_->clearFrame();
    avatarStack_->setCurrentWidget(transitionVideo_);
    transitionPlayer_->setSource(QUrl::fromLocalFile(next));
    transitionPlayer_->play();
}

void EmotionFaceWindow::finishTransition()
{
    if (transitionPlayer_)
        transitionPlayer_->stop();
    if (transitionVideo_)
        transitionVideo_->clearFrame();
    if (avatar_)
        avatar_->setExpression(pendingImagePath_, pendingLabel_, pendingAccent_);
    if (avatarStack_ && avatar_)
        avatarStack_->setCurrentWidget(avatar_);
    transitionQueue_.clear();
}

void EmotionFaceWindow::setMetric(QProgressBar *bar, QLabel *label, double value, bool signedValue)
{
    if (!bar || !label)
        return;
    const double clamped = signedValue
        ? std::max(-1.0, std::min(1.0, value))
        : std::max(0.0, std::min(1.0, value));
    const int percent = signedValue
        ? static_cast<int>(std::round((clamped + 1.0) * 50.0))
        : static_cast<int>(std::round(clamped * 100.0));
    bar->setValue(percent);
    label->setText(fmt(value));
}

QWidget *EmotionFaceWindow::metricRow(const QString &name, QProgressBar **barOut, QLabel **labelOut, bool signedValue)
{
    auto *row = new QWidget(this);
    auto *layout = new QGridLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setHorizontalSpacing(8);
    auto *nameLabel = new QLabel(name, row);
    nameLabel->setObjectName(QStringLiteral("MutedLabel"));
    auto *bar = new QProgressBar(row);
    bar->setRange(0, 100);
    bar->setTextVisible(false);
    bar->setFixedHeight(9);
    bar->setToolTip(signedValue ? QStringLiteral("-1 to +1") : QStringLiteral("0 to 1"));
    auto *valueLabel = new QLabel(QStringLiteral("0.00"), row);
    valueLabel->setMinimumWidth(42);
    valueLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    layout->addWidget(nameLabel, 0, 0);
    layout->addWidget(bar, 0, 1);
    layout->addWidget(valueLabel, 0, 2);
    *barOut = bar;
    *labelOut = valueLabel;
    return row;
}

QString EmotionFaceWindow::staleText(const QString &updatedAt) const
{
    if (updatedAt.isEmpty())
        return QString();
    QDateTime ts = QDateTime::fromString(updatedAt, Qt::ISODateWithMs);
    if (!ts.isValid())
        ts = QDateTime::fromString(updatedAt, Qt::ISODate);
    if (!ts.isValid())
        return QString();
    const qint64 age = ts.secsTo(QDateTime::currentDateTimeUtc());
    if (age > 120)
        return QStringLiteral("stale %1s").arg(age);
    return QStringLiteral("updated %1s ago").arg(qMax<qint64>(0, age));
}
