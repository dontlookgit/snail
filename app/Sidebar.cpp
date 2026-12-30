#include "Sidebar.h"

#include "DesignTokens.h"
#include "Theme.h"

#include <QEnterEvent>
#include <QFont>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeyEvent>
#include <QLabel>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QScrollArea>
#include <QVBoxLayout>

#include <utility>

namespace {

QColor tokenColor(const char *hex)
{
    return Theme::color(hex);
}

} // namespace

// A single clickable row in the sidebar. Custom-painted so the violet selected
// pill, placeholder hover and focus states use only design tokens.
class SidebarRow : public QWidget {
    Q_OBJECT
public:
    enum class Kind { Group, Child };

    SidebarRow(Kind kind, const QString &key, const QString &iconResource, const QString &text, QWidget *parent)
        : QWidget(parent)
        , m_kind(kind)
        , m_key(key)
    {
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setAccessibleName(text);
        setToolTip(QString());
        setAttribute(Qt::WA_Hover, true);

        const bool group = kind == Kind::Group;
        setFixedHeight(group ? Tokens::Metric::kTreeGroupHeight : Tokens::Metric::kTreeChildHeight);

        auto *layout = new QHBoxLayout(this);
        if (group) {
            layout->setContentsMargins(Tokens::Metric::kTreeGroupPadL, 0, Tokens::Metric::kTreeGroupPadR, 0);
        } else {
            layout->setContentsMargins(Tokens::Metric::kTreeSelectedInsetL + Tokens::Metric::kTreeChildContentPadL,
                                       0,
                                       Tokens::Metric::kTreeSelectedInsetR + Tokens::Space::k8, 0);
        }
        layout->setSpacing(Tokens::Space::k0);

        if (group) {
            m_caret = new QLabel(this);
            m_caret->setFixedSize(Tokens::Metric::kTreeCaretSize, Tokens::Metric::kTreeCaretSize);
            m_caret->setPixmap(QIcon(QStringLiteral(":/icons/caret-down.svg"))
                                   .pixmap(Tokens::Metric::kTreeCaretSize, Tokens::Metric::kTreeCaretSize));
            m_caret->setAttribute(Qt::WA_TransparentForMouseEvents, true);
            layout->addWidget(m_caret, 0, Qt::AlignVCenter);
            layout->addSpacing(Tokens::Metric::kTreeCaretGap);
        }

        m_icon = new QLabel(this);
        m_icon->setFixedSize(Tokens::Metric::kTreeIconSize, Tokens::Metric::kTreeIconSize);
        m_icon->setPixmap(QIcon(QStringLiteral(":/icons/%1.svg").arg(iconResource))
                              .pixmap(Tokens::Metric::kTreeIconSize, Tokens::Metric::kTreeIconSize));
        m_icon->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        layout->addWidget(m_icon, 0, Qt::AlignVCenter);
        layout->addSpacing(group ? Tokens::Metric::kTreeIconGap : Tokens::Metric::kTreeChildIconGap);

        m_label = new QLabel(this);
        m_label->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        QFont font = m_label->font();
        font.setWeight(static_cast<QFont::Weight>(group ? Tokens::Font::kSectionLabelWeight : Tokens::Font::kChildLabelWeight));
        m_label->setFont(font);
        applyLabelColour();
        QString shownText = text;
        if (!group) {
            // Playlist names can be long; keep the sidebar at its fixed width and
            // show the full name in the row tooltip.
            shownText = QFontMetrics(font).elidedText(text, Qt::ElideRight, Tokens::Metric::kSidebarItemTextWidth);
            if (shownText != text) {
                setToolTip(text);
            }
        }
        m_label->setText(shownText);
        layout->addWidget(m_label, 0, Qt::AlignVCenter);
        layout->addStretch(1);
    }

    QString key() const { return m_key; }
    bool isGroup() const { return m_kind == Kind::Group; }

    void setSelected(bool selected)
    {
        if (m_selected == selected) {
            return;
        }
        m_selected = selected;
        applyLabelColour();
        update();
    }

