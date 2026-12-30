#include "SeekSlider.h"

#include <QMouseEvent>
#include <QStyle>
#include <QStyleOptionSlider>

SeekSlider::SeekSlider(QWidget *parent)
    : QSlider(Qt::Horizontal, parent)
{
    setSingleStep(1000);
    setPageStep(10000);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
}

int SeekSlider::positionForX(int x) const
{
    QStyleOptionSlider opt;
    initStyleOption(&opt);
    const QRect groove = style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderGroove, this);
    const QRect handle = style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderHandle, this);
    const int sliderMin = groove.x();
    const int sliderMax = groove.right() - handle.width() + 1;
    const int span = std::max(1, sliderMax - sliderMin);
    const int clamped = std::clamp(x - sliderMin - handle.width() / 2, 0, span);
    return QStyle::sliderValueFromPosition(minimum(), maximum(), clamped, span);
}

void SeekSlider::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && maximum() > minimum()) {
        m_dragging = true;
        setSliderDown(true);
        setValue(positionForX(static_cast<int>(event->position().x())));
        event->accept();
        return;
    }
    QSlider::mousePressEvent(event);
}

void SeekSlider::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging) {
        setValue(positionForX(static_cast<int>(event->position().x())));
        event->accept();
        return;
    }
    QSlider::mouseMoveEvent(event);
}

void SeekSlider::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_dragging && event->button() == Qt::LeftButton) {
        setValue(positionForX(static_cast<int>(event->position().x())));
        m_dragging = false;
        setSliderDown(false);
        emit seekRequested(value());
        event->accept();
        return;
    }
    QSlider::mouseReleaseEvent(event);
}
