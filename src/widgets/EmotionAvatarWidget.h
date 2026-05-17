#pragma once

#include <QColor>
#include <QImage>
#include <QWidget>

class QTimer;

class EmotionAvatarWidget : public QWidget {
    Q_OBJECT
public:
    explicit EmotionAvatarWidget(QWidget *parent = nullptr);

    void setExpression(const QString &imagePath, const QString &label, const QColor &accent);
    QString expressionLabelForTest() const;
    bool hasPixmapForTest() const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QTimer *timer_ = nullptr;
    QImage image_;
    QImage previousImage_;
    QString label_ = QStringLiteral("Neutral");
    QColor accent_ = QColor(QStringLiteral("#8ea2b4"));
    qreal phase_ = 0.0;
    qreal fade_ = 1.0;
};
