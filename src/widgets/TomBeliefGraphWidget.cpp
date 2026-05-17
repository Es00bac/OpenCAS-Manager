#include "widgets/TomBeliefGraphWidget.h"
#include "Theme.h"

#include <QJsonArray>
#include <QMouseEvent>
#include <QPainter>
#include <QTimer>
#include <QtMath>

TomBeliefGraphWidget::TomBeliefGraphWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(200, 200);
    bounds_ = QRectF(-1.5, -1.5, 3.0, 3.0);

    animTimer_ = new QTimer(this);
    animTimer_->setInterval(30);
    connect(animTimer_, &QTimer::timeout, this, [this]() {
        animPhase_ += 0.015;
        if (animPhase_ > 1.0) animPhase_ -= 1.0;
        physicsTick();
        update();
    });
    animTimer_->start();
}

void TomBeliefGraphWidget::setData(const QJsonObject &tomSummary)
{
    beliefs_.clear();
    intentions_.clear();
    contradictions_.clear();
    beliefIndex_.clear();

    QJsonArray beliefsArr = tomSummary.value(QStringLiteral("beliefs")).toArray();
    if (beliefsArr.isEmpty())
        beliefsArr = tomSummary.value(QStringLiteral("recent_beliefs")).toArray();
    for (int i = 0; i < beliefsArr.size(); ++i) {
        const QJsonObject b = beliefsArr[i].toObject();
        BeliefNode node;
        node.id = b.value(QStringLiteral("belief_id")).toString();
        if (node.id.isEmpty()) node.id = QStringLiteral("b%1").arg(i);
        node.topic = b.value(QStringLiteral("topic")).toString(
            b.value(QStringLiteral("subject")).toString());
        node.content = b.value(QStringLiteral("content")).toString(
            b.value(QStringLiteral("predicate")).toString(
                b.value(QStringLiteral("object")).toString()));
        node.confidence = b.value(QStringLiteral("effective_confidence")).toDouble(
            b.value(QStringLiteral("confidence")).toDouble(0.5));
        node.category = b.value(QStringLiteral("category")).toString(
            b.value(QStringLiteral("subject")).toString(
                b.value(QStringLiteral("source_kind")).toString()));
        if (node.category.isEmpty()) node.category = node.topic;

        const uint hash = qHash(node.id);
        node.x = ((hash % 1000) / 1000.0 - 0.5) * 1.6;
        node.y = (((hash / 1000) % 1000) / 1000.0 - 0.5) * 1.6;
        node.vx = 0;
        node.vy = 0;

        beliefIndex_[node.id] = beliefs_.size();
        beliefs_.append(node);

        const QJsonArray contradictedBy = b.value(QStringLiteral("contradicted_by")).toArray();
        for (const QJsonValue &value : contradictedBy) {
            const QString other = value.toString();
            if (other.isEmpty())
                continue;
            Contradiction cont;
            cont.beliefA = node.id;
            cont.beliefB = other;
            cont.severity = 1.0 - node.confidence;
            contradictions_.append(cont);
        }
    }

    const QJsonArray contradArr = tomSummary.value(QStringLiteral("contradictions")).toArray();
    for (const QJsonValue &v : contradArr) {
        const QJsonObject c = v.toObject();
        Contradiction cont;
        cont.beliefA = c.value(QStringLiteral("belief_a")).toString();
        cont.beliefB = c.value(QStringLiteral("belief_b")).toString();
        cont.severity = c.value(QStringLiteral("severity")).toDouble(0.5);
        contradictions_.append(cont);
    }

    QJsonArray intentArr = tomSummary.value(QStringLiteral("intentions")).toArray();
    if (intentArr.isEmpty())
        intentArr = tomSummary.value(QStringLiteral("recent_intentions")).toArray();
    for (const QJsonValue &v : intentArr) {
        const QJsonObject i = v.toObject();
        IntentionCard card;
        card.id = i.value(QStringLiteral("intention_id")).toString();
        card.description = i.value(QStringLiteral("description")).toString(
            i.value(QStringLiteral("content")).toString(
                i.value(QStringLiteral("title")).toString()));
        card.status = i.value(QStringLiteral("status")).toString(QStringLiteral("pending"));
        intentions_.append(card);
    }
    update();
}

