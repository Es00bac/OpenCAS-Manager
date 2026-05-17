#pragma once

#include <QColor>
#include <QString>
#include <QStringList>

struct EmotionExpression {
    QString requestedEmotion;
    QString requestedTag;
    QString expression;
    QString label;
    QString accent;
    QString reason;
    bool exact = false;
};

QStringList expressionAssetNames();
bool isExpressionAsset(const QString &name);
EmotionExpression mapEmotionExpression(const QString &primaryEmotion, const QString &somaticTag = QString());
QString findEmotionAssetRoot();
QString emotionImagePath(const QString &assetRoot, const QString &expression);
QString emotionTransitionPath(const QString &assetRoot, const QString &fromExpression, const QString &toExpression);
QColor emotionAccentColor(const QString &expression);
