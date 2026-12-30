#include "ClassicChrome.h"

#include "DesignTokens.h"
#include "Theme.h"

#include <QAbstractItemModel>
#include <QEnterEvent>
#include <QFont>
#include <QIcon>
#include <QLinearGradient>
#include <QPainter>
#include <QPixmap>

namespace {

using namespace Tokens;

QColor tok(const char *hex)
{
    return Theme::color(hex);
}

QColor withAlpha(const QColor &base, int alpha)
{
    QColor c = base;
    c.setAlpha(alpha);
    return c;
}

// Horizontal machined lines shared by buttons, toolbar, sidebar and headers.
void paintHorizontalTexture(QPainter &painter, const QRect &rect, int inset, int stride, int lightAlpha, int darkAlpha)
{
    if (stride <= 0) {
        return;
    }
    const int left = rect.left() + inset;
    const int right = rect.right() - inset;
    const int top = rect.top() + inset;
    const int bottom = rect.bottom() - inset;
    if (right <= left) {
        return;
    }
    const QColor light = tok(Color::kMetalLightLine);
    const QColor dark = tok(Color::kMetalDarkLine);
    int row = 0;
    for (int y = top; y <= bottom; y += stride, ++row) {
        painter.setPen(QPen(withAlpha(row % 2 == 0 ? light : dark, row % 2 == 0 ? lightAlpha : darkAlpha), 1));
        painter.drawLine(left, y, right, y);
    }
}

void paintBevelBorder(QPainter &painter, const QRect &rect, bool pressed, bool checked, bool window)
{
    const QColor top = pressed ? tok(Color::kBevelDark)
                               : (checked ? tok(Color::kHighlightSpec) : tok(Color::kBevelRaised));
    const QColor left = pressed ? tok(Color::kBevelDark) : tok(Color::kBevelRaised);
    const QColor right = pressed ? tok(Color::kBevelRaised)
                                 : (window ? tok(Color::kWindowButtonBorder) : tok(Color::kBevelRaised));
    const QColor bottom = pressed ? tok(Color::kHighlightSpec)
                                  : (window ? tok(Color::kWindowButtonBorder) : tok(Color::kBevelDark));
    const QRect r = rect.adjusted(0, 0, -1, -1);
    painter.setPen(top);
    painter.drawLine(r.left(), r.top(), r.right(), r.top());
    painter.setPen(left);
    painter.drawLine(r.left(), r.top(), r.left(), r.bottom());
    painter.setPen(right);
    painter.drawLine(r.right(), r.top(), r.right(), r.bottom());
    painter.setPen(bottom);
    painter.drawLine(r.left(), r.bottom(), r.right(), r.bottom());
}

} // namespace

// ============================================================================
// MetalButton
// ============================================================================

MetalButton::MetalButton(Kind kind, const QString &iconResource, QWidget *parent)
    : QPushButton(parent)
    , m_kind(kind)
{
    setObjectName(QStringLiteral("metalButton"));
    setAttribute(Qt::WA_Hover, true);
    setFocusPolicy(Qt::TabFocus);
    if (!iconResource.isEmpty()) {
        setIcon(QIcon(QStringLiteral(":/icons/%1.svg").arg(iconResource)));
    }
}

void MetalButton::enterEvent(QEnterEvent *event)
{
    QPushButton::enterEvent(event);
    update();
}

void MetalButton::leaveEvent(QEvent *event)
{
    QPushButton::leaveEvent(event);
    update();
}

