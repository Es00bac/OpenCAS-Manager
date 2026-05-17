#include "widgets/CreativeLadderWidget.h"
#include "Theme.h"

#include <QJsonArray>
#include <QPainter>
#include <QTimer>
#include <QtMath>

namespace {

int stageIndexForValue(const QJsonValue &value)
{
    if (value.isDouble())
        return value.toInt();
    const QString stage = value.toString().toLower().replace(QChar('_'), QChar('-'));
    if (stage.contains(QStringLiteral("spark")))
        return 0;
    if (stage.contains(QStringLiteral("note")) || stage.contains(QStringLiteral("memory")) || stage.contains(QStringLiteral("proposal")))
        return 1;
    if (stage.contains(QStringLiteral("artifact")))
        return 2;
    if (stage.contains(QStringLiteral("micro")))
        return 3;
    if (stage.contains(QStringLiteral("project")))
        return 4;
    if (stage.contains(QStringLiteral("stream")) || stage.contains(QStringLiteral("portfolio")))
        return 5;
    return 1;
}

QString titleForWorkItem(const QJsonObject &obj)
{
    QString title = obj.value(QStringLiteral("title")).toString();
    if (title.isEmpty())
        title = obj.value(QStringLiteral("content_preview")).toString(
            obj.value(QStringLiteral("summary")).toString(
                obj.value(QStringLiteral("content")).toString()));
    return title;
}

}

CreativeLadderWidget::CreativeLadderWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(200, 200);
    stages_ = {
        {QStringLiteral("Spark"), 0, QColor(QStringLiteral("#ff6b9d"))},
        {QStringLiteral("Note"), 0, QColor(QStringLiteral("#ffaa00"))},
        {QStringLiteral("Artifact"), 0, QColor(QStringLiteral("#7c83ff"))},
        {QStringLiteral("Micro-task"), 0, QColor(QStringLiteral("#22d3ee"))},
        {QStringLiteral("Project"), 0, QColor(QStringLiteral("#00d4aa"))},
        {QStringLiteral("Work Stream"), 0, QColor(QStringLiteral("#58d7ff"))},
    };

    animTimer_ = new QTimer(this);
    animTimer_->setInterval(30);
    connect(animTimer_, &QTimer::timeout, this, &CreativeLadderWidget::animateTick);
    animTimer_->start();
}

void CreativeLadderWidget::setPromotions(const QJsonObject &data)
{
    items_.clear();
    for (auto &s : stages_) s.count = 0;

    QJsonArray promos = data.value(QStringLiteral("promotions")).toArray();
    if (promos.isEmpty())
        promos = data.value(QStringLiteral("work_items")).toArray();
    for (const QJsonValue &v : promos) {
        const QJsonObject obj = v.toObject();
        WorkItem item;
        item.id = obj.value(QStringLiteral("work_id")).toString();
        item.title = titleForWorkItem(obj);
        item.stage = obj.contains(QStringLiteral("target_stage"))
            ? stageIndexForValue(obj.value(QStringLiteral("target_stage")))
            : stageIndexForValue(obj.value(QStringLiteral("stage")));
        item.age = obj.value(QStringLiteral("age_days")).toDouble();
        if (item.stage >= 0 && item.stage < stages_.size())
            stages_[item.stage].count++;
        items_.append(item);
    }
    const QJsonArray proposals = data.value(QStringLiteral("context_proposals")).toArray();
    for (const QJsonValue &v : proposals) {
        const QJsonObject obj = v.toObject();
        WorkItem item;
        item.id = obj.value(QStringLiteral("proposal_id")).toString();
        item.title = titleForWorkItem(obj);
        item.stage = 1;
        if (item.stage >= 0 && item.stage < stages_.size())
            stages_[item.stage].count++;
        items_.append(item);
    }
    update();
}

void CreativeLadderWidget::setSparks(const QJsonObject &data)
{
    QJsonArray sparks = data.value(QStringLiteral("sparks")).toArray();
    if (sparks.isEmpty())
        sparks = data.value(QStringLiteral("items")).toArray();
    if (!stages_.isEmpty())
        stages_[0].count += sparks.size();
    for (const QJsonValue &v : sparks) {
        const QJsonObject obj = v.toObject();
        WorkItem item;
        item.id = obj.value(QStringLiteral("spark_id")).toString();
        item.title = titleForWorkItem(obj);
        item.stage = 0;
        items_.append(item);
    }
    update();
}

