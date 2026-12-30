#include "RetroScrollBar.h"

#include "DesignTokens.h"
#include "Theme.h"

#include <QIcon>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QTableView>
#include <QWheelEvent>

#include <algorithm>

namespace {
using namespace Tokens;
}

RetroScrollBar::RetroScrollBar(QTableView *table, QWidget *parent)
    : QWidget(parent)
    , m_table(table)
    , m_scrollBar(table != nullptr ? table->verticalScrollBar() : nullptr)
{
    setObjectName(QStringLiteral("retroScrollBar"));
    setFixedWidth(Metric::kScrollbarWidth);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    setMouseTracking(true);
    setCursor(Qt::ArrowCursor);
    setToolTip(tr("Scroll"));
    if (m_scrollBar != nullptr) {
        connect(m_scrollBar, &QScrollBar::valueChanged, this, [this](int) { update(); });
        connect(m_scrollBar, &QScrollBar::rangeChanged, this, [this](int, int) { update(); });
    }
    if (m_table != nullptr) {
        connect(m_table, &QTableView::destroyed, this, [this]() {
            m_table = nullptr;
            m_scrollBar = nullptr;
        });
    }
}

QSize RetroScrollBar::sizeHint() const
{
    return QSize(Metric::kScrollbarWidth, Space::k48 * 4);
}

QRectF RetroScrollBar::arrowUpRect() const
{
    return QRectF(0.0, 0.0, static_cast<qreal>(width()), static_cast<qreal>(Metric::kScrollbarArrowSize));
}

QRectF RetroScrollBar::arrowDownRect() const
{
    return QRectF(0.0, static_cast<qreal>(height() - Metric::kScrollbarArrowSize),
                  static_cast<qreal>(width()), static_cast<qreal>(Metric::kScrollbarArrowSize));
}

QRectF RetroScrollBar::trackRect() const
{
    QRectF r = QRectF(rect());
    r.setTop(arrowUpRect().bottom() + 1.0);
    r.setBottom(arrowDownRect().top() - 1.0);
    return r;
}

bool RetroScrollBar::hasOverflow() const
{
    return m_scrollBar != nullptr && m_scrollBar->maximum() > m_scrollBar->minimum();
}

QRectF RetroScrollBar::handleRect() const
{
    const QRectF track = trackRect();
    if (track.height() <= 0.0) {
        return QRectF();
    }
    const qreal margin = static_cast<qreal>(Metric::kScrollbarThumbMargin);
    QRectF available = track.adjusted(0.0, margin, 0.0, -margin);
    if (!hasOverflow()) {
        // [UNCLEAR] exact no-overflow handle length in the reference; the
        // confirmed spec describes a long thumb between both arrows, so the
        // placeholder fills the track with a small margin.
        return available;
    }
    const int range = m_scrollBar->maximum() - m_scrollBar->minimum();
    const int page = std::max(1, m_scrollBar->pageStep());
    const qreal length = std::clamp(available.height() * static_cast<qreal>(page) / static_cast<qreal>(range + page),
                                    static_cast<qreal>(Space::k40), available.height());
    const qreal fraction = static_cast<qreal>(m_scrollBar->value() - m_scrollBar->minimum()) / static_cast<qreal>(range);
    const qreal top = available.top() + fraction * (available.height() - length);
    return QRectF(available.left(), top, available.width(), length);
}

void RetroScrollBar::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    // Track background and dark divider against the table.
    painter.fillRect(rect(), Theme::color(Color::kTableWell));
    painter.setPen(QPen(Theme::color(Color::kBorderDefault), Stroke::k1));
    painter.drawLine(QPointF(0.5, 0.0), QPointF(0.5, static_cast<qreal>(height())));

    const qreal m = static_cast<qreal>(Metric::kScrollbarThumbMargin);
    const QRectF handle = handleRect().adjusted(m, 0.0, -m, 0.0);

    if (hasOverflow()) {
        QLinearGradient gradient(handle.topLeft(), handle.topRight());
        gradient.setColorAt(0.0, Theme::color(m_dragging ? Color::kMetalPressedTop : m_hoverHandle ? Color::kThumbHighlight : Color::kThumb));
        gradient.setColorAt(0.5, Theme::color(m_hoverHandle ? Color::kThumb : Color::kThumb));
        gradient.setColorAt(1.0, Theme::color(Color::kThumbBottom));
        painter.setPen(QPen(Theme::color(m_hoverHandle ? Color::kPlaceholderFocus : Color::kThumbBorder), Stroke::k1));
        painter.setBrush(gradient);
    } else {
        // Placeholder styled after the confirmed reference: a beveled metallic
        // thumb filling the track between both arrow buttons.
        QLinearGradient gradient(handle.topLeft(), handle.topRight());
        gradient.setColorAt(0.0, Theme::color(Color::kThumbHighlight));
        gradient.setColorAt(0.45, Theme::color(Color::kThumb));
        gradient.setColorAt(1.0, Theme::color(Color::kThumbBottom));
        painter.setPen(QPen(Theme::color(Color::kThumbBorder), Stroke::k1));
        painter.setBrush(gradient);
    }
    painter.drawRoundedRect(handle.adjusted(0.5, 0.5, -0.5, -0.5), Metric::kScrollbarThumbRadius, Metric::kScrollbarThumbRadius);

    // Arrow buttons.
    const QRectF up = arrowUpRect();
    const QRectF down = arrowDownRect();
    QLinearGradient gUp(up.topLeft(), up.bottomLeft());
    gUp.setColorAt(0.0, Theme::color(m_hoverUp ? Color::kPlaceholderHover : Color::kWindowButtonTop));
    gUp.setColorAt(1.0, Theme::color(m_hoverUp ? Color::kPlaceholderPressed : Color::kWindowButtonBottom));
    QLinearGradient gDown(down.topLeft(), down.bottomLeft());
    gDown.setColorAt(0.0, Theme::color(m_hoverDown ? Color::kPlaceholderHover : Color::kWindowButtonTop));
    gDown.setColorAt(1.0, Theme::color(m_hoverDown ? Color::kPlaceholderPressed : Color::kWindowButtonBottom));

    painter.setPen(QPen(Theme::color(Color::kWindowButtonBorder), Stroke::k1));
    painter.setBrush(gUp);
    painter.drawRect(up.adjusted(0.5, 0.5, -0.5, -0.5));
    painter.setBrush(gDown);
    painter.drawRect(down.adjusted(0.5, 0.5, -0.5, -0.5));

    const QSize glyph(Metric::kScrollbarArrowGlyphSize, Metric::kScrollbarArrowGlyphSize);
    const QPixmap upPix = QIcon(QStringLiteral(":/icons/scroll-up.svg")).pixmap(glyph);
    const QPixmap downPix = QIcon(QStringLiteral(":/icons/scroll-down.svg")).pixmap(glyph);
    painter.drawPixmap(QPointF(up.center().x() - glyph.width() / 2.0, up.center().y() - glyph.height() / 2.0), upPix);
    painter.drawPixmap(QPointF(down.center().x() - glyph.width() / 2.0, down.center().y() - glyph.height() / 2.0), downPix);
}

