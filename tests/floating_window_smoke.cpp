#include "widgets/FloatingWindow.h"

#include <QApplication>
#include <QByteArray>
#include <QLabel>
#include <QMouseEvent>
#include <QPoint>

namespace {

bool closesFromRedButton()
{
    auto *content = new QLabel(QStringLiteral("content"));
    FloatingWindow window(content);
    window.resize(260, 160);

    bool closed = false;
    QObject::connect(&window, &FloatingWindow::closed, [&closed](FloatingWindow *) {
        closed = true;
    });

    const QPointF closePoint(15, 15);
    QMouseEvent press(QEvent::MouseButtonPress,
                      closePoint,
                      closePoint,
                      Qt::LeftButton,
                      Qt::LeftButton,
                      Qt::NoModifier);
    QApplication::sendEvent(&window, &press);

    return closed;
}

bool dragsFromTitlebar()
{
    auto *content = new QLabel(QStringLiteral("content"));
    FloatingWindow window(content);
    window.resize(260, 160);
    window.move(100, 100);
    window.show();
    QApplication::processEvents();

    const QPoint startPos = window.pos();
    const QPointF pressLocal(80, 10);
    const QPointF pressGlobal = QPointF(startPos) + pressLocal;
    QMouseEvent press(QEvent::MouseButtonPress,
                      pressLocal,
                      pressGlobal,
                      Qt::LeftButton,
                      Qt::LeftButton,
                      Qt::NoModifier);
    QApplication::sendEvent(&window, &press);

    const QPointF moveLocal(126, 32);
    const QPointF moveGlobal = QPointF(startPos) + moveLocal;
    QMouseEvent move(QEvent::MouseMove,
                     moveLocal,
                     moveGlobal,
                     Qt::NoButton,
                     Qt::LeftButton,
                     Qt::NoModifier);
    QApplication::sendEvent(&window, &move);

    QMouseEvent release(QEvent::MouseButtonRelease,
                        moveLocal,
                        moveGlobal,
                        Qt::LeftButton,
                        Qt::NoButton,
                        Qt::NoModifier);
    QApplication::sendEvent(&window, &release);

    return window.pos() != startPos;
}

} // namespace

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);

    if (!closesFromRedButton())
        return 2;
    if (!dragsFromTitlebar())
        return 3;

    return 0;
}

