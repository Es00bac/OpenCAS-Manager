#include "widgets/EmotionAvatarWidget.h"

#include "Theme.h"

#include <QImageReader>
#include <QPainter>
#include <QPaintEvent>
#include <QSizePolicy>
#include <QTimer>

#include <cmath>

EmotionAvatarWidget::EmotionAvatarWidget(QWidget *parent)
    : QWidget(parent), timer_(new QTimer(this))
{
    setMinimumSize(260, 260);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    timer_->setInterval(33);
    connect(timer_, &QTimer::timeout, this, [this]() {
        phase_ += 0.055;
        if (phase_ > 1000.0)
            phase_ = 0.0;
        if (fade_ < 1.0)
            fade_ = qMin<qreal>(1.0, fade_ + 0.07);
        update();
    });
    timer_->start();
}

void EmotionAvatarWidget::setExpression(const QString &imagePath, const QString &label, const QColor &accent)
{
    QImage next;
    if (!imagePath.isEmpty()) {
        QImageReader reader(imagePath);
        reader.setAutoTransform(true);
        next = reader.read();
    }
    if (!next.isNull() && next.cacheKey() != image_.cacheKey()) {
        previousImage_ = image_;
        image_ = next;
        fade_ = previousImage_.isNull() ? 1.0 : 0.0;
    } else if (image_.isNull()) {
        image_ = next;
    }
    label_ = label.isEmpty() ? QStringLiteral("Neutral") : label;
    accent_ = accent.isValid() ? accent : QColor(QStringLiteral("#8ea2b4"));
    update();
}

QString EmotionAvatarWidget::expressionLabelForTest() const
{
    return label_;
}

bool EmotionAvatarWidget::hasPixmapForTest() const
{
    return !image_.isNull();
}

void EmotionAvatarWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), QColor(Theme::bg));

    const int side = qMin(width(), height()) - 28;
    const int x = (width() - side) / 2;
    const int y = (height() - side) / 2;
    const QRect avatarRect(x, y, side, side);

    QColor glow = accent_;
    glow.setAlpha(48 + static_cast<int>((std::sin(phase_) + 1.0) * 34.0));
    painter.setPen(Qt::NoPen);
    painter.setBrush(glow);
    painter.drawEllipse(avatarRect.adjusted(-8, -8, 8, 8));

    painter.setPen(QPen(accent_, 2));
    painter.setBrush(QColor(Theme::panel));
    painter.drawRoundedRect(avatarRect.adjusted(-4, -4, 4, 4), 12, 12);

    const QRect imageRect = avatarRect.adjusted(6, 6, -6, -6);
    auto drawExpression = [&](const QImage &image, qreal opacity) {
        if (image.isNull())
            return;
        painter.save();
        painter.setOpacity(opacity);
        const qreal bob = std::sin(phase_ * 0.72) * 2.5;
        const QRectF target = QRectF(imageRect).translated(0.0, bob);
        painter.drawImage(target, image);
        painter.restore();
    };

    if (!previousImage_.isNull() && fade_ < 1.0)
        drawExpression(previousImage_, 1.0 - fade_);
    drawExpression(image_, fade_);

    if (image_.isNull()) {
        painter.setPen(accent_);
        QFont f = painter.font();
        f.setBold(true);
        f.setPointSize(18);
        painter.setFont(f);
        painter.drawText(imageRect, Qt::AlignCenter, label_);
    }

    painter.setPen(QPen(QColor(255, 255, 255, 26), 1));
    const int scanY = imageRect.top() + static_cast<int>(std::fmod(phase_ * 36.0, qMax(1, imageRect.height())));
    painter.drawLine(imageRect.left() + 8, scanY, imageRect.right() - 8, scanY);

    painter.setPen(QPen(accent_, 1));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(avatarRect.adjusted(1, 1, -1, -1), 10, 10);
}
