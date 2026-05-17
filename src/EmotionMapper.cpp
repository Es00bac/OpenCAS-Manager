#include "EmotionMapper.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QHash>

namespace {

QString normalizedToken(QString value)
{
    value = value.trimmed().toLower();
    value.replace(QLatin1Char('-'), QLatin1Char('_'));
    value.replace(QLatin1Char(' '), QLatin1Char('_'));
    return value;
}

const QHash<QString, QString> &directEmotionMap()
{
    static const QHash<QString, QString> map = {
        {QStringLiteral("joy"), QStringLiteral("joy")},
        {QStringLiteral("excited"), QStringLiteral("excited")},
        {QStringLiteral("playful"), QStringLiteral("playful")},
        {QStringLiteral("curious"), QStringLiteral("curious")},
        {QStringLiteral("focused"), QStringLiteral("focused")},
        {QStringLiteral("thoughtful"), QStringLiteral("thoughtful")},
        {QStringLiteral("concerned"), QStringLiteral("concerned")},
        {QStringLiteral("caring"), QStringLiteral("caring")},
        {QStringLiteral("apologetic"), QStringLiteral("apologetic")},
        {QStringLiteral("annoyed"), QStringLiteral("annoyed")},
        {QStringLiteral("proud"), QStringLiteral("proud")},
        {QStringLiteral("tired"), QStringLiteral("tired")},
        {QStringLiteral("determined"), QStringLiteral("determined")},
        {QStringLiteral("neutral"), QStringLiteral("neutral")},
        {QStringLiteral("surprised"), QStringLiteral("surprised")},
        {QStringLiteral("surprise"), QStringLiteral("surprised")},
        {QStringLiteral("trust"), QStringLiteral("caring")},
        {QStringLiteral("anticipation"), QStringLiteral("curious")},
        {QStringLiteral("fear"), QStringLiteral("anxious")},
        {QStringLiteral("sadness"), QStringLiteral("melancholy")},
        {QStringLiteral("sad"), QStringLiteral("melancholy")},
        {QStringLiteral("anger"), QStringLiteral("annoyed")},
        {QStringLiteral("angry"), QStringLiteral("annoyed")},
        {QStringLiteral("disgust"), QStringLiteral("concerned")},
        {QStringLiteral("confidence"), QStringLiteral("confident")},
        {QStringLiteral("confident"), QStringLiteral("confident")},
        {QStringLiteral("gratitude"), QStringLiteral("grateful")},
        {QStringLiteral("grateful"), QStringLiteral("grateful")},
        {QStringLiteral("hope"), QStringLiteral("hopeful")},
        {QStringLiteral("hopeful"), QStringLiteral("hopeful")},
        {QStringLiteral("anxiety"), QStringLiteral("anxious")},
        {QStringLiteral("anxious"), QStringLiteral("anxious")},
        {QStringLiteral("confusion"), QStringLiteral("confused")},
        {QStringLiteral("confused"), QStringLiteral("confused")},
    };
    return map;
}

QString expressionFromTag(const QString &tag)
{
    const QString normalized = normalizedToken(tag);
    if (normalized.isEmpty())
        return QString();

    const QHash<QString, QString> &direct = directEmotionMap();
    for (auto it = direct.constBegin(); it != direct.constEnd(); ++it) {
        if (normalized == it.key() || normalized.contains(it.key()))
            return it.value();
    }

    if (normalized.contains(QStringLiteral("continuity")) ||
        normalized.contains(QStringLiteral("pressure")) ||
        normalized.contains(QStringLiteral("warning")) ||
        normalized.contains(QStringLiteral("blocked")) ||
        normalized.contains(QStringLiteral("tension")) ||
        normalized.contains(QStringLiteral("uncertain"))) {
        return QStringLiteral("concerned");
    }
    if (normalized.contains(QStringLiteral("musubi")) ||
        normalized.contains(QStringLiteral("bond")) ||
        normalized.contains(QStringLiteral("safe")) ||
        normalized.contains(QStringLiteral("secure"))) {
        return QStringLiteral("caring");
    }
    if (normalized.contains(QStringLiteral("daydream")) ||
        normalized.contains(QStringLiteral("spark")) ||
        normalized.contains(QStringLiteral("creative")) ||
        normalized.contains(QStringLiteral("research"))) {
        return QStringLiteral("curious");
    }
    if (normalized.contains(QStringLiteral("flow")) ||
        normalized.contains(QStringLiteral("attention")) ||
        normalized.contains(QStringLiteral("locked"))) {
        return QStringLiteral("focused");
    }
    if (normalized.contains(QStringLiteral("commit")) ||
        normalized.contains(QStringLiteral("intent")) ||
        normalized.contains(QStringLiteral("resolve"))) {
        return QStringLiteral("determined");
    }
    if (normalized.contains(QStringLiteral("fatigue")) ||
        normalized.contains(QStringLiteral("rest"))) {
        return QStringLiteral("tired");
    }
    return QString();
}

QString titleCase(QString value)
{
    value = value.trimmed();
    if (value.isEmpty())
        return value;
    value.replace(QLatin1Char('_'), QLatin1Char(' '));
    value[0] = value[0].toUpper();
    return value;
}

} // namespace