void RetroScrollBar::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    update();
}

void RetroScrollBar::scrollToPosition(int y)
{
    if (!hasOverflow()) {
        return;
    }
    const QRectF track = trackRect().adjusted(0, Metric::kScrollbarThumbMargin, 0, -Metric::kScrollbarThumbMargin);
    const QRectF handle = handleRect();
    const qreal span = track.height() - handle.height();
    if (span <= 0.0) {
        return;
    }
    const qreal top = std::clamp(static_cast<qreal>(y) - m_dragOffset, track.top(), track.top() + span);
    const qreal fraction = (top - track.top()) / span;
    const int value = m_scrollBar->minimum() +
                      static_cast<int>(fraction * static_cast<qreal>(m_scrollBar->maximum() - m_scrollBar->minimum()) + 0.5);
    m_scrollBar->setValue(value);
}

void RetroScrollBar::pageBy(int direction)
{
    if (!hasOverflow()) {
        return;
    }
    m_scrollBar->setValue(m_scrollBar->value() + direction * m_scrollBar->pageStep());
}

void RetroScrollBar::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    const QPointF pos = event->position();
    if (arrowUpRect().contains(pos)) {
        m_scrollBar->triggerAction(QAbstractSlider::SliderSingleStepSub);
        event->accept();
        return;
    }
    if (arrowDownRect().contains(pos)) {
        m_scrollBar->triggerAction(QAbstractSlider::SliderSingleStepAdd);
        event->accept();
        return;
    }
    const QRectF handle = handleRect();
    if (handle.contains(pos) && hasOverflow()) {
        m_dragging = true;
        m_dragOffset = pos.y() - handle.top();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    if (hasOverflow()) {
        pageBy(pos.y() < handle.top() ? -1 : 1);
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void RetroScrollBar::mouseMoveEvent(QMouseEvent *event)
{
    const QPointF pos = event->position();
    if (m_dragging && (event->buttons() & Qt::LeftButton)) {
        scrollToPosition(static_cast<int>(pos.y()));
        event->accept();
        return;
    }
    const bool overHandle = handleRect().contains(pos) && hasOverflow();
    const bool overUp = arrowUpRect().contains(pos);
    const bool overDown = arrowDownRect().contains(pos);
    if (overHandle != m_hoverHandle || overUp != m_hoverUp || overDown != m_hoverDown) {
        m_hoverHandle = overHandle;
        m_hoverUp = overUp;
        m_hoverDown = overDown;
        setCursor(overHandle ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
    QWidget::mouseMoveEvent(event);
}

void RetroScrollBar::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_dragging && event->button() == Qt::LeftButton) {
        m_dragging = false;
        setCursor(m_hoverHandle ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void RetroScrollBar::leaveEvent(QEvent *event)
{
    Q_UNUSED(event)
    m_hoverHandle = false;
    m_hoverUp = false;
    m_hoverDown = false;
    setCursor(Qt::ArrowCursor);
    update();
}

void RetroScrollBar::wheelEvent(QWheelEvent *event)
{
    if (m_scrollBar == nullptr) {
        event->ignore();
        return;
    }
    const int delta = event->angleDelta().y();
    if (delta != 0) {
        const int steps = delta / 120;
        m_scrollBar->setValue(m_scrollBar->value() - steps * std::max(1, m_scrollBar->singleStep()) * 3);
        event->accept();
        return;
    }
    event->ignore();
}
