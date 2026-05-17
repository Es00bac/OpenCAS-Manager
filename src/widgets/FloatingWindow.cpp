#include "widgets/FloatingWindow.h"

#include "Theme.h"

#include <QCloseEvent>
#include <QEvent>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QWindow>

namespace {
constexpr int kChromeHeight = 32;
constexpr qreal kCloseDiameter = 13.0;
constexpr qreal kCloseMarginLeft = 9.0;

bool canUseNativeWindowMove()
{
    const QString platform = QGuiApplication::platformName();
    return platform != QStringLiteral("offscreen") &&
           platform != QStringLiteral("minimal");
}
} // namespace

FloatingWindow::FloatingWindow(QWidget *content, QWidget *parent)
    : QWidget(parent), content_(content)
{
    setWindowFlags(Qt::FramelessWindowHint | Qt::Window);
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_TranslucentBackground);
    setMouseTracking(true);
    setMinimumSize(360, 260);
    resize(720, 520);

    if (content_) {
        content_->setParent(this);
        content_->show();
        layoutContent();
    }
}

FloatingWindow::~FloatingWindow() = default;

QWidget *FloatingWindow::content() const
{
    return content_;
}

QWidget *FloatingWindow::takeContent()
{
    QWidget *content = content_;
    content_ = nullptr;
    return content;
}

QString FloatingWindow::chromeTitle() const
{
    return title_;
}

void FloatingWindow::setChromeTitle(const QString &title)
{
    title_ = title;
    setWindowTitle(title);
    update();
}

void FloatingWindow::closeEvent(QCloseEvent *event)
{
    emit closed(this);
    QWidget::closeEvent(event);
}

void FloatingWindow::leaveEvent(QEvent *event)
{
    if (!dragging_ && !resizing_)
        unsetCursor();
    QWidget::leaveEvent(event);
}

void FloatingWindow::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }

    if (closeButtonRect().contains(event->position())) {
        event->accept();
        close();
        return;
    }

    resizeEdges_ = hitTestResizeEdges(event->position());
    if (!resizeEdges_.testFlag(Qt::TopEdge) && resizeEdges_) {
        if (canUseNativeWindowMove()) {
            if (QWindow *handle = windowHandle()) {
                if (handle->startSystemResize(resizeEdges_)) {
                    event->accept();
                    return;
                }
            }
        }

        resizing_ = true;
        resizeStartGlobal_ = event->globalPosition().toPoint();
        resizeStartGeometry_ = geometry();
        event->accept();
        return;
    }

    if (event->position().y() <= kChromeHeight) {
        if (canUseNativeWindowMove()) {
            if (QWindow *handle = windowHandle()) {
                if (handle->startSystemMove()) {
                    event->accept();
                    return;
                }
            }
        }

        dragging_ = true;
        dragOffset_ = event->globalPosition().toPoint() - pos();
        event->accept();
        return;
    }

    QWidget::mousePressEvent(event);
}

void FloatingWindow::mouseMoveEvent(QMouseEvent *event)
{
    if (resizing_) {
        const QPoint delta = event->globalPosition().toPoint() - resizeStartGlobal_;
        QRect next = resizeStartGeometry_;

        if (resizeEdges_.testFlag(Qt::LeftEdge))
            next.setLeft(next.left() + delta.x());
        if (resizeEdges_.testFlag(Qt::RightEdge))
            next.setRight(next.right() + delta.x());
        if (resizeEdges_.testFlag(Qt::BottomEdge))
            next.setBottom(next.bottom() + delta.y());

        const QSize min = minimumSize();
        if (next.width() < min.width()) {
            if (resizeEdges_.testFlag(Qt::LeftEdge))
                next.setLeft(next.right() - min.width());
            else
                next.setRight(next.left() + min.width());
        }
        if (next.height() < min.height())
            next.setBottom(next.top() + min.height());

        setGeometry(next);
        event->accept();
        return;
    }

    if (dragging_) {
        move(event->globalPosition().toPoint() - dragOffset_);
        event->accept();
        return;
    }

    updateResizeCursor(hitTestResizeEdges(event->position()));
    QWidget::mouseMoveEvent(event);
}

void FloatingWindow::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        dragging_ = false;
        resizing_ = false;
        resizeEdges_ = {};
        updateResizeCursor(hitTestResizeEdges(event->position()));
    }
    QWidget::mouseReleaseEvent(event);
}

void FloatingWindow::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.fillRect(rect(), QColor(Theme::bg));
    painter.fillRect(QRect(0, 0, width(), kChromeHeight), QColor(Theme::chrome));
    painter.setPen(QColor(Theme::line));
    painter.drawRect(rect().adjusted(0, 0, -1, -1));
    painter.drawLine(0, kChromeHeight - 1, width(), kChromeHeight - 1);

    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor(QStringLiteral("#8a1f2d")), 1));
    painter.setBrush(QColor(Theme::red));
    painter.drawEllipse(closeButtonRect());

    const QString title = title_.isEmpty() ? windowTitle() : title_;
    if (!title.isEmpty()) {
        QFont titleFont = font();
        if (titleFont.pointSize() <= 0)
            titleFont.setPointSize(10);
        titleFont.setBold(true);
        painter.setFont(titleFont);
        painter.setPen(QColor(Theme::fg));
        const QRect titleRect(32, 0, qMax(0, width() - 46), kChromeHeight);
        const QString elided =
            QFontMetrics(titleFont).elidedText(title, Qt::ElideRight, titleRect.width());
        painter.drawText(titleRect, Qt::AlignVCenter | Qt::AlignLeft, elided);
    }
}

void FloatingWindow::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    layoutContent();
}

QRectF FloatingWindow::closeButtonRect() const
{
    return QRectF(kCloseMarginLeft,
                  (kChromeHeight - kCloseDiameter) / 2.0,
                  kCloseDiameter,
                  kCloseDiameter);
}

Qt::Edges FloatingWindow::hitTestResizeEdges(const QPointF &position) const
{
    constexpr int margin = 8;
    Qt::Edges edges;

    if (position.x() <= margin)
        edges |= Qt::LeftEdge;
    else if (position.x() >= width() - margin)
        edges |= Qt::RightEdge;

    if (position.y() >= height() - margin)
        edges |= Qt::BottomEdge;

    return edges;
}

void FloatingWindow::layoutContent()
{
    if (!content_)
        return;

    content_->setGeometry(1, kChromeHeight,
                          qMax(0, width() - 2),
                          qMax(0, height() - kChromeHeight - 1));
}

void FloatingWindow::updateResizeCursor(Qt::Edges edges)
{
    if (edges.testFlag(Qt::BottomEdge) && edges.testFlag(Qt::LeftEdge)) {
        setCursor(Qt::SizeBDiagCursor);
    } else if (edges.testFlag(Qt::BottomEdge) && edges.testFlag(Qt::RightEdge)) {
        setCursor(Qt::SizeFDiagCursor);
    } else if (edges.testFlag(Qt::LeftEdge) || edges.testFlag(Qt::RightEdge)) {
        setCursor(Qt::SizeHorCursor);
    } else if (edges.testFlag(Qt::BottomEdge)) {
        setCursor(Qt::SizeVerCursor);
    } else {
        unsetCursor();
    }
}