QStringList expressionAssetNames()
{
    return {
        QStringLiteral("annoyed"),
        QStringLiteral("anxious"),
        QStringLiteral("apologetic"),
        QStringLiteral("caring"),
        QStringLiteral("concerned"),
        QStringLiteral("confident"),
        QStringLiteral("confused"),
        QStringLiteral("curious"),
        QStringLiteral("determined"),
        QStringLiteral("excited"),
        QStringLiteral("focused"),
        QStringLiteral("grateful"),
        QStringLiteral("hopeful"),
        QStringLiteral("joy"),
        QStringLiteral("melancholy"),
        QStringLiteral("neutral"),
        QStringLiteral("playful"),
        QStringLiteral("proud"),
        QStringLiteral("surprised"),
        QStringLiteral("thoughtful"),
        QStringLiteral("tired"),
    };
}

bool isExpressionAsset(const QString &name)
{
    return expressionAssetNames().contains(normalizedToken(name));
}

EmotionExpression mapEmotionExpression(const QString &primaryEmotion, const QString &somaticTag)
{
    EmotionExpression out;
    out.requestedEmotion = normalizedToken(primaryEmotion);
    out.requestedTag = normalizedToken(somaticTag);

    const QHash<QString, QString> &direct = directEmotionMap();
    if (!out.requestedEmotion.isEmpty() && direct.contains(out.requestedEmotion)) {
        out.expression = direct.value(out.requestedEmotion);
        out.exact = out.expression == out.requestedEmotion || isExpressionAsset(out.requestedEmotion);
        out.reason = out.exact
            ? QStringLiteral("exact emotion asset")
            : QStringLiteral("closest available expression for %1").arg(out.requestedEmotion);
    }

    if (out.expression.isEmpty()) {
        out.expression = expressionFromTag(out.requestedTag);
        if (!out.expression.isEmpty())
            out.reason = QStringLiteral("mapped from somatic tag");
    }

    if (out.expression.isEmpty()) {
        out.expression = QStringLiteral("neutral");
        out.reason = QStringLiteral("neutral fallback");
    }

    if (!isExpressionAsset(out.expression)) {
        out.expression = QStringLiteral("neutral");
        out.reason = QStringLiteral("asset missing; neutral fallback");
        out.exact = false;
    }

    out.label = titleCase(out.expression);
    out.accent = emotionAccentColor(out.expression).name(QColor::HexRgb);
    return out;
}

