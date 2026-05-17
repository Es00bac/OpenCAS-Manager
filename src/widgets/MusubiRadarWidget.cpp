#include "widgets/MusubiRadarWidget.h"
#include "Theme.h"

#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QtMath>

MusubiRadarWidget::MusubiRadarWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(200, 200);
    axes_ = {
        {QStringLiteral("trust"), QStringLiteral("Trust"), 0, 0, 0},
        {QStringLiteral("resonance"), QStringLiteral("Resonance"), 0, 0, 0},
        {QStringLiteral("presence"), QStringLiteral("Presence"), 0, 0, 0},
        {QStringLiteral("attunement"), QStringLiteral("Attunement"), 0, 0, 0},
    };

    animTimer_ = new QTimer(this);
    animTimer_->setInterval(30);
    connect(animTimer_, &QTimer::timeout, this, &MusubiRadarWidget::animateTick);
    animTimer_->start();
}

void MusubiRadarWidget::setData(const QJsonObject &musubi)
{
    const QJsonObject dimensions = musubi.value(QStringLiteral("dimensions")).toObject();
    const QJsonObject values = dimensions.isEmpty() ? musubi : dimensions;
    for (auto &axis : axes_) {
        axis.previous = axis.displayed;
        axis.current = values.value(axis.key).toDouble(axis.current);
    }
    compositeScore_ = musubi.value(QStringLiteral("composite")).toDouble(
        musubi.value(QStringLiteral("musubi")).toDouble(compositeScore_));
    update();
}

double MusubiRadarWidget::axisValueForTest(const QString &key) const
{
    for (const auto &axis : axes_) {
        if (axis.key == key)
            return axis.current;
    }
    return 0.0;
}

double MusubiRadarWidget::compositeScoreForTest() const
{
    return compositeScore_;
}

void MusubiRadarWidget::animateTick()
{
    animPhase_ += 0.02;
    if (animPhase_ > 1.0) animPhase_ -= 1.0;

    bool changed = false;
    for (auto &axis : axes_) {
        const double diff = axis.current - axis.displayed;
        if (qAbs(diff) > 0.001) {
            axis.displayed += diff * 0.12;
            changed = true;
        }
    }
    if (changed) update();
}

void MusubiRadarWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(Theme::panel));

    const int cx = width() / 2;
    const int cy = height() / 2;
    const double radius = qMin(width(), height()) * 0.35;
    const int n = axes_.size();

    // Grid rings
    p.setPen(QPen(QColor(Theme::line), 1));
    for (int ring = 1; ring <= 4; ++ring) {
        const double r = radius * ring / 4.0;
        p.drawEllipse(QPointF(cx, cy), r, r);
    }

    // Axis lines
    for (int i = 0; i < n; ++i) {
        const double angle = -M_PI / 2.0 + i * 2.0 * M_PI / n;
        const QPointF end(cx + std::cos(angle) * radius, cy + std::sin(angle) * radius);
        p.drawLine(QPointF(cx, cy), end);
    }

    // Ghost polygon (previous values)
    QPainterPath ghost;
    for (int i = 0; i < n; ++i) {
        const double angle = -M_PI / 2.0 + i * 2.0 * M_PI / n;
        const double r = radius * qBound(0.0, axes_[i].previous, 1.0);
        const QPointF pt(cx + std::cos(angle) * r, cy + std::sin(angle) * r);
        if (i == 0) ghost.moveTo(pt); else ghost.lineTo(pt);
    }
    ghost.closeSubpath();
    QColor ghostColor(Theme::muted);
    ghostColor.setAlpha(40);
    p.fillPath(ghost, ghostColor);

    // Current polygon
    QPainterPath poly;
    for (int i = 0; i < n; ++i) {
        const double angle = -M_PI / 2.0 + i * 2.0 * M_PI / n;
        const double r = radius * qBound(0.0, axes_[i].displayed, 1.0);
        const QPointF pt(cx + std::cos(angle) * r, cy + std::sin(angle) * r);
        if (i == 0) poly.moveTo(pt); else poly.lineTo(pt);
    }
    poly.closeSubpath();

    QColor fill(Theme::green);
    fill.setAlpha(60);
    p.fillPath(poly, fill);
    p.setPen(QPen(QColor(Theme::green), 2));
    p.drawPath(poly);

    // Dots and labels
    QFont smallFont = font();
    smallFont.setPointSize(qMax(7, smallFont.pointSize() - 2));
    p.setFont(smallFont);

    for (int i = 0; i < n; ++i) {
        const double angle = -M_PI / 2.0 + i * 2.0 * M_PI / n;
        const double r = radius * qBound(0.0, axes_[i].displayed, 1.0);
        const QPointF pt(cx + std::cos(angle) * r, cy + std::sin(angle) * r);

        p.setPen(Qt::NoPen);
        p.setBrush(QColor(Theme::green));
        p.drawEllipse(pt, 4, 4);

        const double labelR = radius + 18;
        const QPointF labelPt(cx + std::cos(angle) * labelR, cy + std::sin(angle) * labelR);
        p.setPen(QColor(Theme::fg));
        p.drawText(QRectF(labelPt.x() - 40, labelPt.y() - 10, 80, 20),
                   Qt::AlignCenter,
                   QStringLiteral("%1 %2").arg(axes_[i].label)
                       .arg(axes_[i].displayed, 0, 'f', 2));
    }

    // Composite score center
    QFont bigFont = font();
    bigFont.setPointSize(qMax(10, bigFont.pointSize()));
    bigFont.setBold(true);
    p.setFont(bigFont);
    p.setPen(QColor(Theme::fg));
    p.drawText(QRectF(cx - 30, cy - 12, 60, 24),
               Qt::AlignCenter,
               QStringLiteral("%1").arg(compositeScore_, 0, 'f', 2));

    // Title
    smallFont.setBold(true);
    p.setFont(smallFont);
    p.setPen(QColor(Theme::muted));
    p.drawText(QRectF(4, 4, width() - 8, 16), Qt::AlignLeft, QStringLiteral("Musubi Relational"));
}
