#include "widgets/ConsolidationRiverWidget.h"
#include "Theme.h"

#include <QJsonArray>
#include <QDate>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QWheelEvent>
#include <QtMath>

ConsolidationRiverWidget::ConsolidationRiverWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(200, 140);

    animTimer_ = new QTimer(this);
    animTimer_->setInterval(30);
    connect(animTimer_, &QTimer::timeout, this, &ConsolidationRiverWidget::animateTick);
    animTimer_->start();
}

void ConsolidationRiverWidget::setEpisodeData(const QJsonObject &data)
{
    const QJsonArray episodes = data.value(QStringLiteral("episodes")).toArray();
    bins_.clear();
    binEpisodes(episodes);
    update();
}

void ConsolidationRiverWidget::setDaydreamSummary(const QJsonObject &data)
{
    binReflections(data);
    update();
}

void ConsolidationRiverWidget::binEpisodes(const QJsonArray &episodes)
{
    for (const QJsonValue &v : episodes) {
        const QJsonObject ep = v.toObject();
        const QString date = ep.value(QStringLiteral("created_at")).toString().left(10);
        if (date.isEmpty()) continue;
        const QString kind = ep.value(QStringLiteral("kind")).toString();

        bool found = false;
        for (auto &bin : bins_) {
            if (bin.date == date) {
                found = true;
                if (kind.contains(QStringLiteral("memory")) || kind.contains(QStringLiteral("distill")))
                    bin.memories++;
                else if (kind.contains(QStringLiteral("proposal")) || kind.contains(QStringLiteral("context")))
                    bin.proposals++;
                else
                    bin.episodes++;
                break;
            }
        }
        if (!found) {
            TimeBin bin;
            bin.date = date;
            if (kind.contains(QStringLiteral("memory")) || kind.contains(QStringLiteral("distill")))
                bin.memories++;
            else if (kind.contains(QStringLiteral("proposal")) || kind.contains(QStringLiteral("context")))
                bin.proposals++;
            else
                bin.episodes++;
            bins_.append(bin);
        }
    }
    std::sort(bins_.begin(), bins_.end(),
              [](const TimeBin &a, const TimeBin &b) { return a.date < b.date; });
}

void ConsolidationRiverWidget::binReflections(const QJsonObject &summary)
{
    QJsonValue reflectionsValue = summary.value(QStringLiteral("recent_reflections"));
    const int recentReflections = reflectionsValue.isArray()
        ? reflectionsValue.toArray().size()
        : reflectionsValue.toInt();
    if (recentReflections > 0) {
        if (bins_.isEmpty()) {
            TimeBin bin;
            bin.date = QDate::currentDate().toString(Qt::ISODate);
            bins_.append(bin);
        }
        bins_.last().reflections = recentReflections;
    }
}

int ConsolidationRiverWidget::binCountForTest() const
{
    return bins_.size();
}

void ConsolidationRiverWidget::animateTick()
{
    animPhase_ += 0.01;
    if (animPhase_ > 1.0) animPhase_ -= 1.0;
    update();
}

void ConsolidationRiverWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(Theme::panel));

    QFont titleFont = font();
    titleFont.setPointSize(qMax(7, titleFont.pointSize() - 2));
    titleFont.setBold(true);
    p.setFont(titleFont);
    p.setPen(QColor(Theme::muted));
    p.drawText(QRectF(4, 4, width() - 8, 16), Qt::AlignLeft, QStringLiteral("Consolidation River"));

    if (bins_.size() < 2) {
        p.setPen(QColor(Theme::muted));
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("Waiting for time-series data..."));
        return;
    }

    const double leftM = 10;
    const double topM = 24;
    const double bottomM = 20;
    const double rightM = 10;
    const double chartW = width() - leftM - rightM;
    const double chartH = height() - topM - bottomM;

    // Find max total for scaling
    int maxTotal = 1;
    for (const auto &bin : bins_) {
        maxTotal = qMax(maxTotal, bin.episodes + bin.memories + bin.proposals + bin.reflections);
    }

    // Stack order (bottom to top): episodes, memories, proposals, reflections
    struct Layer {
        QString name;
        QColor color;
        std::function<int(const TimeBin &)> getValue;
    };
    const QVector<Layer> layers = {
        {QStringLiteral("Episodes"), QColor(0x00, 0xd4, 0xaa, 180),
         [](const TimeBin &b) { return b.episodes; }},
        {QStringLiteral("Memories"), QColor(0xff, 0xaa, 0x00, 180),
         [](const TimeBin &b) { return b.memories; }},
        {QStringLiteral("Proposals"), QColor(0x22, 0xd3, 0xee, 180),
         [](const TimeBin &b) { return b.proposals; }},
        {QStringLiteral("Reflections"), QColor(0x7c, 0x83, 0xff, 180),
         [](const TimeBin &b) { return b.reflections; }},
    };

    const double barW = chartW / bins_.size();
    const double wave = qSin(animPhase_ * M_PI * 2) * 2.0;

    for (int li = 0; li < layers.size(); ++li) {
        QPainterPath path;
        double cumulative = 0;
        QVector<double> tops;

        // Build top edge
        for (int i = 0; i < bins_.size(); ++i) {
            double prevCum = cumulative;
            for (int j = 0; j <= li; ++j)
                cumulative = prevCum + layers[j].getValue(bins_[i]);

            const double x = leftM + i * barW + barW / 2;
            const double y = topM + chartH - (cumulative / maxTotal) * chartH + wave * (i % 2 ? 1 : -1) * 0.3;
            tops.append(y);
            if (i == 0) path.moveTo(x, y);
            else path.lineTo(x, y);
        }

        // Close along bottom edge (previous layer's top or baseline)
        for (int i = bins_.size() - 1; i >= 0; --i) {
            double bottomCum = 0;
            for (int j = 0; j < li; ++j)
                bottomCum += layers[j].getValue(bins_[i]);

            const double x = leftM + i * barW + barW / 2;
            const double y = topM + chartH - (bottomCum / maxTotal) * chartH;
            path.lineTo(x, y);
        }
        path.closeSubpath();

        p.fillPath(path, layers[li].color);
        p.setPen(QPen(layers[li].color.lighter(120), 1));
        p.drawPath(path);
    }

    // Date labels
    QFont smallFont = font();
    smallFont.setPointSize(qMax(6, smallFont.pointSize() - 3));
    p.setFont(smallFont);
    p.setPen(QColor(Theme::muted));
    const int labelStep = qMax(1, static_cast<int>(bins_.size() / 5));
    for (int i = 0; i < bins_.size(); i += labelStep) {
        const double x = leftM + i * barW;
        p.drawText(QRectF(x, height() - bottomM, barW * 2, bottomM),
                   Qt::AlignLeft, bins_[i].date.mid(5));
    }
}

void ConsolidationRiverWidget::wheelEvent(QWheelEvent *event)
{
    const double step = event->angleDelta().y() > 0 ? 1.15 : 0.87;
    zoom_ = qBound(0.5, zoom_ * step, 4.0);
    update();
}

void ConsolidationRiverWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        panning_ = true;
        lastMouse_ = event->pos();
    }
}

void ConsolidationRiverWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (panning_) {
        xOffset_ += event->pos().x() - lastMouse_.x();
        lastMouse_ = event->pos();
        update();
    }
}

void ConsolidationRiverWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) panning_ = false;
}