QString findEmotionAssetRoot()
{
    const QString envPath = QString::fromLocal8Bit(qgetenv("OPENCAS_MANAGER_EMOTION_ASSETS")).trimmed();
    const QString appDir = QCoreApplication::applicationDirPath();
    const QString cwd = QDir::currentPath();
    const QStringList candidates = {
        envPath,
        QDir(appDir).filePath(QStringLiteral("assets/emotions")),
        QDir(appDir).filePath(QStringLiteral("../assets/emotions")),
        QDir(appDir).filePath(QStringLiteral("../share/opencas-manager/assets/emotions")),
        QDir(cwd).filePath(QStringLiteral("assets/emotions")),
        QDir(cwd).filePath(QStringLiteral("../assets/emotions")),
    };

    for (const QString &candidate : candidates) {
        if (candidate.isEmpty())
            continue;
        QDir dir(candidate);
        if (dir.exists(QStringLiteral("neutral.png")))
            return dir.canonicalPath();
    }
    return QString();
}

QString emotionImagePath(const QString &assetRoot, const QString &expression)
{
    if (assetRoot.isEmpty())
        return QString();
    const QString normalized = isExpressionAsset(expression) ? normalizedToken(expression) : QStringLiteral("neutral");
    const QString path = QDir(assetRoot).filePath(normalized + QStringLiteral(".png"));
    return QFileInfo::exists(path) ? path : QString();
}

QString emotionTransitionPath(const QString &assetRoot, const QString &fromExpression, const QString &toExpression)
{
    if (assetRoot.isEmpty())
        return QString();
    const QString from = isExpressionAsset(fromExpression) ? normalizedToken(fromExpression) : QStringLiteral("neutral");
    const QString to = isExpressionAsset(toExpression) ? normalizedToken(toExpression) : QStringLiteral("neutral");
    if (from == to)
        return QString();
    const QString path = QDir(assetRoot).filePath(QStringLiteral("transitions/%1_to_%2.mp4").arg(from, to));
    return QFileInfo::exists(path) ? path : QString();
}

QColor emotionAccentColor(const QString &expression)
{
    const QString key = normalizedToken(expression);
    static const QHash<QString, QColor> colors = {
        {QStringLiteral("joy"), QColor(QStringLiteral("#00d4aa"))},
        {QStringLiteral("excited"), QColor(QStringLiteral("#7cdbff"))},
        {QStringLiteral("playful"), QColor(QStringLiteral("#b78cff"))},
        {QStringLiteral("curious"), QColor(QStringLiteral("#7cdbff"))},
        {QStringLiteral("focused"), QColor(QStringLiteral("#7c83ff"))},
        {QStringLiteral("thoughtful"), QColor(QStringLiteral("#8ea2b4"))},
        {QStringLiteral("concerned"), QColor(QStringLiteral("#ffaa00"))},
        {QStringLiteral("anxious"), QColor(QStringLiteral("#ff6b9d"))},
        {QStringLiteral("melancholy"), QColor(QStringLiteral("#7c83ff"))},
        {QStringLiteral("annoyed"), QColor(QStringLiteral("#ff6b9d"))},
        {QStringLiteral("tired"), QColor(QStringLiteral("#8ea2b4"))},
        {QStringLiteral("determined"), QColor(QStringLiteral("#00d4aa"))},
        {QStringLiteral("caring"), QColor(QStringLiteral("#00d4aa"))},
        {QStringLiteral("apologetic"), QColor(QStringLiteral("#ffaa00"))},
        {QStringLiteral("proud"), QColor(QStringLiteral("#00d4aa"))},
        {QStringLiteral("confident"), QColor(QStringLiteral("#00d4aa"))},
        {QStringLiteral("confused"), QColor(QStringLiteral("#ffaa00"))},
        {QStringLiteral("grateful"), QColor(QStringLiteral("#00d4aa"))},
        {QStringLiteral("hopeful"), QColor(QStringLiteral("#00d4aa"))},
        {QStringLiteral("surprised"), QColor(QStringLiteral("#7cdbff"))},
    };
    return colors.value(key, QColor(QStringLiteral("#8ea2b4")));
}
