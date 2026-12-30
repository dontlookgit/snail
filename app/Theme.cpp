#include "Theme.h"

#include "DesignTokens.h"

#include <QApplication>
#include <QFile>
#include <QFont>
#include <QGraphicsDropShadowEffect>
#include <QHash>
#include <QProxyStyle>
#include <QRegularExpression>
#include <QStringList>
#include <QStyleFactory>
#include <QStyleOption>
#include <QWidget>
#include <QtGlobal>

namespace {

using Map = QHash<QString, QString>;

// Fusion is the foundation; this proxy only suppresses mnemonic underlines so
// classic menu and button labels stay clean even when Alt is pressed.
class SnailProxyStyle : public QProxyStyle {
public:
    SnailProxyStyle()
        : QProxyStyle(QStyleFactory::create(QStringLiteral("Fusion")))
    {
    }

    int styleHint(StyleHint hint, const QStyleOption *option = nullptr, const QWidget *widget = nullptr,
                  QStyleHintReturn *returnData = nullptr) const override
    {
        if (hint == QStyle::SH_UnderlineShortcut) {
            return 0;
        }
        return QProxyStyle::styleHint(hint, option, widget, returnData);
    }
};

void addColor(Map &m, const char *name, const char *value)
{
    m.insert(QStringLiteral("color") + QString::fromLatin1(name), QString::fromLatin1(value));
}

void addRaw(Map &m, const QString &name, int value)
{
    m.insert(name, QString::number(value));
}

void addPx(Map &m, const QString &name, int value)
{
    m.insert(name, QString::number(value) + QStringLiteral("px"));
}

void addPt(Map &m, const QString &name, int value)
{
    m.insert(name, QString::number(value) + QStringLiteral("pt"));
}

QStringList fontFamiliesFromToken()
{
    QStringList out;
    const QString raw = QString::fromLatin1(Tokens::Font::kUiFamily);
    const QStringList parts = raw.split(QLatin1Char(','));
    for (QString part : parts) {
        part = part.trimmed();
        if (part.startsWith(QLatin1Char('"')) && part.endsWith(QLatin1Char('"')) && part.size() >= 2) {
            part = part.mid(1, part.size() - 2);
        }
        if (!part.isEmpty() && part != QStringLiteral("sans-serif")) {
            out.push_back(part);
        }
    }
    return out;
}

Map buildTokens()
{
    using namespace Tokens;
    Map m;

    // ---- Colours ----
    addColor(m, "OuterShadow", Color::kOuterShadow);
    addColor(m, "Canvas", Color::kCanvas);
    addColor(m, "CanvasTop", Color::kCanvasTop);
    addColor(m, "CanvasBottom", Color::kCanvasBottom);
    addColor(m, "CanvasTexture", Color::kCanvasTexture);
    addColor(m, "HeroTop", Color::kHeroTop);
    addColor(m, "HeroBottom", Color::kHeroBottom);
    addColor(m, "SidebarTop", Color::kSidebarTop);
    addColor(m, "SidebarBottom", Color::kSidebarBottom);
    addColor(m, "TableSurround", Color::kTableSurround);
    addColor(m, "TableSurroundTop", Color::kTableSurroundTop);
    addColor(m, "TableSurroundBottom", Color::kTableSurroundBottom);
    addColor(m, "TableWell", Color::kTableWell);
    addColor(m, "RowOdd", Color::kRowOdd);
    addColor(m, "RowEven", Color::kRowEven);
    addColor(m, "TableHeader", Color::kTableHeader);
    addColor(m, "TableHeaderTop", Color::kTableHeaderTop);
    addColor(m, "TitleTop", Color::kTitleTop);
    addColor(m, "TitleBottom", Color::kTitleBottom);
    addColor(m, "MenuTop", Color::kMenuTop);
    addColor(m, "MenuBottom", Color::kMenuBottom);
    addColor(m, "MenuBar", Color::kMenuBar);
    addColor(m, "StatusBar", Color::kStatusBar);
    addColor(m, "StatusTop", Color::kStatusTop);
    addColor(m, "StatusBottom", Color::kStatusBottom);
    addColor(m, "ControlTop", Color::kControlTop);
    addColor(m, "ControlMid", Color::kControlMid);
    addColor(m, "ControlBottom", Color::kControlBottom);
    addColor(m, "Well", Color::kWell);
    addColor(m, "MetalTop", Color::kMetalTop);
    addColor(m, "MetalUpper", Color::kMetalUpper);
    addColor(m, "MetalMid", Color::kMetalMid);
    addColor(m, "MetalBottom", Color::kMetalBottom);
    addColor(m, "MetalLightLine", Color::kMetalLightLine);
    addColor(m, "MetalDarkLine", Color::kMetalDarkLine);
    addColor(m, "MetalHoverTop", Color::kMetalHoverTop);
    addColor(m, "MetalHoverBottom", Color::kMetalHoverBottom);
    addColor(m, "MetalPressedTop", Color::kMetalPressedTop);
    addColor(m, "MetalPressedBottom", Color::kMetalPressedBottom);
    addColor(m, "MetalCheckedTop", Color::kMetalCheckedTop);
    addColor(m, "MetalCheckedMid", Color::kMetalCheckedMid);
    addColor(m, "MetalCheckedBottom", Color::kMetalCheckedBottom);
    addColor(m, "ShadowDeep", Color::kShadowDeep);
    addColor(m, "BevelDark", Color::kBevelDark);
    addColor(m, "HairlineDark", Color::kHairlineDark);
    addColor(m, "BorderDefault", Color::kBorderDefault);
    addColor(m, "BevelRaised", Color::kBevelRaised);
    addColor(m, "HighlightSpec", Color::kHighlightSpec);
    addColor(m, "ActiveTabBorder", Color::kActiveTabBorder);
    addColor(m, "SelectedBorder", Color::kSelectedBorder);
    addColor(m, "Divider", Color::kDivider);
    addColor(m, "RowLine", Color::kRowLine);
    addColor(m, "SelectionTop", Color::kSelectionTop);
    addColor(m, "SelectionMid", Color::kSelectionMid);
    addColor(m, "Selection", Color::kSelection);
    addColor(m, "TabTop", Color::kTabTop);
    addColor(m, "TabMid", Color::kTabMid);
    addColor(m, "TabBottom", Color::kTabBottom);
    addColor(m, "TabInactiveTop", Color::kTabInactiveTop);
    addColor(m, "TabInactiveBottom", Color::kTabInactiveBottom);
    addColor(m, "TabText", Color::kTabText);
    addColor(m, "Spectrum", Color::kSpectrum);
    addColor(m, "SpectrumDim", Color::kSpectrumDim);
    addColor(m, "EqualizerIcon", Color::kEqualizerIcon);
    addColor(m, "SliderStart", Color::kSliderStart);
    addColor(m, "SliderEnd", Color::kSliderEnd);
    addColor(m, "SliderUnfilled", Color::kSliderUnfilled);
    addColor(m, "Thumb", Color::kThumb);
    addColor(m, "ThumbHighlight", Color::kThumbHighlight);
    addColor(m, "ThumbBottom", Color::kThumbBottom);
    addColor(m, "ThumbBorder", Color::kThumbBorder);
    addColor(m, "WindowButtonTop", Color::kWindowButtonTop);
    addColor(m, "WindowButtonBottom", Color::kWindowButtonBottom);
    addColor(m, "WindowButtonBorder", Color::kWindowButtonBorder);
    addColor(m, "TextPrimary", Color::kTextPrimary);
    addColor(m, "TextStandard", Color::kTextStandard);
    addColor(m, "TextSecondary", Color::kTextSecondary);
    addColor(m, "TextMuted", Color::kTextMuted);
    addColor(m, "TextAccent", Color::kTextAccent);
    addColor(m, "TextWindowTitle", Color::kTextWindowTitle);
    addColor(m, "TextHeroArtist", Color::kTextHeroArtist);
    addColor(m, "TextHeroAlbum", Color::kTextHeroAlbum);
    addColor(m, "TextHeroFormat", Color::kTextHeroFormat);
    addColor(m, "TextTime", Color::kTextTime);
    addColor(m, "TextControl", Color::kTextControl);
    addColor(m, "TextStatusLeft", Color::kTextStatusLeft);
    addColor(m, "TextStatusMeta", Color::kTextStatusMeta);
    addColor(m, "TextInactiveTab", Color::kTextInactiveTab);
    addColor(m, "TextTableHeader", Color::kTextTableHeader);
    addColor(m, "TextTableBody", Color::kTextTableBody);
    addColor(m, "TextSelected", Color::kTextSelected);
    addColor(m, "ErrorText", Color::kErrorText);
    addColor(m, "PlaceholderHover", Color::kPlaceholderHover);
    addColor(m, "PlaceholderPressed", Color::kPlaceholderPressed);
    addColor(m, "PlaceholderFocus", Color::kPlaceholderFocus);
    addColor(m, "PlaceholderDisabledSurface", Color::kPlaceholderDisabledSurface);
    addColor(m, "PlaceholderDisabledText", Color::kPlaceholderDisabledText);
    addColor(m, "PlaceholderToggleOn", Color::kPlaceholderToggleOn);
    addColor(m, "PlaceholderToggleOnBorder", Color::kPlaceholderToggleOnBorder);

    // ---- Fonts ----
    m.insert(QStringLiteral("fontUiFamily"), QString::fromLatin1(Font::kUiFamily));
    addPt(m, QStringLiteral("fontWindowTitleSize"), Font::kWindowTitleSize);
    addRaw(m, QStringLiteral("fontWindowTitleWeight"), Font::kWindowTitleWeight);
    addPt(m, QStringLiteral("fontMenuSize"), Font::kMenuSize);
    addRaw(m, QStringLiteral("fontMenuWeight"), Font::kMenuWeight);
    addPt(m, QStringLiteral("fontHeroTitleSize"), Font::kHeroTitleSize);
    addRaw(m, QStringLiteral("fontHeroTitleWeight"), Font::kHeroTitleWeight);
    addPt(m, QStringLiteral("fontHeroArtistSize"), Font::kHeroArtistSize);
    addRaw(m, QStringLiteral("fontHeroArtistWeight"), Font::kHeroArtistWeight);
    addPt(m, QStringLiteral("fontHeroAlbumSize"), Font::kHeroAlbumSize);
    addRaw(m, QStringLiteral("fontHeroAlbumWeight"), Font::kHeroAlbumWeight);
    addPt(m, QStringLiteral("fontHeroFormatSize"), Font::kHeroFormatSize);
    addRaw(m, QStringLiteral("fontHeroFormatWeight"), Font::kHeroFormatWeight);
    addPt(m, QStringLiteral("fontTimeSize"), Font::kTimeSize);
    addRaw(m, QStringLiteral("fontTimeWeight"), Font::kTimeWeight);
    addPt(m, QStringLiteral("fontSectionLabelSize"), Font::kSectionLabelSize);
    addRaw(m, QStringLiteral("fontSectionLabelWeight"), Font::kSectionLabelWeight);
    addPt(m, QStringLiteral("fontChildLabelSize"), Font::kChildLabelSize);
    addRaw(m, QStringLiteral("fontChildLabelWeight"), Font::kChildLabelWeight);
    addRaw(m, QStringLiteral("fontChildSelectedWeight"), Font::kChildSelectedWeight);
    addPt(m, QStringLiteral("fontTabActiveSize"), Font::kTabActiveSize);
    addRaw(m, QStringLiteral("fontTabActiveWeight"), Font::kTabActiveWeight);
    addRaw(m, QStringLiteral("fontTabInactiveWeight"), Font::kTabInactiveWeight);
    addPt(m, QStringLiteral("fontTableHeaderSize"), Font::kTableHeaderSize);
    addRaw(m, QStringLiteral("fontTableHeaderWeight"), Font::kTableHeaderWeight);
    addPt(m, QStringLiteral("fontTableBodySize"), Font::kTableBodySize);
    addRaw(m, QStringLiteral("fontTableBodyWeight"), Font::kTableBodyWeight);
    addRaw(m, QStringLiteral("fontTableCurrentWeight"), Font::kTableCurrentWeight);
    addPt(m, QStringLiteral("fontControlSize"), Font::kControlSize);
    addRaw(m, QStringLiteral("fontControlWeight"), Font::kControlWeight);
    addRaw(m, QStringLiteral("fontControlValueWeight"), Font::kControlValueWeight);
    addPt(m, QStringLiteral("fontStatusSize"), Font::kStatusSize);
    addRaw(m, QStringLiteral("fontStatusLeftWeight"), Font::kStatusLeftWeight);
    addRaw(m, QStringLiteral("fontStatusMetaWeight"), Font::kStatusMetaWeight);
    addPt(m, QStringLiteral("fontPlaceholderHeadingSize"), Font::kPlaceholderHeadingSize);

    // ---- Spacing, radii, stroke ----
    addPx(m, QStringLiteral("space0"), Space::k0);
    addPx(m, QStringLiteral("space2"), Space::k2);
    addPx(m, QStringLiteral("space3"), Space::k3);
    addPx(m, QStringLiteral("space4"), Space::k4);
    addPx(m, QStringLiteral("space6"), Space::k6);
    addPx(m, QStringLiteral("space8"), Space::k8);
    addPx(m, QStringLiteral("space10"), Space::k10);
    addPx(m, QStringLiteral("space11"), Space::k11);
    addPx(m, QStringLiteral("space12"), Space::k12);
    addPx(m, QStringLiteral("space14"), Space::k14);
    addPx(m, QStringLiteral("space16"), Space::k16);
    addPx(m, QStringLiteral("space18"), Space::k18);
    addPx(m, QStringLiteral("space20"), Space::k20);
    addPx(m, QStringLiteral("space22"), Space::k22);
    addPx(m, QStringLiteral("space24"), Space::k24);
    addPx(m, QStringLiteral("space28"), Space::k28);
    addPx(m, QStringLiteral("space32"), Space::k32);
    addPx(m, QStringLiteral("space36"), Space::k36);
    addPx(m, QStringLiteral("space40"), Space::k40);
    addPx(m, QStringLiteral("space48"), Space::k48);
    addPx(m, QStringLiteral("space52"), Space::k52);
    addPx(m, QStringLiteral("space64"), Space::k64);
    addPx(m, QStringLiteral("radius0"), Radius::k0);
    addPx(m, QStringLiteral("radius2"), Radius::k2);
    addPx(m, QStringLiteral("radius4"), Radius::k4);
    addPx(m, QStringLiteral("stroke1"), Stroke::k1);
    addPx(m, QStringLiteral("stroke2"), Stroke::k2);
    addPx(m, QStringLiteral("stroke3"), Stroke::k3);

    // ---- Metrics referenced by the stylesheet ----
    addPx(m, QStringLiteral("metricSeekThumbHeight"), Metric::kSeekThumbHeight);
    addPx(m, QStringLiteral("metricSeekGrooveHeight"), Metric::kSeekGrooveHeight);
    addPx(m, QStringLiteral("metricSeekThumbWidth"), Metric::kSeekThumbWidth);
    addPx(m, QStringLiteral("metricSeekThumbMarginV"), Metric::kSeekThumbMarginV);
    addPx(m, QStringLiteral("metricVolumeThumbHeight"), Metric::kVolumeThumbHeight);
    addPx(m, QStringLiteral("metricVolumeGrooveHeight"), Metric::kVolumeGrooveHeight);
    addPx(m, QStringLiteral("metricVolumeThumbWidth"), Metric::kVolumeThumbWidth);
    addPx(m, QStringLiteral("metricVolumeThumbMarginV"), Metric::kVolumeThumbMarginV);
    addPx(m, QStringLiteral("metricTabWidth"), Metric::kTabWidth);
    addPx(m, QStringLiteral("metricTabHeight"), Metric::kTabHeight);
    addPx(m, QStringLiteral("metricScrollbarWidth"), Metric::kScrollbarWidth);
    addPx(m, QStringLiteral("metricScrollbarThumbRadius"), Metric::kScrollbarThumbRadius);
    addPx(m, QStringLiteral("metricScrollbarArrowSize"), Metric::kScrollbarArrowSize);
    addPx(m, QStringLiteral("metricScrollbarArrowGlyphSize"), Metric::kScrollbarArrowGlyphSize);
    addPx(m, QStringLiteral("metricDialogButtonHeight"), Metric::kDialogButtonHeight);
    addPx(m, QStringLiteral("metricInputPadV"), Metric::kInputPadV);
    addPx(m, QStringLiteral("metricInputPadH"), Metric::kInputPadH);
    addPx(m, QStringLiteral("metricMenuLeftInset"), Metric::kMenuLeftInset);
    addPx(m, QStringLiteral("metricMenuItemPadH"), Metric::kMenuItemPadH);
    addPx(m, QStringLiteral("metricMenuItemPadV"), Metric::kMenuItemPadV);
    addPx(m, QStringLiteral("metricMenuPopupPad"), Metric::kMenuPopupPad);
    addPx(m, QStringLiteral("metricMenuPopupItemPadV"), Metric::kMenuPopupItemPadV);
    addPx(m, QStringLiteral("metricMenuPopupItemPadH"), Metric::kMenuPopupItemPadH);
    addPx(m, QStringLiteral("metricTabInactiveHeight"), Metric::kTabInactiveHeight);
    addPx(m, QStringLiteral("metricCellPadH"), Metric::kCellPadH);
    addPx(m, QStringLiteral("metricTableHeaderHeight"), Metric::kTableHeaderHeight);
    addPx(m, QStringLiteral("metricTableRowHeight"), Metric::kTableRowHeight);
    addPx(m, QStringLiteral("metricTablePanelInset"), Metric::kTablePanelInset);

    return m;
}

} // namespace