    void setExpanded(bool expanded)
    {
        m_expanded = expanded;
        if (m_caret != nullptr) {
            m_caret->setPixmap(QIcon(expanded ? QStringLiteral(":/icons/caret-down.svg")
                                              : QStringLiteral(":/icons/caret-right.svg"))
                                   .pixmap(Tokens::Metric::kTreeCaretSize, Tokens::Metric::kTreeCaretSize));
        }
        update();
    }

signals:
    void activated(const QString &key);

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event)
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        QRectF r;
        if (m_kind == Kind::Child) {
            r = QRectF(rect()).adjusted(Tokens::Metric::kTreeSelectedInsetL, 0,
                                        -Tokens::Metric::kTreeSelectedInsetR, 0);
        } else {
            r = QRectF(rect()).adjusted(Tokens::Space::k2, 0, -Tokens::Space::k2, 0);
        }

        if (m_selected && m_kind == Kind::Child) {
            QLinearGradient gradient(r.topLeft(), r.bottomLeft());
            gradient.setColorAt(0.0, tokenColor(Tokens::Color::kSelectionTop));
            gradient.setColorAt(1.0, tokenColor(Tokens::Color::kSelection));
            painter.setPen(QPen(tokenColor(Tokens::Color::kSelectedBorder), Tokens::Stroke::k1));
            painter.setBrush(gradient);
            painter.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), Tokens::Radius::k2, Tokens::Radius::k2);
        } else if (m_hover) {
            // [UNCLEAR] reference hover state: documented quiet placeholder.
            painter.setPen(Qt::NoPen);
            painter.setBrush(tokenColor(Tokens::Color::kPlaceholderHover));
            painter.drawRoundedRect(r, Tokens::Metric::kTreeHoverRadius, Tokens::Metric::kTreeHoverRadius);
        }

        if (hasFocus()) {
            // [UNCLEAR] reference focus state: documented placeholder outline.
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(tokenColor(Tokens::Color::kPlaceholderFocus), Tokens::Stroke::k1));
            painter.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), Tokens::Radius::k2, Tokens::Radius::k2);
        }
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            event->accept();
            return;
        }
        QWidget::mousePressEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && rect().contains(event->position().toPoint())) {
            setFocus(Qt::MouseFocusReason);
            emit activated(m_key);
            event->accept();
            return;
        }
        QWidget::mouseReleaseEvent(event);
    }

    void enterEvent(QEnterEvent *event) override
    {
        m_hover = true;
        update();
        QWidget::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override
    {
        m_hover = false;
        update();
        QWidget::leaveEvent(event);
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter || event->key() == Qt::Key_Space) {
            emit activated(m_key);
            event->accept();
            return;
        }
        QWidget::keyPressEvent(event);
    }

private:
    void applyLabelColour()
    {
        const bool group = m_kind == Kind::Group;
        const bool selectedChild = m_selected && !group;
        const char *colourToken = selectedChild ? Tokens::Color::kTextSelected : Tokens::Color::kTextStandard;
        const int size = group ? Tokens::Font::kSectionLabelSize : Tokens::Font::kChildLabelSize;
        m_label->setStyleSheet(QStringLiteral("color: %1; font-size: %2pt; background: transparent;")
                                   .arg(QString::fromLatin1(colourToken))
                                   .arg(size));
        if (!group) {
            QFont font = m_label->font();
            font.setWeight(static_cast<QFont::Weight>(selectedChild ? Tokens::Font::kChildSelectedWeight
                                                                    : Tokens::Font::kChildLabelWeight));
            m_label->setFont(font);
        }
    }

    Kind m_kind;
    QString m_key;
    QLabel *m_caret = nullptr;
    QLabel *m_icon = nullptr;
    QLabel *m_label = nullptr;
    bool m_selected = false;
    bool m_expanded = true;
    bool m_hover = false;
};

Sidebar::Sidebar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("sidebarPanel"));
    setAttribute(Qt::WA_StyledBackground, true);
    setFixedWidth(Tokens::Metric::kSidebarWidth);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);

    // The tree lives inside a scroll area so a large account playlist list
    // scrolls instead of compressing the rows. The outer sidebar paints the
    // charcoal gradient and texture; the scroll viewport stays transparent.
    auto *outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(Tokens::Space::k0, Tokens::Space::k0, Tokens::Space::k0, Tokens::Space::k0);
    outerLayout->setSpacing(Tokens::Space::k0);
    auto *scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("sidebarScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->viewport()->setAutoFillBackground(false);
    auto *content = new QWidget(scroll);
    content->setObjectName(QStringLiteral("sidebarContent"));
    content->setAutoFillBackground(false);
    m_layout = new QVBoxLayout(content);
    m_layout->setContentsMargins(Tokens::Metric::kSidebarPad, Tokens::Metric::kSidebarPad,
                                 Tokens::Metric::kSidebarPad, Tokens::Metric::kSidebarPad);
    m_layout->setSpacing(Tokens::Space::k0);
    scroll->setWidget(content);
    outerLayout->addWidget(scroll);

    struct SectionSpec {
        const char *key;
        const char *icon;
        const char *title;
    };
    // The Library section is intentionally absent. Deezer is populated at
    // runtime from the account's playlists via setDeezerEntries().
    const SectionSpec specs[] = {
        {"group.deezer", "chart", "Deezer"},
        {"group.explore", "search", "Explore"},
    };
    struct ChildSpec {
        const char *key;
        const char *icon;
        const char *text;
    };
    const ChildSpec exploreChildren[] = {
        {"explore.search", "search", "Search"},
        {"explore.browse", "folder", "Browse"},
        {"explore.radio", "radio", "Radio"},
    };

    bool first = true;
    for (const SectionSpec &spec : specs) {
        if (!first) {
            m_layout->addSpacing(Tokens::Metric::kTreeGroupGap);
        }
        first = false;

        Section section;
        section.key = QString::fromLatin1(spec.key);
        section.header = makeRow(section.key, QString::fromLatin1(spec.icon), QString::fromLatin1(spec.title), true);
        m_layout->addWidget(section.header);

        auto *childrenContainer = new QWidget(this);
        auto *childrenLayout = new QVBoxLayout(childrenContainer);
        childrenLayout->setContentsMargins(0, 0, 0, 0);
        childrenLayout->setSpacing(0);
        section.children = childrenContainer;
        section.childrenLayout = childrenLayout;
        m_layout->addWidget(childrenContainer);

        if (section.key == QStringLiteral("group.explore")) {
            for (const ChildSpec &cs : exploreChildren) {
                const QString childKey = QString::fromLatin1(cs.key);
                SidebarRow *row = makeRow(childKey, QString::fromLatin1(cs.icon), QString::fromLatin1(cs.text), false);
                childrenLayout->addWidget(row);
                m_children.insert(childKey, row);
                connect(row, &SidebarRow::activated, this, &Sidebar::activateChild);
            }
        }

        const QString headerKey = section.key;
        connect(section.header, &SidebarRow::activated, this, [this, headerKey](const QString &) {
            toggleSection(headerKey);
        });
        m_sections.push_back(section);
    }
    for (Section &section : m_sections) {
        m_sectionByKey.insert(section.key, &section);
    }
    m_deezerSection = m_sectionByKey.value(QStringLiteral("group.deezer"), nullptr);
    m_layout->addStretch(1);
}