void MetalButton::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, false);

    const QRect r = rect();
    if (r.width() <= 0 || r.height() <= 0) {
        return;
    }
    const bool enabled = isEnabled();
    const bool down = isDown();
    const bool hover = underMouse() && enabled;
    const bool checked = isChecked() && (m_kind == Kind::Mode || m_kind == Kind::Eq);
    const bool window = m_kind == Kind::Window;
    const bool checkable = m_kind == Kind::Mode || m_kind == Kind::Eq;

    QLinearGradient gradient(0, 0, 0, r.height());
    if (!enabled) {
        gradient.setColorAt(0.0, tok(Color::kPlaceholderDisabledSurface));
        gradient.setColorAt(1.0, tok(Color::kBevelDark));
    } else if (checked && !down) {
        gradient.setColorAt(0.0, tok(Color::kMetalCheckedTop));
        gradient.setColorAt(0.5, tok(Color::kMetalCheckedMid));
        gradient.setColorAt(1.0, tok(Color::kMetalCheckedBottom));
    } else if (down) {
        gradient.setColorAt(0.0, tok(Color::kMetalPressedTop));
        gradient.setColorAt(1.0, tok(Color::kMetalPressedBottom));
    } else if (hover && !window) {
        gradient.setColorAt(0.0, tok(Color::kMetalHoverTop));
        gradient.setColorAt(1.0, tok(Color::kMetalHoverBottom));
    } else if (window) {
        gradient.setColorAt(0.0, hover ? tok(Color::kMetalHoverTop) : tok(Color::kWindowButtonTop));
        gradient.setColorAt(1.0, hover ? tok(Color::kMetalHoverBottom) : tok(Color::kWindowButtonBottom));
    } else {
        gradient.setColorAt(0.0, tok(Color::kMetalTop));
        gradient.setColorAt(0.18, tok(Color::kMetalUpper));
        gradient.setColorAt(0.55, tok(Color::kMetalMid));
        gradient.setColorAt(1.0, tok(Color::kMetalBottom));
    }
    painter.fillRect(r, gradient);

    // Subtle brushed-metal horizontal lines. They stay inside the beveled edge
    // and sit on top of the gradient, below the icon/label.
    if (enabled) {
        const int lightAlpha = checked || down ? Texture::kLightAlpha / 2 : Texture::kLightAlpha;
        const int darkAlpha = checked || down ? Texture::kDarkAlpha : Texture::kDarkAlpha;
        const int stride = window ? Texture::kEdgeStride : Texture::kStride;
        paintHorizontalTexture(painter, r, 1, stride, lightAlpha, darkAlpha);
    }

    // Top specular edge, inner top highlight and bottom shadow.
    if (!down && enabled) {
        painter.setPen(withAlpha(tok(Color::kHighlightSpec), 150));
        painter.drawLine(1, 1, r.width() - 2, 1);
        painter.setPen(withAlpha(tok(Color::kTextPrimary), 46));
        painter.drawLine(1, 2, r.width() - 2, 2);
    }
    painter.setPen(withAlpha(tok(Color::kShadowDeep), 190));
    painter.drawLine(1, r.height() - 2, r.width() - 2, r.height() - 2);

    paintBevelBorder(painter, r, down, checked && checkable, window);

    if (hasFocus()) {
        // [UNCLEAR] reference focus state: documented quiet placeholder.
        painter.setPen(QPen(tok(Color::kPlaceholderFocus), Stroke::k1, Qt::DotLine));
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(r.adjusted(2, 2, -3, -3));
    }

    if (m_kind != Kind::Eq && !icon().isNull() && !iconSize().isEmpty()) {
        const QIcon::Mode mode = enabled ? QIcon::Normal : QIcon::Disabled;
        const QPixmap pixmap = icon().pixmap(iconSize(), mode, QIcon::Off);
        if (!pixmap.isNull()) {
            const QPoint topLeft((r.width() - pixmap.width()) / 2, (r.height() - pixmap.height()) / 2);
            painter.drawPixmap(topLeft, pixmap);
        }
    }
}

// ============================================================================
// TexturedMenuBar
// ============================================================================

TexturedMenuBar::TexturedMenuBar(QWidget *parent)
    : QMenuBar(parent)
{
    setNativeMenuBar(false);
    setAttribute(Qt::WA_StyledBackground, false);
}

