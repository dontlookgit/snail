#pragma once

#include <QPointF>
#include <QRectF>
#include <QWidget>

class QScrollBar;
class QTableView;

// Retro beveled scrollbar from the confirmed reference. It is a sibling of the
// table view and drives the view's (hidden) native vertical scroll bar, so
// dragging, wheel scrolling and keyboard scrolling all remain functional.
// When the table fits (scroll range == 0), the handle is rendered as a full
// track placeholder between the two arrow buttons, matching the reference.
class RetroScrollBar : public QWidget {
    Q_OBJECT
public:
    explicit RetroScrollBar(QTableView *table, QWidget *parent = nullptr);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    QRectF arrowUpRect() const;
    QRectF arrowDownRect() const;
    QRectF trackRect() const;
    QRectF handleRect() const;
    bool hasOverflow() const;
    void scrollToPosition(int y);
    void pageBy(int direction);

    QTableView *m_table = nullptr;
    QScrollBar *m_scrollBar = nullptr;
    bool m_dragging = false;
    qreal m_dragOffset = 0.0;
    bool m_hoverHandle = false;
    bool m_hoverUp = false;
    bool m_hoverDown = false;
};
