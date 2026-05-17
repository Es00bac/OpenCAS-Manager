#include "widgets/SomaticGaugeWidget.h"
#include "Theme.h"

#include <QPainter>
#include <QTimer>
#include <QtMath>

SomaticGaugeWidget::SomaticGaugeWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(200, 160);
    gauges_ = {
        {QStringLiteral("energy"), QStringLiteral("Energy"), 0.5, 0.5, 0, 1, true},
        {QStringLiteral("focus"), QStringLiteral("Focus"), 0.5, 0.5, 0, 1, true},
        {QStringLiteral("tension"), QStringLiteral("Tension"), 0.0, 0.0, 0, 1, false},
        {QStringLiteral("valence"), QStringLiteral("Valence"), 0.0, 0.0, -1, 1, true},
    };

    animTimer_ = new QTimer(this);
    animTimer_->setInterval(30);
    connect(animTimer_, &QTimer::timeout, this, &SomaticGaugeWidget::animateTick);
    animTimer_->start();
}

void SomaticGaugeWidget::setData(const QJsonObject &somatic)
{
    for (auto &g : gauges_) {
        if (somatic.contains(g.key)) {
            g.value = somatic.value(g.key).toDouble();
        } else if (g.key == QStringLiteral("energy") && somatic.contains(QStringLiteral("fatigue"))) {
            g.value = 1.0 - qBound(0.0, somatic.value(QStringLiteral("fatigue")).toDouble(), 1.0);
        }
    }
    update();
}

double SomaticGaugeWidget::gaugeValueForTest(const QString &key) const
{
    for (const auto &g : gauges_) {
        if (g.key == key)
            return g.value;
    }
    return 0.0;
}

void SomaticGaugeWidget::animateTick()
{
    bool changed = false;
    for (auto &g : gauges_) {
        const double diff = g.value - g.displayed;
        if (qAbs(diff) > 0.001) {
            g.displayed += diff * 0.1;
            changed = true;
        }
    }
    if (changed) update();
}

void SomaticGaugeWidget::paintEvent(QPaintEvent *)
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
    p.drawText(QRectF(4, 4, width() - 8, 16), Qt::AlignLeft, QStringLiteral("Somatic State"));

    const int cols = qMin(gauges_.size(), 4);
    const double gaugeW = (width() - 20.0) / cols;
    const double gaugeH = height() - 40.0;
    const double gaugeR = qMin(gaugeW, gaugeH) * 0.38;

    for (int i = 0; i < gauges_.size(); ++i) {
        const auto &g = gauges_[i];
        const double cx = 10 + gaugeW * i + gaugeW / 2.0;
        const double cy = 30 + gaugeH / 2.0;

        // Background arc (270 degrees, from 135 to 405)
        const double startAngle = 135.0;
        const double spanAngle = 270.0;

        // Color zone arcs
        QPen arcPen(QColor(Theme::line), gaugeR * 0.18, Qt::SolidLine, Qt::RoundCap);
        p.setPen(arcPen);
        p.drawArc(QRectF(cx - gaugeR, cy - gaugeR, gaugeR * 2, gaugeR * 2),
                  static_cast<int>(startAngle * 16), static_cast<int>(spanAngle * 16));

        const QColor lowColor = g.highIsGood ? QColor(Theme::red) : QColor(Theme::green);
        const QColor midColor = QColor(Theme::amber);
        const QColor highColor = g.highIsGood ? QColor(Theme::green) : QColor(Theme::red);

        // Zone arcs are oriented per variable. Energy/focus/valence improve as
        // they rise; tension is riskier as it rises.
        arcPen.setColor(lowColor);
        arcPen.setWidth(gaugeR * 0.18);
        p.setPen(arcPen);
        p.drawArc(QRectF(cx - gaugeR, cy - gaugeR, gaugeR * 2, gaugeR * 2),
                  static_cast<int>(startAngle * 16), static_cast<int>(spanAngle * 0.25 * 16));

        arcPen.setColor(midColor);
        p.setPen(arcPen);
        p.drawArc(QRectF(cx - gaugeR, cy - gaugeR, gaugeR * 2, gaugeR * 2),
                  static_cast<int>((startAngle + spanAngle * 0.25) * 16),
                  static_cast<int>(spanAngle * 0.25 * 16));

        arcPen.setColor(highColor);
        p.setPen(arcPen);
        p.drawArc(QRectF(cx - gaugeR, cy - gaugeR, gaugeR * 2, gaugeR * 2),
                  static_cast<int>((startAngle + spanAngle * 0.5) * 16),
                  static_cast<int>(spanAngle * 0.5 * 16));

        // Needle
        const double normalized = (g.displayed - g.min) / (g.max - g.min);
        const double needleAngle = qDegreesToRadians(startAngle + spanAngle * normalized);
        const double needleLen = gaugeR * 0.85;

        p.setPen(QPen(QColor(Theme::fg), 2.5, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(cx, cy),
                   QPointF(cx + std::cos(needleAngle) * needleLen,
                           cy - std::sin(needleAngle) * needleLen));

        // Center dot
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(Theme::fg));
        p.drawEllipse(QPointF(cx, cy), 3, 3);

        // Value text
        QFont valFont = font();
        valFont.setPointSize(qMax(8, valFont.pointSize() - 1));
        valFont.setBold(true);
        p.setFont(valFont);
        p.setPen(QColor(Theme::fg));
        p.drawText(QRectF(cx - 30, cy + gaugeR * 0.3, 60, 20),
                   Qt::AlignCenter, QStringLiteral("%1").arg(g.displayed, 0, 'f', 2));

        // Label
        titleFont.setBold(false);
        p.setFont(titleFont);
        p.setPen(QColor(Theme::muted));
        p.drawText(QRectF(cx - 50, cy + gaugeR + 6, 100, 16),
                   Qt::AlignCenter, g.label);
    }
}