void TexturedMenuBar::paintEvent(QPaintEvent *event)
{
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, false);
        const QRect r = rect();
        QLinearGradient gradient(0, 0, 0, r.height());
        gradient.setColorAt(0.0, tok(Color::kMenuTop));
        gradient.setColorAt(0.55, tok(Color::kMenuBottom));
        gradient.setColorAt(1.0, tok(Color::kMenuBottom));
        painter.fillRect(r, gradient);
        paintHorizontalTexture(painter, r, 1, Texture::kStride, Texture::kLightAlpha, Texture::kDarkAlpha);
        painter.setPen(withAlpha(tok(Color::kHighlightSpec), 120));
        painter.drawLine(0, 0, r.width(), 0);
        painter.setPen(tok(Color::kBevelDark));
        painter.drawLine(0, r.height() - 1, r.width(), r.height() - 1);
        painter.setPen(withAlpha(tok(Color::kBevelRaised), 80));
        painter.drawLine(0, r.height() - 2, r.width(), r.height() - 2);
    }
    // Items are still painted by Qt/Fusion and the token QSS item rules.
    QMenuBar::paintEvent(event);
}

// ============================================================================
// TexturedHeaderView
// ============================================================================

TexturedHeaderView::TexturedHeaderView(QWidget *parent)
    : QHeaderView(Qt::Horizontal, parent)
{
    setSectionsClickable(false);
    setHighlightSections(false);
    setFixedHeight(Metric::kTableHeaderHeight);
}

void TexturedHeaderView::paintSection(QPainter *painter, const QRect &rect, int logicalIndex) const
{
    if (painter == nullptr || !rect.isValid()) {
        return;
    }
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);

    QLinearGradient gradient(rect.topLeft(), rect.bottomLeft());
    gradient.setColorAt(0.0, tok(Color::kTableHeaderTop));
    gradient.setColorAt(0.45, tok(Color::kTableHeader));
    gradient.setColorAt(1.0, tok(Color::kTableHeader));
    painter->fillRect(rect, gradient);
    paintHorizontalTexture(*painter, rect, 1, Texture::kStride, Texture::kLightAlpha, Texture::kDarkAlpha);

    // Metallic header frame: top highlight, dark bottom and right divider.
    painter->setPen(withAlpha(tok(Color::kHighlightSpec), 170));
    painter->drawLine(rect.left(), rect.top(), rect.right(), rect.top());
    painter->setPen(withAlpha(tok(Color::kTextPrimary), 55));
    painter->drawLine(rect.left(), rect.top() + 1, rect.right(), rect.top() + 1);
    painter->setPen(tok(Color::kBevelDark));
    painter->drawLine(rect.left(), rect.bottom(), rect.right(), rect.bottom());
    painter->drawLine(rect.right(), rect.top(), rect.right(), rect.bottom());
    painter->setPen(withAlpha(tok(Color::kBevelRaised), 110));
    painter->drawLine(rect.left(), rect.bottom() - 1, rect.right(), rect.bottom() - 1);

    QString text;
    if (model() != nullptr) {
        text = model()->headerData(logicalIndex, Qt::Horizontal, Qt::DisplayRole).toString();
    }
    if (!text.isEmpty()) {
        QFont textFont = font();
        textFont.setPointSize(Font::kTableHeaderSize);
        textFont.setWeight(static_cast<QFont::Weight>(Font::kTableHeaderWeight));
        painter->setFont(textFont);
        painter->setPen(tok(Color::kTextTableHeader));
        const Qt::Alignment horizontal = layoutDirection() == Qt::RightToLeft ? Qt::AlignRight : Qt::AlignLeft;
        const QRect textRect = rect.adjusted(Metric::kCellPadH, 0, -Metric::kCellPadH, -1);
        painter->drawText(textRect, static_cast<int>(horizontal | Qt::AlignVCenter), text);
    }
    painter->restore();
}