namespace Theme {

QColor color(const char *hexToken)
{
    return QColor(QString::fromLatin1(hexToken));
}

QString styleSheet()
{
    static QString sheet;
    if (!sheet.isEmpty()) {
        return sheet;
    }
    QFile file(QStringLiteral(":/theme.qss"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning("Snail theme template :/theme.qss is missing.");
        return {};
    }
    sheet = QString::fromUtf8(file.readAll());
    const Map tokens = buildTokens();
    for (auto it = tokens.constBegin(); it != tokens.constEnd(); ++it) {
        sheet.replace(QLatin1Char('{') + it.key() + QLatin1Char('}'), it.value());
    }
    // Catch typos/missing tokens immediately instead of silently feeding
    // unresolved braces to the QSS parser.
    static const QRegularExpression unresolved(QStringLiteral("\\{[A-Za-z][A-Za-z0-9]*\\}"));
    QRegularExpressionMatchIterator matches = unresolved.globalMatch(sheet);
    QStringList leftovers;
    while (matches.hasNext()) {
        leftovers.push_back(matches.next().captured(0));
    }
    if (!leftovers.isEmpty()) {
        qWarning().noquote() << "Unresolved Snail theme tokens:" << leftovers.join(QStringLiteral(", "));
    }
    return sheet;
}

void apply(QApplication &app)
{
    // QProxyStyle on top of Fusion: Fusion remains the drawing foundation and
    // the proxy only removes mnemonic underlines.
    app.setStyle(new SnailProxyStyle());
    QFont baseFont;
    baseFont.setFamilies(fontFamiliesFromToken());
    baseFont.setPointSize(Tokens::Font::kChildLabelSize);
    baseFont.setWeight(static_cast<QFont::Weight>(Tokens::Font::kChildLabelWeight));
    app.setFont(baseFont);
    app.setStyleSheet(styleSheet());
}

void applyTextShadow(QWidget *widget, int blurRadius, int offsetY, int alpha)
{
    if (widget == nullptr) {
        return;
    }
    auto *effect = new QGraphicsDropShadowEffect(widget);
    effect->setBlurRadius(blurRadius);
    effect->setOffset(0, offsetY);
    effect->setColor(QColor(0, 0, 0, alpha));
    widget->setGraphicsEffect(effect);
}

} // namespace Theme
