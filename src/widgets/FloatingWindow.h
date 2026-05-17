#pragma once

#include <QWidget>

class FloatingWindow : public QWidget {
    Q_OBJECT
public:
    explicit FloatingWindow(QWidget *content, QWidget *parent = nullptr);
    ~FloatingWindow() override;

    QWidget *content() const;
    QWidget *takeContent();
    QString chromeTitle() const;
    void setChromeTitle(const QString &title);

signals:
    void closed(FloatingWindow *window);

protected:
    void closeEvent(QCloseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    QRectF closeButtonRect() const;
    Qt::Edges hitTestResizeEdges(const QPointF &position) const;
    void layoutContent();
    void updateResizeCursor(Qt::Edges edges);

    QWidget *content_ = nullptr;
    QString title_;
    QPoint dragOffset_;
    QPoint resizeStartGlobal_;
    QRect resizeStartGeometry_;
    Qt::Edges resizeEdges_;
    bool dragging_ = false;
    bool resizing_ = false;
};