void Sidebar::setDeezerEntries(const QVector<Entry> &entries)
{
    Section *section = m_deezerSection;
    if (section == nullptr || section->childrenLayout == nullptr) {
        return;
    }

    const QString previous = m_selectedKey;
    for (const QString &key : std::as_const(m_deezerKeys)) {
        if (SidebarRow *row = m_children.take(key); row != nullptr) {
            section->childrenLayout->removeWidget(row);
            delete row;
        }
    }
    m_deezerKeys.clear();
    m_selectedKey.clear();

    // A non-Deezer selection (for example Explore > Search) survives a refresh.
    if (m_children.contains(previous)) {
        if (SidebarRow *row = m_children.value(previous, nullptr); row != nullptr) {
            m_selectedKey = previous;
            row->setSelected(true);
        }
    }

    for (const Entry &entry : entries) {
        if (entry.key.isEmpty() || m_children.contains(entry.key)) {
            continue;
        }
        SidebarRow *row = makeRow(entry.key, entry.icon, entry.text, false);
        section->childrenLayout->addWidget(row);
        m_children.insert(entry.key, row);
        m_deezerKeys.push_back(entry.key);
        connect(row, &SidebarRow::activated, this, &Sidebar::activateChild);
    }

    if (!entries.isEmpty()) {
        if (previous.startsWith(QStringLiteral("deezer.")) && m_children.contains(previous)) {
            selectKey(previous);
        } else if (m_selectedKey.isEmpty()) {
            selectKey(entries.first().key);
        }
    }

    section->header->setExpanded(section->expanded);
    section->children->setVisible(section->expanded);
}

void Sidebar::paintEvent(QPaintEvent *event)
{
    QWidget::paintEvent(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, false);
    const QRect r = rect();
    if (r.width() <= 2 || r.height() <= 2) {
        return;
    }
    QColor light = tokenColor(Tokens::Color::kMetalLightLine);
    light.setAlpha(Tokens::Texture::kLightAlpha);
    QColor dark = tokenColor(Tokens::Color::kMetalDarkLine);
    dark.setAlpha(Tokens::Texture::kDarkAlpha);
    int row = 0;
    for (int y = 2; y < r.height() - 2; y += Tokens::Texture::kStride, ++row) {
        painter.setPen(QPen(row % 2 == 0 ? light : dark, 1));
        painter.drawLine(2, y, r.width() - 3, y);
    }
}

SidebarRow *Sidebar::makeRow(const QString &key, const QString &icon, const QString &text, bool group)
{
    return new SidebarRow(group ? SidebarRow::Kind::Group : SidebarRow::Kind::Child, key, icon, text, this);
}

void Sidebar::toggleSection(const QString &key)
{
    Section *section = m_sectionByKey.value(key, nullptr);
    if (section == nullptr) {
        return;
    }
    section->expanded = !section->expanded;
    section->header->setExpanded(section->expanded);
    section->children->setVisible(section->expanded);
}

void Sidebar::activateChild(const QString &key)
{
    if (key == m_selectedKey) {
        return;
    }
    selectKey(key);
    emit itemActivated(key);
}

void Sidebar::selectKey(const QString &key)
{
    if (!m_children.contains(key)) {
        return;
    }
    if (SidebarRow *old = m_children.value(m_selectedKey, nullptr); old != nullptr) {
        old->setSelected(false);
    }
    m_selectedKey = key;
    if (SidebarRow *row = m_children.value(key, nullptr); row != nullptr) {
        row->setSelected(true);
    }
}

#include "Sidebar.moc"