int CreativeLadderWidget::stageCountForTest(const QString &stageName) const
{
    for (const auto &stage : stages_) {
        if (stage.name == stageName)
            return stage.count;
    }
    return 0;
}

int CreativeLadderWidget::totalItemCountForTest() const
{
    return items_.size();
}

void CreativeLadderWidget::animateTick()
{
    animPhase_ += 0.02;
    if (animPhase_ > 1.0) animPhase_ -= 1.0;
    update();
}

void CreativeLadderWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(Theme::panel));

    // Title
    QFont titleFont = font();
    titleFont.setPointSize(qMax(7, titleFont.pointSize() - 2));
    titleFont.setBold(true);
    p.setFont(titleFont);
    p.setPen(QColor(Theme::muted));
    p.drawText(QRectF(4, 4, width() - 8, 16), Qt::AlignLeft, QStringLiteral("Creative Ladder"));

    const int n = stages_.size();
    if (n == 0) return;

    const double margin = 24.0;
    const double stageH = (height() - margin * 2 - 20) / n;
    const double stageW = width() - 40;
    const double colX = 30.0;

    for (int i = 0; i < n; ++i) {
        const double y = margin + i * stageH;
        const QColor &col = stages_[i].color;

        // Stage background bar
        QColor bg = col;
        bg.setAlpha(25);
        p.setPen(Qt::NoPen);
        p.setBrush(bg);
        p.drawRoundedRect(QRectF(colX, y, stageW, stageH - 6), 4, 4);

        // Filled portion based on count
        const int maxCount = qMax(1, stages_[i].count);
        const double fillRatio = qBound(0.1, stages_[i].count / 10.0, 1.0);
        QColor fill = col;
        fill.setAlpha(80);
        p.setBrush(fill);
        p.drawRoundedRect(QRectF(colX, y, stageW * fillRatio, stageH - 6), 4, 4);

        // Connector arrow between stages
        if (i < n - 1) {
            const double arrowY = y + stageH - 3;
            p.setPen(QPen(QColor(Theme::muted), 1.5));
            p.drawLine(QPointF(colX + stageW / 2, arrowY),
                       QPointF(colX + stageW / 2, arrowY + 6));
            // Arrowhead
            p.drawLine(QPointF(colX + stageW / 2 - 4, arrowY + 2),
                       QPointF(colX + stageW / 2, arrowY + 6));
            p.drawLine(QPointF(colX + stageW / 2 + 4, arrowY + 2),
                       QPointF(colX + stageW / 2, arrowY + 6));
        }

        // Animated promotion particles
        const double pulse = 0.5 + 0.5 * qSin(animPhase_ * M_PI * 2.0 + i * 0.8);
        if (stages_[i].count > 0) {
            QColor particle = col;
            particle.setAlphaF(0.3 + pulse * 0.4);
            p.setPen(Qt::NoPen);
            p.setBrush(particle);
            for (int j = 0; j < qMin(stages_[i].count, 5); ++j) {
                const double px = colX + 12 + j * 14 + pulse * 4;
                p.drawEllipse(QPointF(px, y + (stageH - 6) / 2), 3, 3);
            }
        }

        // Stage label
        QFont labelFont = font();
        labelFont.setPointSize(qMax(7, labelFont.pointSize() - 2));
        p.setFont(labelFont);
        p.setPen(QColor(Theme::fg));
        p.drawText(QRectF(colX + 4, y + 2, stageW * 0.6, stageH - 10),
                   Qt::AlignLeft | Qt::AlignVCenter, stages_[i].name);

        // Count badge
        p.setPen(Qt::NoPen);
        QColor badgeCol = col;
        badgeCol.setAlpha(180);
        p.setBrush(badgeCol);
        const double badgeX = colX + stageW - 36;
        const double badgeY = y + (stageH - 6) / 2 - 8;
        p.drawRoundedRect(QRectF(badgeX, badgeY, 32, 16), 8, 8);
        p.setPen(QColor(QStringLiteral("#071018")));
        p.drawText(QRectF(badgeX, badgeY, 32, 16),
                   Qt::AlignCenter, QString::number(stages_[i].count));
    }
}
