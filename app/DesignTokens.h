#pragma once

// Single source of truth for Snail's classic 2005-2012 desktop theme. All
// colours, typography, spacing, radii, strokes, shadows, texture parameters and
// fixed metrics live here. Widgets, the QSS template and custom painting consume
// these tokens; no raw one-off design values belong in UI code.

namespace Tokens {

namespace Color {
// ---- Charcoal surfaces and gradients ----
inline constexpr char kOuterShadow[] = "#050506";
inline constexpr char kCanvas[] = "#1C1D20";
inline constexpr char kCanvasTop[] = "#26272B";
inline constexpr char kCanvasBottom[] = "#1B1C1F";
inline constexpr char kCanvasTexture[] = "#2E2F34";
inline constexpr char kHeroTop[] = "#2D2E33";
inline constexpr char kHeroBottom[] = "#1E1F23";
inline constexpr char kSidebarTop[] = "#28292E";
inline constexpr char kSidebarBottom[] = "#1B1C20";
inline constexpr char kTableSurround[] = "#1D1E22";
inline constexpr char kTableSurroundTop[] = "#27282D";
inline constexpr char kTableSurroundBottom[] = "#1A1B1F";
inline constexpr char kTableWell[] = "#15161A";
inline constexpr char kRowOdd[] = "#1B1C20";
inline constexpr char kRowEven[] = "#212227";
inline constexpr char kTableHeader[] = "#2B2C31";
inline constexpr char kTableHeaderTop[] = "#404148";
inline constexpr char kTitleTop[] = "#46474E";
inline constexpr char kTitleBottom[] = "#24252A";
inline constexpr char kMenuTop[] = "#36373C";
inline constexpr char kMenuBottom[] = "#232429";
inline constexpr char kMenuBar[] = "#26272C";
inline constexpr char kStatusBar[] = "#202125";
inline constexpr char kStatusTop[] = "#2D2E33";
inline constexpr char kStatusBottom[] = "#1F2024";
inline constexpr char kControlTop[] = "#474951";
inline constexpr char kControlMid[] = "#32343A";
inline constexpr char kControlBottom[] = "#23252A";
inline constexpr char kWell[] = "#101115";

// ---- Metal surfaces for custom-painted buttons ----
inline constexpr char kMetalTop[] = "#4B4D56";
inline constexpr char kMetalUpper[] = "#40424A";
inline constexpr char kMetalMid[] = "#33353B";
inline constexpr char kMetalBottom[] = "#24262B";
inline constexpr char kMetalLightLine[] = "#7A7C86";
inline constexpr char kMetalDarkLine[] = "#191A1F";
inline constexpr char kMetalHoverTop[] = "#575963";
inline constexpr char kMetalHoverBottom[] = "#2B2D33";
inline constexpr char kMetalPressedTop[] = "#1E1F24";
inline constexpr char kMetalPressedBottom[] = "#383A42";
inline constexpr char kMetalCheckedTop[] = "#635272";
inline constexpr char kMetalCheckedMid[] = "#493A5B";
inline constexpr char kMetalCheckedBottom[] = "#30273D";

// ---- Borders and bevels ----
inline constexpr char kShadowDeep[] = "#0A0A0C";
inline constexpr char kBevelDark[] = "#15161A";
inline constexpr char kHairlineDark[] = "#1C1D21";
inline constexpr char kBorderDefault[] = "#3A3C43";
inline constexpr char kBevelRaised[] = "#5C5E67";
inline constexpr char kHighlightSpec[] = "#7A7C86";
inline constexpr char kActiveTabBorder[] = "#6B5B85";
inline constexpr char kSelectedBorder[] = "#4B3E62";
inline constexpr char kDivider[] = "#33353C";
inline constexpr char kRowLine[] = "#2A2C32";

// ---- Muted purple selection and slider accents ----
inline constexpr char kSelectionTop[] = "#5B4A70";
inline constexpr char kSelectionMid[] = "#463758";
inline constexpr char kSelection[] = "#3C2F50";
inline constexpr char kTabTop[] = "#685779";
inline constexpr char kTabMid[] = "#4C3D61";
inline constexpr char kTabBottom[] = "#2F273D";
inline constexpr char kTabInactiveTop[] = "#3A3C42";
inline constexpr char kTabInactiveBottom[] = "#24262B";
inline constexpr char kTabText[] = "#F2F0F6";
inline constexpr char kSpectrum[] = "#7F60A2";
inline constexpr char kSpectrumDim[] = "#5E4777";
inline constexpr char kEqualizerIcon[] = "#D0D0D8";
inline constexpr char kSliderStart[] = "#584875";
inline constexpr char kSliderEnd[] = "#8B76AA";
inline constexpr char kSliderUnfilled[] = "#17181C";
inline constexpr char kThumb[] = "#4A4C55";
inline constexpr char kThumbHighlight[] = "#8B8D97";
inline constexpr char kThumbBottom[] = "#2B2D33";
inline constexpr char kThumbBorder[] = "#141519";
inline constexpr char kWindowButtonTop[] = "#3D3E45";
inline constexpr char kWindowButtonBottom[] = "#25262B";
inline constexpr char kWindowButtonBorder[] = "#5A5C65";

// ---- Text ----
inline constexpr char kTextPrimary[] = "#F2F2F5";
inline constexpr char kTextStandard[] = "#DCDCE0";
inline constexpr char kTextSecondary[] = "#C6C7CD";
inline constexpr char kTextMuted[] = "#95969E";
inline constexpr char kTextAccent[] = "#B9A8D0";
inline constexpr char kTextWindowTitle[] = "#F1F1F4";
inline constexpr char kTextHeroArtist[] = "#D0D0D6";
inline constexpr char kTextHeroAlbum[] = "#C8C9CF";
inline constexpr char kTextHeroFormat[] = "#D6D6DC";
inline constexpr char kTextTime[] = "#DCDDE2";
inline constexpr char kTextControl[] = "#ECECF0";
inline constexpr char kTextStatusLeft[] = "#DDDDE2";
inline constexpr char kTextStatusMeta[] = "#D0D1D7";
inline constexpr char kTextInactiveTab[] = "#BFC0C7";
inline constexpr char kTextTableHeader[] = "#F0F0F3";
inline constexpr char kTextTableBody[] = "#DEDFE4";
inline constexpr char kTextSelected[] = "#FFFFFF";
inline constexpr char kErrorText[] = "#E08A8A";

// ---- [UNCLEAR] reference states (documented working placeholders) ----
inline constexpr char kPlaceholderHover[] = "#3A3C43";
inline constexpr char kPlaceholderPressed[] = "#25272C";
inline constexpr char kPlaceholderFocus[] = "#A995C7";
inline constexpr char kPlaceholderDisabledSurface[] = "#24252A";
inline constexpr char kPlaceholderDisabledText[] = "#6B6C74";
inline constexpr char kPlaceholderToggleOn[] = "#463758";
inline constexpr char kPlaceholderToggleOnBorder[] = "#6B5B85";
} // namespace Color

namespace Font {
// Classic desktop stack: Tahoma on Windows, Segoe UI as the first fallback.
inline constexpr char kUiFamily[] = "\"Tahoma\", \"Segoe UI\", \"Noto Sans\", \"DejaVu Sans\", sans-serif";
inline constexpr char kMonoFamily[] = "\"Lucida Console\", \"Consolas\", \"DejaVu Sans Mono\", monospace";

// Sizes are points (pt), not pixels.
inline constexpr int kWindowTitleSize = 9;
inline constexpr int kWindowTitleWeight = 600;
inline constexpr int kMenuSize = 9;
inline constexpr int kMenuWeight = 400;
inline constexpr int kHeroTitleSize = 13;
inline constexpr int kHeroTitleWeight = 600;
inline constexpr int kHeroArtistSize = 9;
inline constexpr int kHeroArtistWeight = 400;
inline constexpr int kHeroAlbumSize = 9;
inline constexpr int kHeroAlbumWeight = 400;
inline constexpr int kHeroFormatSize = 9;
inline constexpr int kHeroFormatWeight = 400;
inline constexpr int kTimeSize = 9;
inline constexpr int kTimeWeight = 400;
inline constexpr int kSectionLabelSize = 9;
inline constexpr int kSectionLabelWeight = 400;
inline constexpr int kChildLabelSize = 9;
inline constexpr int kChildLabelWeight = 400;
inline constexpr int kChildSelectedWeight = 600;
inline constexpr int kTabActiveSize = 9;
inline constexpr int kTabActiveWeight = 600;
inline constexpr int kTabInactiveWeight = 400;
inline constexpr int kTableHeaderSize = 9;
inline constexpr int kTableHeaderWeight = 600;
inline constexpr int kTableBodySize = 9;
inline constexpr int kTableBodyWeight = 400;
inline constexpr int kTableCurrentWeight = 600;
inline constexpr int kControlSize = 9;
inline constexpr int kControlWeight = 600;
inline constexpr int kControlValueWeight = 400;
inline constexpr int kStatusSize = 9;
inline constexpr int kStatusLeftWeight = 400;
inline constexpr int kStatusMetaWeight = 400;
inline constexpr int kPlaceholderHeadingSize = 12;
inline constexpr int kPlaceholderBodySize = 9;
} // namespace Font

// Subtle dark text shadows (QSS has no text-shadow; applied via effect).
namespace Shadow {
inline constexpr int kWindowTitleBlur = 1;
inline constexpr int kWindowTitleDy = 1;
inline constexpr int kWindowTitleAlpha = 220;
inline constexpr int kHeroTitleBlur = 1;
inline constexpr int kHeroTitleDy = 1;
inline constexpr int kHeroTitleAlpha = 180;
inline constexpr int kHeroMetaBlur = 1;
inline constexpr int kHeroMetaDy = 1;
inline constexpr int kHeroMetaAlpha = 140;
inline constexpr int kTimeBlur = 1;
inline constexpr int kTimeDy = 1;
inline constexpr int kTimeAlpha = 150;
inline constexpr int kLabelBlur = 1;
inline constexpr int kLabelDy = 1;
inline constexpr int kLabelAlpha = 130;
inline constexpr int kControlBlur = 1;
inline constexpr int kControlDy = 1;
inline constexpr int kControlAlpha = 170;
inline constexpr int kSelectedBlur = 1;
inline constexpr int kSelectedDy = 1;
inline constexpr int kSelectedAlpha = 170;
} // namespace Shadow

// Horizontal brushed/machined texture lines used by custom-painted chrome.
namespace Texture {
inline constexpr int kStride = 3;
inline constexpr int kLightAlpha = 20;
inline constexpr int kDarkAlpha = 30;
inline constexpr int kEdgeStride = 2;
} // namespace Texture

namespace Space {
inline constexpr int k0 = 0;
inline constexpr int k1 = 1;
inline constexpr int k2 = 2;
inline constexpr int k3 = 3;
inline constexpr int k4 = 4;
inline constexpr int k5 = 5;
inline constexpr int k6 = 6;
inline constexpr int k8 = 8;
inline constexpr int k10 = 10;
inline constexpr int k11 = 11;
inline constexpr int k12 = 12;
inline constexpr int k14 = 14;
inline constexpr int k16 = 16;
inline constexpr int k18 = 18;
inline constexpr int k20 = 20;
inline constexpr int k22 = 22;
inline constexpr int k24 = 24;
inline constexpr int k28 = 28;
inline constexpr int k32 = 32;
inline constexpr int k36 = 36;
inline constexpr int k40 = 40;
inline constexpr int k48 = 48;
inline constexpr int k52 = 52;
inline constexpr int k64 = 64;
} // namespace Space

namespace Radius {
// Classic desktop chrome is square. Kept as tokens so call sites stay
// token-driven while resolving to zero.
inline constexpr int k0 = 0;
inline constexpr int k2 = 0;
inline constexpr int k4 = 0;
} // namespace Radius

namespace Stroke {
inline constexpr int k1 = 1;
inline constexpr int k2 = 2;
inline constexpr int k3 = 3;
} // namespace Stroke

namespace Metric {
// Client-area canvas (reference size used by View > Restore reference size)
inline constexpr int kCanvasWidth = 1536;
inline constexpr int kCanvasHeight = 1024;
inline constexpr int kDefaultWindowWidth = 1180;
inline constexpr int kDefaultWindowHeight = 700;
inline constexpr int kMinWindowWidth = 1024;
inline constexpr int kMinWindowHeight = 660;
inline constexpr int kPlaybackTickMs = 100;
inline constexpr int kMenuBarHeight = 24;
inline constexpr int kContentGutter = 8;
inline constexpr int kMenuLeftInset = 4;
inline constexpr int kMenuItemPadH = 8;
inline constexpr int kMenuItemPadV = 2;
inline constexpr int kMenuPopupPad = 2;
inline constexpr int kMenuPopupItemPadV = 4;
inline constexpr int kMenuPopupItemPadH = 14;

// Slider geometry
inline constexpr int kSeekGrooveHeight = 6;
inline constexpr int kSeekThumbWidth = 10;
inline constexpr int kSeekThumbHeight = 16;
inline constexpr int kVolumeGrooveHeight = 5;
inline constexpr int kVolumeThumbWidth = 9;
inline constexpr int kVolumeThumbHeight = 14;
inline constexpr int kSeekThumbMarginV = -5;
inline constexpr int kVolumeThumbMarginV = -5;
inline constexpr int kEqGrooveWidth = 4;
inline constexpr int kEqHandleWidth = 10;
inline constexpr int kEqHandleMarginH = -3;

// Scrollbar geometry
inline constexpr int kScrollbarWidth = 16;
inline constexpr int kScrollbarArrowSize = 16;
inline constexpr int kScrollbarThumbMargin = 2;
inline constexpr int kScrollbarThumbRadius = 0;
inline constexpr int kScrollbarArrowGlyphSize = 6;

// Dialog controls (open-state styling was [UNCLEAR]; compact classic defaults)
inline constexpr int kDialogButtonHeight = 24;
inline constexpr int kInputPadV = 2;
inline constexpr int kInputPadH = 4;

// Now Playing hero panel
inline constexpr int kHeroHeight = 198;
inline constexpr int kHeroPadH = 12;
inline constexpr int kHeroPadV = 10;
inline constexpr int kArtworkWidth = 160;
inline constexpr int kArtworkHeight = 160;
inline constexpr int kHeroArtGap = 12;
inline constexpr int kHeroTopBandHeight = 132;
inline constexpr int kHeroControlGap = 8;
inline constexpr int kHeroControlHeight = 38;
inline constexpr int kHeroGapAfter = 8;
inline constexpr int kHeroMetaMaxWidth = 300;
inline constexpr int kHeroMetaSpectrumGap = 12;
inline constexpr int kHeroLabelGap = 0;
inline constexpr int kHeroFormatTopGap = 0;
inline constexpr int kHeroSeekRowHeight = 18;
inline constexpr int kHeroSeekLabelWidth = 36;
inline constexpr int kHeroSeekGap = 6;
inline constexpr int kSpectrumHeight = 58;
inline constexpr int kSpectrumTopInset = 8;
inline constexpr int kSpectrumRightInset = 24;
inline constexpr int kTransportButtonWidth = 40;
inline constexpr int kTransportButtonHeight = 38;
inline constexpr int kTransportButtonGap = 4;
inline constexpr int kTransportGroupGap = 8;
inline constexpr int kControlDividerHeight = 28;
inline constexpr int kControlDividerGap = 12;
inline constexpr int kVolumeGroupGap = 12;
inline constexpr int kVolumeIconSize = 18;
inline constexpr int kVolumeSliderWidth = 96;
inline constexpr int kVolumeLabelWidth = 36;
inline constexpr int kEqButtonWidth = 68;
inline constexpr int kControlIconSize = 18;
inline constexpr int kEqIconSize = 16;
inline constexpr int kEqIconGap = 4;

// Workspace
inline constexpr int kWorkspaceHeight = 330;
inline constexpr int kSidebarWidth = 248;
inline constexpr int kWorkspaceGap = 8;
inline constexpr int kTabBarHeight = 26;
inline constexpr int kTabHeight = 24;
inline constexpr int kTabInactiveHeight = 22;
inline constexpr int kTabWidth = 92;
inline constexpr int kTabGap = 2;
inline constexpr int kTabTableGap = 2;
inline constexpr int kTablePanelHeight = 420; // minimum/reference only; the page expands
inline constexpr int kTablePanelInset = 3;
inline constexpr int kTablePanelBorder = 1;
inline constexpr int kTableHeaderHeight = 26;
inline constexpr int kTableRowHeight = 24;
inline constexpr int kColNumber = 40;
inline constexpr int kColArtist = 200;
inline constexpr int kColAlbum = 200;
inline constexpr int kColDuration = 76;
inline constexpr int kColFormat = 64;
inline constexpr int kCellPadH = 8;
inline constexpr int kStatusGapBefore = 6;

// Sidebar tree
inline constexpr int kSidebarPad = 6;
inline constexpr int kTreeGroupHeight = 24;
inline constexpr int kTreeChildHeight = 22;
inline constexpr int kTreeGroupGap = 8;
inline constexpr int kTreeSelectedInsetL = 14;
inline constexpr int kTreeSelectedInsetR = 8;
inline constexpr int kTreeCaretSize = 8;
inline constexpr int kTreeIconSize = 16;
inline constexpr int kTreeCaretGap = 8;
inline constexpr int kTreeIconGap = 6;
inline constexpr int kTreeChildIndent = 0;
inline constexpr int kTreeChildIconGap = 6;
inline constexpr int kTreeGroupPadL = 2;
inline constexpr int kTreeGroupPadR = 6;
inline constexpr int kTreeChildContentPadL = 10;
inline constexpr int kTreeHoverRadius = 0;
inline constexpr int kSidebarItemTextWidth = 170;

// Status bar
inline constexpr int kStatusHeight = 26;
inline constexpr int kStatusPadL = 8;
inline constexpr int kStatusPadR = 8;
inline constexpr int kStatusDividerHeight = 14;
inline constexpr int kStatusGroupGap = 8;
inline constexpr int kStatusDividerGap = 8;

// Spectrum plot
inline constexpr int kSpectrumBarCount = 48;
inline constexpr int kSpectrumBarGap = 3;
inline constexpr int kSpectrumBarMinHeight = 1;
inline constexpr int kSpectrumPadH = 2;
inline constexpr int kSpectrumPadV = 2;

// Dialog sizing (dialogs reached from the confirmed menus)
inline constexpr int kDialogMinWidth = 420;
inline constexpr int kLoginWidth = 760;
inline constexpr int kLoginHeight = 560;
inline constexpr int kLoginMinWidth = 620;
inline constexpr int kLoginMinHeight = 460;
inline constexpr int kLoginBrowserMinHeight = 240;
inline constexpr int kLoginPrimaryButtonHeight = 28;
inline constexpr int kEqDialogWidth = 520;
inline constexpr int kEqSliderHeight = 120;
inline constexpr int kPlaceholderPageHeadingSize = 12;
inline constexpr int kPlaceholderPageBodySize = 9;
inline constexpr int kMenuPopupPadMetric = 2;
} // namespace Metric

} // namespace Tokens