int TomBeliefGraphWidget::beliefCountForTest() const
{
    return beliefs_.size();
}

int TomBeliefGraphWidget::intentionCountForTest() const
{
    return intentions_.size();
}

int TomBeliefGraphWidget::contradictionCountForTest() const
{
    return contradictions_.size();
}

QPointF TomBeliefGraphWidget::beliefToView(const BeliefNode &node) const
{
    const double margin = 20.0;
    const double aw = qMax(1.0, width() - margin * 2);
    const double ah = qMax(1.0, height() - margin * 2);
    const double bx = bounds_.width() > 0 ? (node.x - bounds_.left()) / bounds_.width() : 0.5;
    const double by = bounds_.height() > 0 ? (node.y - bounds_.top()) / bounds_.height() : 0.5;
    return QPointF(margin + bx * aw, margin + (1.0 - by) * ah);
}

void TomBeliefGraphWidget::physicsTick()
{
    if (beliefs_.size() < 2) return;
    const double damping = 0.82;
    const double repulsion = 0.0004;
    const double centerPull = 0.01;

    for (auto &n : beliefs_) {
        n.vx *= damping;
        n.vy *= damping;
        n.vx += (0.0 - n.x) * centerPull;
        n.vy += (0.0 - n.y) * centerPull;
    }

    for (int i = 0; i < beliefs_.size(); ++i) {
        for (int j = i + 1; j < beliefs_.size(); ++j) {
            double dx = beliefs_[i].x - beliefs_[j].x;
            double dy = beliefs_[i].y - beliefs_[j].y;
            double d2 = dx * dx + dy * dy;
            if (d2 < 0.001) d2 = 0.001;
            if (d2 < 0.4) {
                double f = repulsion / d2;
                beliefs_[i].vx += dx * f;
                beliefs_[i].vy += dy * f;
                beliefs_[j].vx -= dx * f;
                beliefs_[j].vy -= dy * f;
            }
        }
    }

    for (auto &n : beliefs_) {
        double v = std::sqrt(n.vx * n.vx + n.vy * n.vy);
        if (v > 0.03) { n.vx *= 0.03 / v; n.vy *= 0.03 / v; }
        n.x += n.vx;
        n.y += n.vy;
    }

    // Update bounds
    if (beliefs_.isEmpty()) return;
    double minX = beliefs_[0].x, maxX = beliefs_[0].x;
    double minY = beliefs_[0].y, maxY = beliefs_[0].y;
    for (const auto &n : beliefs_) {
        minX = qMin(minX, n.x); maxX = qMax(maxX, n.x);
        minY = qMin(minY, n.y); maxY = qMax(maxY, n.y);
    }
    QRectF target(QPointF(minX - 0.3, minY - 0.3), QPointF(maxX + 0.3, maxY + 0.3));
    bounds_.setLeft(bounds_.left() + (target.left() - bounds_.left()) * 0.1);
    bounds_.setRight(bounds_.right() + (target.right() - bounds_.right()) * 0.1);
    bounds_.setTop(bounds_.top() + (target.top() - bounds_.top()) * 0.1);
    bounds_.setBottom(bounds_.bottom() + (target.bottom() - bounds_.bottom()) * 0.1);
}

void TomBeliefGraphWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(Theme::panel));

    // Title
    QFont smallFont = font();
    smallFont.setPointSize(qMax(7, smallFont.pointSize() - 2));
    smallFont.setBold(true);
    p.setFont(smallFont);
    p.setPen(QColor(Theme::muted));
    p.drawText(QRectF(4, 4, width() - 8, 16), Qt::AlignLeft, QStringLiteral("Theory of Mind"));

    if (beliefs_.isEmpty()) {
        p.setPen(QColor(Theme::muted));
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("No ToM data"));
        return;
    }

    // Contradiction edges (red dashed)
    for (const auto &c : contradictions_) {
        int ai = beliefIndex_.value(c.beliefA, -1);
        int bi = beliefIndex_.value(c.beliefB, -1);
        if (ai < 0 || bi < 0) continue;
        QColor col(Theme::red);
        col.setAlphaF(qBound(0.3, c.severity, 0.9));
        p.setPen(QPen(col, 1.5, Qt::DashLine));
        p.drawLine(beliefToView(beliefs_[ai]), beliefToView(beliefs_[bi]));
    }

    // Belief nodes
    static const QVector<QColor> catColors = {
        QColor(Theme::green), QColor(Theme::blue), QColor(Theme::amber),
        QColor(Theme::pink), QColor(QStringLiteral("#22d3ee")),
    };
    QHash<QString, int> catIdx;
    for (const auto &b : beliefs_) {
        QPointF pos = beliefToView(b);
        double r = 6.0 + b.confidence * 12.0;

        int ci = catIdx.value(b.category, -1);
        if (ci < 0) { ci = catIdx.size() % catColors.size(); catIdx[b.category] = ci; }
        QColor col = catColors[ci];

        // Glow
        col.setAlpha(35);
        p.setPen(Qt::NoPen);
        p.setBrush(col);
        p.drawEllipse(pos, r + 5, r + 5);

        col.setAlpha(220);
        p.setPen(QPen(QColor(QStringLiteral("#071018")), 1));
        p.setBrush(col);
        p.drawEllipse(pos, r, r);

        // Label
        smallFont.setBold(false);
        p.setFont(smallFont);
        p.setPen(QColor(Theme::fg));
        QString label = b.topic.isEmpty() ? b.id : b.topic;
        if (label.length() > 18) label = label.left(15) + QStringLiteral("...");
        p.drawText(QRectF(pos.x() - 50, pos.y() + r + 2, 100, 14), Qt::AlignCenter, label);
    }

    // Intention cards (bottom strip)
    if (!intentions_.isEmpty()) {
        const double cardH = 16;
        const double cardW = (width() - 16.0) / qMin(intentions_.size(), 5);
        for (int i = 0; i < qMin(intentions_.size(), 5); ++i) {
            const auto &intent = intentions_[i];
            const QRectF cardRect(8 + i * cardW, height() - cardH - 6, cardW - 4, cardH);
            QColor statusCol = intent.status == QStringLiteral("active")
                ? QColor(Theme::green) : intent.status == QStringLiteral("completed")
                ? QColor(Theme::amber) : QColor(Theme::muted);
            statusCol.setAlpha(50);
            p.setPen(QPen(statusCol, 1));
            p.setBrush(statusCol);
            p.drawRoundedRect(cardRect, 3, 3);
            p.setPen(QColor(Theme::fg));
            smallFont.setPointSize(qMax(6, smallFont.pointSize() - 1));
            p.setFont(smallFont);
            QString desc = intent.description;
            if (desc.length() > 20) desc = desc.left(17) + QStringLiteral("...");
            p.drawText(cardRect.adjusted(3, 0, -3, 0), Qt::AlignLeft | Qt::AlignVCenter, desc);
        }
    }

    // Stats
    p.setPen(QColor(Theme::muted));
    smallFont.setPointSize(qMax(7, smallFont.pointSize()));
    p.setFont(smallFont);
    p.drawText(QRectF(4, height() - 18, width() - 8, 14), Qt::AlignRight,
               QStringLiteral("%1 beliefs, %2 contradictions, %3 intentions")
                   .arg(beliefs_.size()).arg(contradictions_.size()).arg(intentions_.size()));
}
