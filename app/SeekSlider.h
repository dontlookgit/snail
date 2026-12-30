#pragma once

#include <QSlider>

// SeekSlider is a click-anywhere seek bar. While the user drags, the window
// ignores engine position updates so the thumb never fights the pointer.
class SeekSlider : public QSlider {
    Q_OBJECT
public:
    explicit SeekSlider(QWidget *parent = nullptr);

    bool isDragging() const { return m_dragging; }

signals:
    void seekRequested(int positionMs);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    int positionForX(int x) const;

    bool m_dragging = false;
};
