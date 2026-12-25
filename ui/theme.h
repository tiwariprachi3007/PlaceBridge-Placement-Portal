#ifndef THEME_H
#define THEME_H

#include <QtWidgets>
#include <functional>

// ============================================================================
// PlaceBridge visual theme (v3).
//
// Reference point: the sidebar admin dashboards of Stripe / Linear — a quiet
// neutral canvas, one accent used sparingly, dense readable tables, and
// hierarchy carried by weight and spacing rather than by colour and ornament.
//
// Neutrals are biased very slightly green so they sit with the accent instead of
// reading as default grey. Accent is a deep emerald; amber is kept only as a
// secondary/attention colour, which is the one thread back to the old identity.
// Type is a single sans family across the whole app: hierarchy comes from the
// size/weight scale below, not from mixing a serif in.
//
//   canvas #F6F8F7   surface #FFFFFF   accent #0E7C66   attention #C2710C
// ============================================================================
namespace Theme {

struct Tokens {
    QString primary, primaryDark, accent, background, surface, border;
    QString textMuted, success, warning, danger, text;
    QString surfaceAlt, accentSoft, accentText, sidebar, sidebarText, focus;
};

inline Tokens readTokens() {
    QSettings settings;
    const QString preset = settings.value("theme/preset", "Emerald").toString();
    const bool dark = settings.value("theme/mode", "Dark").toString() == "Dark";

    // Each preset only moves the accent family; the neutral ramp is shared so
    // every preset keeps the same contrast behaviour in both modes.
    QString accent = "#0E7C66", accentDark = "#0B6554", accentSoft = "#E6F2EE", accentText = "#0A5044";
    if (preset == "Indigo") {
        accent = "#4F46E5"; accentDark = "#4338CA"; accentSoft = "#EAE9FB"; accentText = "#3730A3";
    } else if (preset == "Slate") {
        accent = "#334155"; accentDark = "#1E293B"; accentSoft = "#E9EDF2"; accentText = "#1E293B";
    }
    if (dark) {
        if (preset == "Indigo") { accent = "#8B84F7"; accentDark = "#A5A0FA"; accentSoft = "#1E2346"; accentText = "#C9C5FD"; }
        else if (preset == "Slate") { accent = "#A9B6C7"; accentDark = "#C3CDD9"; accentSoft = "#1A2434"; accentText = "#D6DEE7"; }
        else { accent = "#2DD4BF"; accentDark = "#10B981"; accentSoft = "#0E2E33"; accentText = "#5EEAD4"; }
    }

    Tokens value;
    value.accent = accent;
    value.primary = accent;            // one accent: "primary" and "accent" are the same hue now
    value.primaryDark = accentDark;
    value.accentSoft = accentSoft;
    value.accentText = accentText;
    if (dark) {
        value.background  = "#070D16";
        value.surface     = "#0D1726";
        value.surfaceAlt  = "#121F33";
        value.border      = "#1E3250";
        value.text        = "#F1F5F9";
        value.textMuted   = "#94A3B8";
        value.sidebar     = "#0A1220";
        value.sidebarText = "#94A3B8";
        value.success     = "#10B981";
        value.warning     = "#FBBF24";
        value.danger      = "#FB7185";
        value.focus       = accent;
    } else {
        value.background  = "#F6F8F7";
        value.surface     = "#FFFFFF";
        value.surfaceAlt  = "#F1F4F3";
        value.border      = "#E2E8E5";
        value.text        = "#10211D";
        value.textMuted   = "#5F726C";
        value.sidebar     = "#FFFFFF";
        value.sidebarText = "#3C4E49";
        value.success     = "#117A4B";
        value.warning     = "#9A6206";
        value.danger      = "#B4342A";
        value.focus       = accent;
    }
    return value;
}

// Reading QSettings on every call showed up in paintEvent() paths, so the active
// token set is cached and dropped whenever the theme is (re)applied.
inline Tokens &tokenCache() {
    static Tokens cached;
    return cached;
}

inline bool &tokensCached() {
    static bool loaded = false;
    return loaded;
}

inline Tokens tokens() {
    if (!tokensCached()) {
        tokenCache() = readTokens();
        tokensCached() = true;
    }
    return tokenCache();
}

inline void invalidateTokens() { tokensCached() = false; }

inline bool isDark() {
    return QSettings().value("theme/mode", "Dark").toString() == "Dark";
}

// ------------------------------------------------------------------ fonts
inline void loadBundledFonts() {
    const QString cwd = QDir::currentPath();
    const QString app = QCoreApplication::applicationDirPath();
    const QStringList bases = { cwd + "/fonts", cwd + "/../fonts", app + "/fonts",
                                app + "/../fonts", app + "/../../fonts" };
    for (const QString &base : bases) {
        QDir d(base);
        if (!d.exists()) continue;
        const QStringList files = d.entryList({ "*.ttf", "*.otf" }, QDir::Files);
        for (const QString &f : files) QFontDatabase::addApplicationFont(d.absoluteFilePath(f));
    }
}

inline QString serif() {
    static const QString f = QFontDatabase::families().contains("Fraunces")
                                 ? QStringLiteral("Fraunces") : QStringLiteral("Georgia");
    return f;
}

inline QString sans() {
    static const QString f = [] {
        const QStringList fams = QFontDatabase::families();
        for (const char *c : { "Plus Jakarta Sans", "Manrope", "Segoe UI", "Helvetica Neue", "Arial" })
            if (fams.contains(QString::fromLatin1(c))) return QString::fromLatin1(c);
        return QString("Sans Serif");
    }();
    return f;
}

// ------------------------------------------------------------ style sheet
inline QString pillRule(const QString &tone, const QString &bg, const QString &fg, const QString &bd) {
    return QString("QLabel[pill=\"%1\"] { background:%2; color:%3; border:1px solid %4; "
                   "border-radius:6px; padding:3px 9px; font-size:11px; font-weight:700; }\n")
        .arg(tone, bg, fg, bd);
}

// Mixes two hex colours; used to derive hover/soft tints from the tokens instead
// of hard-coding a second palette.
inline QString mix(const QString &a, const QString &b, double t) {
    const QColor x(a), y(b);
    return QColor::fromRgbF(x.redF() + (y.redF() - x.redF()) * t,
                            x.greenF() + (y.greenF() - x.greenF()) * t,
                            x.blueF() + (y.blueF() - x.blueF()) * t).name();
}

// ---------------------------------------------------------------------------
// The sheet is written with @NAME@ placeholders and substituted from the active
// tokens. The previous version search-and-replaced raw hex values, which meant
// any literal that happened to match a token changed colour too.
// ---------------------------------------------------------------------------
inline QString stylesheet() {
    const Tokens c = tokens();
    const bool dark = isDark();
    const QString hover     = mix(c.surface, c.text, dark ? 0.08 : 0.04);
    const QString hoverHard = mix(c.surface, c.text, dark ? 0.14 : 0.07);
    const QString rowHover  = mix(c.surface, c.accent, dark ? 0.10 : 0.05);
    const QString shadowFg  = mix(c.background, c.text, 0.18);

    QString q = R"QSS(
/* ------------------------------------------------------------------- base */
QWidget { color:@TEXT@; }
QToolTip { background:@TEXTC@; color:@SURFACE@; border:none; padding:6px 9px;
           border-radius:6px; font-size:12px; }
QDialog, QMessageBox { background:@BG@; }
QScrollArea { background:@BG@; border:none; }
QWidget#pageBody, QWidget#canvas { background:@BG@; }
QMenu { background:@SURFACE@; color:@TEXT@; border:1px solid @BORDER@; border-radius:8px; padding:4px; }
QMenu::item { padding:7px 22px 7px 12px; border-radius:5px; }
QMenu::item:selected { background:@ACCENTSOFT@; color:@ACCENTTEXT@; }
QSplitter::handle { background:@BORDER@; }
QSplitter::handle:horizontal { width:1px; }
QSplitter::handle:vertical { height:1px; }

QScrollBar:vertical { background:transparent; width:11px; margin:2px; }
QScrollBar::handle:vertical { background:@BORDER@; border-radius:5px; min-height:34px; }
QScrollBar::handle:vertical:hover { background:@MUTED@; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background:transparent; }
QScrollBar:horizontal { background:transparent; height:11px; margin:2px; }
QScrollBar::handle:horizontal { background:@BORDER@; border-radius:5px; min-width:34px; }
QScrollBar::handle:horizontal:hover { background:@MUTED@; }
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width:0; }
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background:transparent; }

/* ---------------------------------------------------------------- sidebar */
QFrame#sidebar { background:@SIDEBAR@; border-right:1px solid @BORDER@; }
QLabel#brandName { color:@TEXT@; font-size:15px; font-weight:800; letter-spacing:-0.2px; }
QLabel#brandSub { color:@MUTED@; font-size:9px; font-weight:800; letter-spacing:1.1px; }
QLabel#sideSection { color:@MUTED@; font-size:9px; font-weight:800; letter-spacing:1.2px;
                     padding:2px 10px; }
QPushButton[kind="side"] { background:transparent; color:@SIDEBARTEXT@; border:none;
                           border-radius:7px; padding:8px 11px; font-size:13px; font-weight:600;
                           text-align:left; }
QPushButton[kind="side"]:hover { background:@HOVER@; color:@TEXT@; }
QPushButton[kind="side"]:checked { background:@ACCENTSOFT@; color:@ACCENTTEXT@; font-weight:700; }
QPushButton[kind="side"]:focus { border:1px solid @ACCENT@; }

/* ----------------------------------------------------------------- topbar */
QFrame#topbar { background:@SURFACE@; border-bottom:1px solid @BORDER@; }
QLabel#pageTitle { color:@TEXT@; font-size:19px; font-weight:800; letter-spacing:-0.3px; }
QLabel#pageCrumb { color:@MUTED@; font-size:11px; font-weight:600; }
QLabel#rolePill { background:@ACCENTSOFT@; color:@ACCENTTEXT@; border:1px solid @BORDER@;
                  border-radius:6px; padding:3px 9px; font-size:11px; font-weight:700; }
QLabel#userName { color:@TEXT@; font-weight:650; font-size:12px; }
QLabel#avatar { background:@ACCENT@; color:#FFFFFF; border-radius:15px; font-weight:800; font-size:12px; }

/* ------------------------------------------------------------ page header */
QFrame#pageHead { background:transparent; border:none; border-bottom:1px solid @BORDER@; }
QLabel#headTag { color:@MUTED@; font-size:10px; font-weight:800; letter-spacing:1.1px; }
QLabel#headTitle { color:@TEXT@; font-size:23px; font-weight:800; letter-spacing:-0.4px; }
QLabel#headSub { color:@MUTED@; font-size:13px; font-weight:450; }

/* ------------------------------------------------------------------ cards */
QFrame#softCard { background:@SURFACEALT@; border:1px solid @BORDER@; border-radius:9px; }
QFrame#surfaceCard { background:@SURFACE@; border:1px solid @BORDER@; border-radius:8px; }
QFrame#emptyState { background:@SURFACEALT@; border:1px dashed @BORDER@; border-radius:9px; }
QLabel#emptyStateTitle { font-size:13px; font-weight:750; color:@TEXT@; }
QLabel#emptyStateDetail { color:@MUTED@; font-size:12px; }
QFrame#divider { background:@BORDER@; border:none; max-height:1px; min-height:1px; }
QFrame#resumeWorkspaceDivider {
    background:@BORDER@; border:none; min-width:1px; max-width:1px;
}

QLabel[role="h2"] { font-size:15px; font-weight:750; color:@TEXT@; letter-spacing:-0.2px; }
QLabel[role="h3"] { font-size:13px; font-weight:700; color:@TEXT@; }
QLabel[role="muted"] { color:@MUTED@; font-size:12px; }
QLabel[role="eyebrow"] { color:@MUTED@; font-size:10px; font-weight:750; letter-spacing:0.9px; }
QLabel[role="statValue"] { font-size:28px; font-weight:800; color:@TEXT@; letter-spacing:-0.8px; }
QLabel[role="value"] { font-size:13px; font-weight:650; color:@TEXT@; }
QLabel[role="bigName"] { font-size:20px; font-weight:800; color:@TEXT@; letter-spacing:-0.4px; }
QLabel[role="skill"] { background:@SURFACEALT@; color:@TEXT@; border:1px solid @BORDER@;
                       border-radius:6px; padding:3px 9px; font-size:11px; font-weight:600; }
QLabel[role="error"] { color:@DANGER@; background:@DANGERSOFT@; border:1px solid @DANGERLINE@;
                       border-radius:7px; padding:8px 11px; font-size:12px; }

/* ---------------------------------------------------------------- buttons */
QPushButton { font-size:13px; }
QPushButton[kind="primary"] { background:@ACCENT@; color:#FFFFFF; border:1px solid @ACCENT@;
                              border-radius:7px; padding:8px 15px; font-weight:650; }
QPushButton[kind="primary"]:hover { background:@ACCENTDARK@; border-color:@ACCENTDARK@; }
QPushButton[kind="primary"]:disabled { background:@SURFACEALT@; color:@MUTED@; border-color:@BORDER@; }
QPushButton[kind="soft"] { background:@SURFACE@; color:@TEXT@; border:1px solid @BORDER@;
                           border-radius:7px; padding:7px 13px; font-weight:600; }
QPushButton[kind="soft"]:hover { background:@HOVER@; border-color:@MUTED@; }
QPushButton[kind="soft"]:disabled { background:@SURFACEALT@; color:@MUTED@; border-color:@BORDER@; }
QPushButton[kind="ghost"] { background:transparent; color:@TEXT@; border:1px solid @BORDER@;
                            border-radius:7px; padding:7px 13px; font-weight:600; }
QPushButton[kind="ghost"]:hover { background:@HOVER@; }
QPushButton[kind="danger"] { background:@SURFACE@; color:@DANGER@; border:1px solid @DANGERLINE@;
                             border-radius:7px; padding:7px 13px; font-weight:650; }
QPushButton[kind="danger"]:hover { background:@DANGERSOFT@; }
QPushButton[kind="done"] { background:@SUCCESSSOFT@; color:@SUCCESS@; border:1px solid @SUCCESSLINE@;
                           border-radius:7px; padding:7px 13px; font-weight:650; }
QPushButton[kind="link"] { background:transparent; color:@ACCENT@; border:none; font-weight:650;
                           padding:3px 0; text-align:left; }
QPushButton[kind="link"]:hover { color:@ACCENTDARK@; text-decoration:underline; }
QPushButton[kind="chip"] { background:@SURFACE@; color:@MUTED@; border:1px solid @BORDER@;
                           border-radius:7px; padding:6px 13px; font-weight:600; font-size:12px; }
QPushButton[kind="chip"]:hover { background:@HOVER@; color:@TEXT@; }
QPushButton[kind="chip"]:checked { background:@ACCENTSOFT@; color:@ACCENTTEXT@; border-color:@ACCENT@;
                                   font-weight:700; }
QPushButton[kind="role"] { background:@SURFACE@; color:@MUTED@; border:1px solid @BORDER@;
                           border-radius:8px; padding:11px 8px; font-weight:650; font-size:12px; }
QPushButton[kind="role"]:hover { border-color:@ACCENT@; color:@TEXT@; }
QPushButton[kind="role"]:checked { background:@ACCENTSOFT@; border:1px solid @ACCENT@; color:@ACCENTTEXT@; }
QPushButton[kind="nav"] { background:transparent; color:@SIDEBARTEXT@; border:1px solid transparent;
                          border-radius:7px; padding:7px 13px; font-weight:650; font-size:12px; }
QPushButton[kind="nav"]:hover { background:@HOVER@; color:@TEXT@; }
QPushButton[kind="nav"]:checked { background:@ACCENTSOFT@; color:@ACCENTTEXT@; border-color:@ACCENT@; }
QPushButton[hasUnread="true"] { background:@ACCENT@; color:#FFFFFF; border-color:@ACCENT@; font-weight:750; }
QPushButton[hasUnread="true"]:hover { background:@ACCENTDARK@; }
QPushButton[kind="primary"]:focus, QPushButton[kind="soft"]:focus, QPushButton[kind="ghost"]:focus,
QPushButton[kind="danger"]:focus, QPushButton[kind="chip"]:focus, QPushButton[kind="nav"]:focus {
    border:2px solid @ACCENT@; }
QDialogButtonBox QPushButton, QMessageBox QPushButton { background:@ACCENT@; color:#FFFFFF; border:none;
                          border-radius:7px; padding:7px 16px; min-width:74px; font-weight:650; }
QDialogButtonBox QPushButton:hover, QMessageBox QPushButton:hover { background:@ACCENTDARK@; }

/* ----------------------------------------------------------------- inputs */
QLineEdit, QComboBox, QDateEdit, QTimeEdit, QDoubleSpinBox, QSpinBox, QTextEdit {
    background:@SURFACE@; color:@TEXT@; border:1px solid @BORDER@; border-radius:7px;
    padding:7px 10px; font-size:13px;
    selection-background-color:@ACCENT@; selection-color:#FFFFFF; }
QLineEdit:hover, QComboBox:hover, QTextEdit:hover { border-color:@MUTED@; }
QLineEdit:focus, QComboBox:focus, QDateEdit:focus, QTimeEdit:focus,
QDoubleSpinBox:focus, QSpinBox:focus, QTextEdit:focus { border:1px solid @ACCENT@; }
QLineEdit::placeholder { color:@MUTED@; }
QComboBox::drop-down { border:none; width:22px; }
QComboBox QAbstractItemView { background:@SURFACE@; color:@TEXT@; border:1px solid @BORDER@;
    border-radius:7px; selection-background-color:@ACCENTSOFT@; selection-color:@ACCENTTEXT@; }
QCheckBox { spacing:7px; color:@TEXT@; font-size:12px; }
QCheckBox::indicator { width:15px; height:15px; border:1px solid @MUTED@; border-radius:4px;
                       background:@SURFACE@; }
QCheckBox::indicator:checked { background:@ACCENT@; border-color:@ACCENT@; }
QFormLayout QLabel { color:@MUTED@; font-size:12px; font-weight:600; }

/* --------------------------------------------------------------- progress */
QProgressBar { background:@SURFACEALT@; border:none; border-radius:3px; }
QProgressBar::chunk { background:@ACCENT@; border-radius:3px; }
QProgressBar[tone="forest"]::chunk { background:@ACCENT@; }
QProgressBar[tone="amber"]::chunk { background:@WARNING@; }
QProgressBar[tone="danger"]::chunk { background:@DANGER@; }

/* ----------------------------------------------------------------- tables */
QTableWidget { background:transparent; border:none; gridline-color:transparent; outline:0;
               font-size:13px; }
QTableWidget::item { padding:6px 10px; border-bottom:1px solid @BORDER@; }
QTableWidget::item:hover { background:@ROWHOVER@; }
QTableWidget::item:selected { background:@ACCENTSOFT@; color:@TEXT@; }
QHeaderView { background:transparent; }
QHeaderView::section { background:@SURFACEALT@; color:@MUTED@; border:none;
                       border-bottom:1px solid @BORDER@; padding:8px 10px; font-size:10px;
                       font-weight:750; letter-spacing:0.7px; }
QHeaderView::section:hover { color:@TEXT@; background:@HOVER@; }
QListWidget { background:@SURFACE@; color:@TEXT@; border:1px solid @BORDER@; border-radius:7px;
              padding:3px; outline:none; font-size:13px; }
QListWidget::item { padding:7px 8px; border-radius:5px; }
QListWidget::item:hover { background:@HOVER@; }
QListWidget::item:selected { background:@ACCENTSOFT@; color:@ACCENTTEXT@; }

/* --------------------------------------------------------------- calendar */
QFrame#dayCell { background:@SURFACE@; border:1px solid @BORDER@; }
QFrame#dayCell[today="true"] { background:@ACCENTSOFT@; border:1px solid @ACCENT@; }
QFrame#dayCell[other="true"] { background:@SURFACEALT@; }
QLabel[role="dow"] { color:@MUTED@; font-size:10px; font-weight:750; letter-spacing:0.9px; }
QLabel[role="dayNum"] { color:@MUTED@; font-size:12px; font-weight:600; }
QLabel[role="dayNumToday"] { color:@ACCENTTEXT@; font-size:13px; font-weight:800; }
QLabel[role="dayNumOther"] { color:@MUTED@; font-size:12px; }

/* ------------------------------------------------------------------ toast */
QLabel#toast { background:@TEXTC@; color:@SURFACE@; border-left:3px solid @ACCENT@;
               border-radius:8px; padding:11px 16px; font-weight:650; font-size:12px; }
QLabel#toast[tone="success"] { border-left:3px solid @SUCCESS@; }
QLabel#toast[tone="danger"] { border-left:3px solid @DANGER@; }
QLabel#toast[tone="info"] { border-left:3px solid @ACCENT@; }
QFrame#toast { background:@TEXTC@; color:@SURFACE@; border-left:3px solid @ACCENT@; border-radius:8px; }
QFrame#toast QLabel { color:@SURFACE@; font-weight:650; font-size:12px; }

/* --------------------------------------------------------- resume studio */
QSplitter#resumeWorkspaceSplitter::handle { background:@BORDER@; }
QSplitter#resumeWorkspaceSplitter::handle:horizontal { width:1px; margin:0; }
QSplitter#resumeWorkspaceSplitter::handle:vertical { height:1px; margin:0; }
QListWidget#resumeSectionNav { background:transparent; border:none; outline:none; padding:0; }
QListWidget#resumeSectionNav::item { background:transparent; color:@SIDEBARTEXT@;
                                      border:1px solid transparent; border-radius:7px;
                                      padding:8px 10px; font-size:12px; font-weight:600; }
QListWidget#resumeSectionNav::item:hover { background:@HOVER@; color:@TEXT@; }
QListWidget#resumeSectionNav::item:selected { background:@ACCENTSOFT@; color:@ACCENTTEXT@;
                                               border-color:@ACCENT@; font-weight:700; }
QLabel#resumeSectionTitle { color:@TEXT@; font-size:16px; font-weight:750; letter-spacing:-0.2px; }
QLabel#resumePageTitle { color:@TEXT@; font-size:19px; font-weight:800; letter-spacing:-0.3px; }
QTextBrowser#resumePreview { background:#FFFFFF; color:#1A1A1A; border:1px solid @BORDER@;
                              border-radius:2px; padding:0; }
QFrame#resumePreviewCanvas { background:@SURFACEALT@; border:1px solid @BORDER@; border-radius:9px; }
QFrame#resumeNavigationPanel, QWidget#resumeNavigationPanel { background:@SURFACE@; }
QLabel#resumeStatus { color:@MUTED@; font-size:12px; }
QLabel#resumeStatus[role="error"] { color:@DANGER@; background:@DANGERSOFT@;
                                     border:1px solid @DANGERLINE@; border-radius:7px; padding:7px 10px; }
QLabel#resumeScoreHint { color:@MUTED@; font-size:11px; }
QLabel#resumeSectionIcon[complete="true"] { color:@SUCCESS@; font-weight:800; }
QProgressBar#resumeSectionProgress { background:@SURFACEALT@; border:none; border-radius:2px; }
QProgressBar#resumeSectionProgress::chunk { background:@ACCENT@; border-radius:2px; }
QComboBox#resumePreviewZoom { min-width:62px; padding-left:6px; padding-right:16px; }
QLabel#resumePreviewPageCount { font-size:11px; font-weight:650; }
QFrame#interviewPrepReadinessCard, QFrame#interviewPrepResourcesCard {
    background:@SURFACE@; border:1px solid @BORDER@; border-radius:12px;
}
QFrame#interviewPrepProgressPanel {
    background:@SURFACEALT@; border:1px solid @BORDER@; border-radius:10px;
}
QFrame#interviewPrepChecklistRow {
    background:@SURFACEALT@; border:1px solid @BORDER@; border-radius:9px;
}
QFrame#interviewPrepChecklistRow[done="true"] {
    background:@ACCENTSOFT@; border-color:@ACCENT@;
}
QLabel#interviewPrepCheckState[done="true"] { color:@SUCCESS@; font-weight:750; }
QFrame#interviewPrepPracticeCard {
    background:@SURFACEALT@; border:1px solid @BORDER@; border-radius:10px;
}
QFrame#interviewPrepAccordion {
    background:@SURFACE@; border:1px solid @BORDER@; border-radius:9px;
}
QToolButton#interviewPrepAccordionHeader {
    background:@SURFACEALT@; color:@TEXT@; border:none; border-radius:8px;
    padding:10px 12px; text-align:left; font-size:12px; font-weight:700;
}
QToolButton#interviewPrepAccordionHeader:hover { background:@HOVER@; }
QFrame#interviewPrepQuestionRow { background:transparent; border-bottom:1px solid @BORDER@; }
QScrollArea#interviewPrepCompanyScroll { background:transparent; border:none; }
QTabWidget#interviewPrepCompanyTabs::pane { border:none; top:-1px; }
QTabWidget#interviewPrepCompanyTabs QTabBar::tab {
    background:@SURFACEALT@; color:@MUTED@; border:1px solid @BORDER@;
    border-radius:8px; padding:8px 11px; margin:2px 6px 6px 0;
    font-size:11px; font-weight:650;
}
QTabWidget#interviewPrepCompanyTabs QTabBar::tab:selected {
    background:@ACCENTSOFT@; color:@ACCENTTEXT@; border-color:@ACCENT@;
}
QTabWidget#interviewPrepCompanyTabs QTabBar::tab:hover { border-color:@ACCENT@; }

/* ------------------------------------------------------------ auth & landing screen */
QScrollArea#landingScroll { background:#0B1426; border:none; }
QWidget#landingPage { background:#0B1426; color:#F1F5F9; }
QWidget#landingHeader {
    background:rgba(11, 20, 38, 224);
    border-bottom:1px solid rgba(255, 255, 255, 26);
}
QWidget#landingPage[compact="true"] QLabel#landingHeroTitle,
QWidget[landingCompact="true"] QLabel#landingHeroTitle { font-size:30px; }
QWidget#landingPage[compact="true"] QLabel#landingSectionTitle,
QWidget[landingCompact="true"] QLabel#landingSectionTitle { font-size:19px; }
QWidget#landingPage[compact="true"] QLabel#landingBrand,
QWidget[landingCompact="true"] QLabel#landingBrand { font-size:15px; }
QWidget#landingPage[compact="true"] QPushButton#landingPrimary,
QWidget#landingPage[compact="true"] QPushButton#landingSecondary,
QWidget#landingPage[compact="true"] QPushButton#landingGetStarted,
QWidget#landingPage[compact="true"] QPushButton#landingLogin,
QWidget[landingCompact="true"] QPushButton#landingPrimary,
QWidget[landingCompact="true"] QPushButton#landingSecondary,
QWidget[landingCompact="true"] QPushButton#landingGetStarted,
QWidget[landingCompact="true"] QPushButton#landingLogin { padding:7px 10px; font-size:11px; }

QLabel#landingBrand { color:#F8FAFC; font-size:18px; font-weight:800; letter-spacing:-0.3px; }
QLabel#landingTagline { color:#5EEAD4; font-size:9px; font-weight:700; letter-spacing:1.4px; }
QFrame#landingNavPill {
    background:rgba(15, 29, 54, 175);
    border:1px solid rgba(255, 255, 255, 28);
    border-radius:19px;
}
QPushButton#landingNavLink {
    background:transparent; color:#94A3B8; border:none; border-radius:14px;
    padding:7px 12px; font-size:12px; font-weight:600;
}
QPushButton#landingNavLink:hover { background:rgba(45, 212, 191, 24); color:#F8FAFC; }
QPushButton#landingNavLink[active="true"] {
    background:rgba(255, 255, 255, 24); color:#FFFFFF;
}

QPushButton#landingPrimary, QPushButton#landingGetStarted {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10B981, stop:0.55 #14B8A6, stop:1 #2DD4BF);
    color:#041019; border:1px solid rgba(94, 234, 212, 140); border-radius:11px;
    padding:10px 18px; font-weight:800;
}
QPushButton#landingPrimary:hover, QPushButton#landingGetStarted:hover {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #34D399, stop:1 #5EEAD4);
    border-color:#99F6E4;
}
QPushButton#landingSecondary, QPushButton#landingLogin {
    background:rgba(15, 29, 54, 165); color:#E2E8F0;
    border:1px solid rgba(255, 255, 255, 32); border-radius:11px;
    padding:9px 16px; font-weight:650;
}
QPushButton#landingSecondary:hover, QPushButton#landingLogin:hover {
    background:rgba(30, 52, 86, 200); border-color:rgba(45, 212, 191, 110); color:#FFFFFF;
}

QLabel#landingEyebrow {
    background:rgba(16, 185, 129, 28); color:#5EEAD4;
    border:1px solid rgba(45, 212, 191, 75); border-radius:13px;
    padding:5px 12px; font-size:10px; font-weight:800; letter-spacing:1.2px;
}
QLabel#landingHeroTitle { color:#F8FAFC; font-size:44px; font-weight:800; letter-spacing:-1.2px; }
QLabel#landingHeroText { color:#94A3B8; font-size:14px; }
QLabel#landingTrustLine { color:#94A3B8; font-size:12px; font-weight:500; }

QFrame#landingEcosystem, QFrame#landingJourneyPanel, QFrame#landingBenefitCard,
QFrame#landingMetric, QFrame[landingCard="metric"] {
    background:rgba(15, 29, 54, 178);
    border:1px solid rgba(255, 255, 255, 28);
    border-radius:16px;
}
QFrame#landingEcosystem:hover, QFrame#landingJourneyPanel:hover,
QFrame#landingBenefitCard:hover, QFrame#landingMetric:hover, QFrame[landingCard="metric"]:hover {
    border-color:rgba(45, 212, 191, 110);
    background:rgba(19, 36, 66, 198);
}

QLabel#ecosystemTitle { color:#F8FAFC; font-size:18px; font-weight:800; }
QLabel#ecosystemBadge {
    background:rgba(45, 212, 191, 24); color:#5EEAD4;
    border:1px solid rgba(45, 212, 191, 70);
    border-radius:10px; padding:4px 10px; font-size:9px; font-weight:800; letter-spacing:0.9px;
}
QFrame#ecosystemNode {
    background:rgba(11, 20, 38, 185);
    border:1px solid rgba(255, 255, 255, 24);
    border-radius:12px;
}
QFrame#ecosystemNode:hover {
    background:rgba(20, 41, 74, 215);
    border-color:rgba(45, 212, 191, 120);
}
QLabel#ecosystemNodeNumber { color:#2DD4BF; font-size:10px; font-weight:800; letter-spacing:0.6px; }
QLabel#ecosystemNodeName { color:#F8FAFC; font-size:14px; font-weight:750; }
QLabel#ecosystemNodeSub { color:#94A3B8; font-size:12px; }
QFrame#ecosystemDivider { background:rgba(255, 255, 255, 22); min-height:1px; max-height:1px; border:none; }
QFrame#ecosystemPulseBar {
    background:rgba(16, 185, 129, 24);
    border:1px solid rgba(45, 212, 191, 68);
    border-radius:11px;
}
QFrame#ecosystemPulseBar:hover {
    background:rgba(16, 185, 129, 38);
    border-color:rgba(45, 212, 191, 120);
}
QLabel#ecosystemFootLabel { color:#A7F3D0; font-size:12px; font-weight:650; }
QLabel#ecosystemFootValue { color:#2DD4BF; font-size:14px; font-weight:800; }

QLabel#landingSectionTitle { color:#F8FAFC; font-size:24px; font-weight:800; letter-spacing:-0.6px; }
QLabel#landingSectionText { color:#94A3B8; font-size:13px; }
QLabel#landingMetricValue { color:#F8FAFC; font-size:30px; font-weight:800; letter-spacing:-0.8px; }
QLabel#landingMetricTitle { color:#E2E8F0; font-size:13px; font-weight:700; }
QLabel#landingMetricText { color:#94A3B8; font-size:11px; }
QLabel[metricBadge="emerald"] {
    background:rgba(16, 185, 129, 32); color:#6EE7B7;
    border:1px solid rgba(16, 185, 129, 80); border-radius:9px;
    padding:2px 8px; font-size:10px; font-weight:700;
}
QLabel[metricBadge="teal"] {
    background:rgba(45, 212, 191, 28); color:#5EEAD4;
    border:1px solid rgba(45, 212, 191, 80); border-radius:9px;
    padding:2px 8px; font-size:10px; font-weight:700;
}
QLabel[metricBadge="live"] {
    background:rgba(244, 63, 94, 34); color:#FDA4AF;
    border:1px solid rgba(244, 63, 94, 85); border-radius:9px;
    padding:2px 8px; font-size:10px; font-weight:700;
}

QLabel#landingJourneyTitle { color:#F8FAFC; font-size:21px; font-weight:800; letter-spacing:-0.4px; }
QLabel#landingJourneyText { color:#94A3B8; font-size:12px; }
QFrame#journeyStageCard {
    background:rgba(11, 20, 38, 175);
    border:1px solid rgba(255, 255, 255, 24);
    border-radius:12px;
}
QFrame#journeyStageCard:hover {
    border-color:rgba(45, 212, 191, 120);
    background:rgba(16, 36, 62, 210);
}
QLabel#journeyStageTitle { color:#F8FAFC; font-size:13px; font-weight:750; }
QLabel#journeyStageSub { color:#94A3B8; font-size:11px; }

QLabel#landingBenefitTitle { color:#F8FAFC; font-size:14px; font-weight:750; }
QLabel#landingBenefitText { color:#94A3B8; font-size:12px; }
QWidget#landingFooter { border-top:1px solid rgba(255, 255, 255, 24); }
QLabel#landingFooterText { color:#64748B; font-size:11px; }

QFrame#showcase { background:#070D16; }
QLabel#showTitle { color:#F8FAFC; font-size:34px; font-weight:800; letter-spacing:-1px; }
QLabel#showAccentTitle { color:#2DD4BF; font-size:34px; font-weight:800; letter-spacing:-1px; }
QLabel#showSub { color:#94A3B8; font-size:13px; }
QFrame#showMetric { background:rgba(13, 23, 38, 175); border:1px solid rgba(255, 255, 255, 28); border-radius:12px; }
QFrame#showMetric:hover { border-color:rgba(45, 212, 191, 120); background:rgba(18, 34, 56, 200); }
QLabel#showPill { background:rgba(16, 185, 129, 28); border:1px solid rgba(45, 212, 191, 75); color:#5EEAD4;
                  border-radius:12px; padding:5px 12px; font-size:10px; font-weight:800;
                  letter-spacing:1.1px; }
QLabel#showStat { color:#2DD4BF; font-size:20px; font-weight:800; letter-spacing:-0.4px; }
QLabel#showStatLabel { color:#CBD5E1; font-size:11px; font-weight:650; letter-spacing:0.2px; }
QLabel#showPrivacy { color:#94A3B8; font-size:12px; }
QLabel#showBrand { color:#F8FAFC; font-size:21px; font-weight:800; letter-spacing:-0.4px; }
QWidget#compactBrandBar { background:#070D16; border-bottom:1px solid rgba(255, 255, 255, 24); }
QLabel#compactBrandName { color:#F8FAFC; font-size:17px; font-weight:800; letter-spacing:-0.3px; }
QLabel#compactBrandTagline { color:#5EEAD4; font-size:11px; }

/* ----------------------------------------------------- auth portal (dark glass) */
QWidget#authView, QScrollArea#authFormScroll { background:#070D16; border:none; }
QPushButton#authBackLink { background:transparent; color:#5EEAD4; border:none; padding:2px 0;
                            font-size:12px; font-weight:650; text-align:left; }
QPushButton#authBackLink:hover { color:#99F6E4; text-decoration:underline; }
QFrame#authCard {
    background:rgba(13, 23, 38, 178);
    border:1px solid rgba(255, 255, 255, 30);
    border-radius:22px;
}
QFrame#authCard QLabel[role="bigName"] { color:#F8FAFC; font-size:25px; font-weight:800; letter-spacing:-0.5px; }
QFrame#authCard QLabel[role="muted"] { color:#94A3B8; font-size:12px; }
QFrame#authCard QLabel[role="eyebrow"] { color:#94A3B8; font-size:10px; font-weight:750; letter-spacing:1px; }
QFrame#authCard QLabel[role="error"] {
    color:#FDA4AF; background:rgba(244, 63, 94, 34); border:1px solid rgba(244, 63, 94, 95);
    border-radius:10px; padding:9px 12px; font-size:12px;
}
QFrame#authCard QPushButton[kind="role"] {
    background:rgba(7, 13, 22, 165); color:#94A3B8;
    border:1px solid rgba(255, 255, 255, 26); border-radius:10px;
    padding:9px 8px; font-weight:650; font-size:12px;
}
QFrame#authCard QPushButton[kind="role"]:hover {
    border-color:rgba(45, 212, 191, 110); color:#F8FAFC; background:rgba(16, 32, 54, 200);
}
QFrame#authCard QPushButton[kind="role"]:checked {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10B981, stop:1 #2DD4BF);
    border:1px solid #5EEAD4; color:#041019; font-weight:800;
}
QFrame#authCard QLineEdit {
    background:rgba(7, 13, 22, 190); color:#F8FAFC;
    border:1px solid rgba(255, 255, 255, 28); border-radius:10px;
    padding:9px 12px; font-size:13px;
    selection-background-color:#10B981; selection-color:#041019;
}
QFrame#authCard QLineEdit:hover { border-color:rgba(255, 255, 255, 65); }
QFrame#authCard QLineEdit:focus { border:1px solid #2DD4BF; background:rgba(9, 17, 30, 225); }
QFrame#authCard QLineEdit::placeholder { color:#64748B; }
QFrame#authCard QPushButton[kind="soft"] {
    background:rgba(7, 13, 22, 185); color:#CBD5E1;
    border:1px solid rgba(255, 255, 255, 28); border-radius:10px;
    padding:8px 13px; font-weight:650;
}
QFrame#authCard QPushButton[kind="soft"]:hover {
    border-color:rgba(45, 212, 191, 110); color:#FFFFFF; background:rgba(18, 34, 56, 210);
}
QFrame#authCard QCheckBox { color:#CBD5E1; spacing:8px; font-size:12px; }
QFrame#authCard QCheckBox::indicator {
    width:16px; height:16px; border:1px solid rgba(255, 255, 255, 60);
    border-radius:5px; background:rgba(7, 13, 22, 190);
}
QFrame#authCard QCheckBox::indicator:checked {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #10B981, stop:1 #2DD4BF);
    border-color:#5EEAD4;
}
QFrame#authCard QPushButton[kind="primary"] {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10B981, stop:0.55 #14B8A6, stop:1 #2DD4BF);
    color:#041019; border:1px solid rgba(94, 234, 212, 145);
    border-radius:11px; padding:10px 18px; font-size:13px; font-weight:800;
}
QFrame#authCard QPushButton[kind="primary"]:hover {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #34D399, stop:1 #5EEAD4);
    border-color:#99F6E4;
}
QFrame#authCard QPushButton[kind="primary"]:disabled {
    background:rgba(30, 41, 59, 160); color:#64748B; border-color:rgba(255, 255, 255, 20);
}
QFrame#authCard QPushButton[kind="link"] {
    background:transparent; color:#5EEAD4; border:none; font-weight:650; padding:3px 0;
}
QFrame#authCard QPushButton[kind="link"]:hover { color:#99F6E4; text-decoration:underline; }
QFrame#authDemoStrip {
    background:rgba(16, 185, 129, 22);
    border:1px solid rgba(45, 212, 191, 62);
    border-radius:10px;
}
QLabel#authDemoText { color:#A7F3D0; font-size:11px; font-weight:600; }

/* ------------------------------------------- student portal (#070D16 glass) */
QWidget[studentPortal="true"],
QScrollArea#studentPortalPage,
QWidget#studentPortalBody {
    background:#070D16; color:#F1F5F9;
}
QWidget[studentPortal="true"] QScrollArea,
QWidget[studentPortal="true"] QWidget#pageBody {
    background:#070D16; color:#F1F5F9;
}
QWidget[studentPortal="true"] QFrame#sidebar {
    background:rgba(10, 18, 32, 235);
    border-right:1px solid rgba(255, 255, 255, 24);
}
QWidget[studentPortal="true"] QLabel#brandName { color:#F8FAFC; }
QWidget[studentPortal="true"] QLabel#brandSub { color:#5EEAD4; }
QWidget[studentPortal="true"] QLabel#sideSection { color:#64748B; }
QWidget[studentPortal="true"] QPushButton[kind="side"] {
    color:#94A3B8; border-radius:9px; padding:8px 11px;
}
QWidget[studentPortal="true"] QPushButton[kind="side"]:hover {
    background:rgba(255, 255, 255, 16); color:#F8FAFC;
}
QWidget[studentPortal="true"] QPushButton[kind="side"]:checked {
    background:rgba(16, 185, 129, 32); color:#5EEAD4;
    border:1px solid rgba(45, 212, 191, 75); font-weight:750;
}
QLabel#sideDriveBadge {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10B981, stop:1 #2DD4BF);
    color:#041019; border-radius:9px; padding:1px 7px; font-size:10px; font-weight:800;
}
QFrame#sideUserCard {
    background:rgba(13, 23, 38, 195);
    border:1px solid rgba(45, 212, 191, 56);
    border-radius:12px;
}
QLabel#sideUserName { color:#F8FAFC; font-size:12px; font-weight:750; }
QLabel#sideUserMeta { color:#94A3B8; font-size:10px; }

QWidget[studentPortal="true"] QFrame#topbar {
    background:rgba(10, 18, 32, 224);
    border-bottom:1px solid rgba(255, 255, 255, 24);
}
QWidget[studentPortal="true"] QLabel#pageTitle { color:#F8FAFC; font-size:14px; font-weight:700; }
QWidget[studentPortal="true"] QLabel#pageCrumb { color:#94A3B8; font-size:11px; }
QWidget[studentPortal="true"] QPushButton#studentSearchBtn {
    background:rgba(13, 23, 38, 195); color:#94A3B8;
    border:1px solid rgba(255, 255, 255, 28); border-radius:10px;
    padding:7px 14px; font-size:12px; font-weight:500; text-align:left;
}
QWidget[studentPortal="true"] QPushButton#studentSearchBtn:hover {
    border-color:rgba(45, 212, 191, 110); color:#E2E8F0;
}
QWidget[studentPortal="true"] QLabel#rolePill {
    background:rgba(16, 185, 129, 28); color:#5EEAD4;
    border:1px solid rgba(45, 212, 191, 78); border-radius:14px;
    padding:4px 12px; font-size:11px; font-weight:700;
}
QWidget[studentPortal="true"] QLabel#avatar {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #10B981, stop:1 #2DD4BF);
    color:#041019;
}
QWidget[studentPortal="true"] QFrame#topbar QPushButton[kind="soft"] {
    background:rgba(13, 23, 38, 185); color:#E2E8F0;
    border:1px solid rgba(255, 255, 255, 26); border-radius:9px;
}
QWidget[studentPortal="true"] QFrame#topbar QPushButton[kind="soft"]:hover {
    border-color:rgba(45, 212, 191, 115); background:rgba(19, 36, 62, 215);
}
QWidget[studentPortal="true"] QFrame#topbar QPushButton[hasUnread="true"] {
    background:rgba(16, 185, 129, 44); color:#5EEAD4;
    border:1px solid rgba(45, 212, 191, 115);
}

QScrollArea#studentPortalPage QFrame#pageHead,
QWidget[studentPortal="true"] QFrame#pageHead {
    border-bottom:1px solid rgba(255, 255, 255, 24);
}
QScrollArea#studentPortalPage QLabel#headTag,
QWidget[studentPortal="true"] QLabel#headTag { color:#5EEAD4; letter-spacing:1.3px; }
QScrollArea#studentPortalPage QLabel#headTitle,
QWidget[studentPortal="true"] QLabel#headTitle { color:#F8FAFC; font-size:25px; font-weight:800; }
QScrollArea#studentPortalPage QLabel#headSub,
QWidget[studentPortal="true"] QLabel#headSub { color:#94A3B8; }

QFrame#studentGlassCard, QFrame#studentStatCard {
    background:rgba(13, 23, 38, 182);
    border:1px solid rgba(255, 255, 255, 28);
    border-radius:16px;
}
QFrame#studentGlassCard:hover, QFrame#studentStatCard:hover {
    border-color:rgba(45, 212, 191, 105);
}
QFrame#studentSubCard {
    background:rgba(7, 13, 22, 180);
    border:1px solid rgba(255, 255, 255, 24);
    border-radius:12px;
}
QFrame#studentSubCard:hover {
    border-color:rgba(45, 212, 191, 110);
    background:rgba(13, 27, 46, 205);
}
QFrame#studentOfferBanner {
    background:rgba(16, 185, 129, 26);
    border:1px solid rgba(45, 212, 191, 88);
    border-radius:10px;
}
QFrame#studentInterviewBanner {
    background:rgba(56, 189, 248, 22);
    border:1px solid rgba(56, 189, 248, 78);
    border-radius:10px;
}
QFrame#studentChecklistItem {
    background:rgba(7, 13, 22, 150);
    border:1px solid rgba(255, 255, 255, 20);
    border-radius:9px;
}
QFrame#studentChecklistItem[done="true"] {
    border-color:rgba(16, 185, 129, 65);
}
QFrame#studentChecklistItem[done="false"]:hover {
    border-color:rgba(45, 212, 191, 110);
    background:rgba(15, 30, 50, 195);
}

QScrollArea#studentPortalPage QLabel[role="h2"],
QScrollArea#studentPortalPage QLabel[role="h3"],
QScrollArea#studentPortalPage QLabel[role="value"],
QScrollArea#studentPortalPage QLabel[role="statValue"],
QScrollArea#studentPortalPage QLabel[role="bigName"],
QWidget[studentPortal="true"] QLabel[role="h2"],
QWidget[studentPortal="true"] QLabel[role="h3"],
QWidget[studentPortal="true"] QLabel[role="value"],
QWidget[studentPortal="true"] QLabel[role="statValue"],
QWidget[studentPortal="true"] QLabel[role="bigName"] { color:#F8FAFC; }

QScrollArea#studentPortalPage QLabel[role="muted"],
QScrollArea#studentPortalPage QLabel[role="eyebrow"],
QWidget[studentPortal="true"] QLabel[role="muted"],
QWidget[studentPortal="true"] QLabel[role="eyebrow"] { color:#94A3B8; }

QScrollArea#studentPortalPage QLabel[role="skill"],
QWidget[studentPortal="true"] QLabel[role="skill"] {
    background:rgba(16, 185, 129, 24); color:#5EEAD4;
    border:1px solid rgba(45, 212, 191, 65); border-radius:8px;
}
QScrollArea#studentPortalPage QFrame#divider,
QWidget[studentPortal="true"] QFrame#divider { background:rgba(255, 255, 255, 22); }
QScrollArea#studentPortalPage QProgressBar,
QWidget[studentPortal="true"] QProgressBar { background:rgba(255, 255, 255, 22); border-radius:4px; }
QScrollArea#studentPortalPage QProgressBar::chunk,
QWidget[studentPortal="true"] QProgressBar::chunk {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10B981, stop:1 #2DD4BF);
    border-radius:4px;
}

QScrollArea#studentPortalPage QPushButton[kind="primary"],
QWidget[studentPortal="true"] QPushButton[kind="primary"] {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10B981, stop:1 #2DD4BF);
    color:#041019; border:1px solid rgba(94, 234, 212, 140);
    border-radius:9px; font-weight:800;
}
QScrollArea#studentPortalPage QPushButton[kind="primary"]:hover,
QWidget[studentPortal="true"] QPushButton[kind="primary"]:hover {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #34D399, stop:1 #5EEAD4);
}
QScrollArea#studentPortalPage QPushButton[kind="soft"],
QScrollArea#studentPortalPage QPushButton[kind="ghost"],
QWidget[studentPortal="true"] QPushButton[kind="soft"],
QWidget[studentPortal="true"] QPushButton[kind="ghost"] {
    background:rgba(7, 13, 22, 185); color:#E2E8F0;
    border:1px solid rgba(255, 255, 255, 28); border-radius:9px; font-weight:650;
}
QScrollArea#studentPortalPage QPushButton[kind="soft"]:hover,
QScrollArea#studentPortalPage QPushButton[kind="ghost"]:hover,
QWidget[studentPortal="true"] QPushButton[kind="soft"]:hover,
QWidget[studentPortal="true"] QPushButton[kind="ghost"]:hover {
    border-color:rgba(45, 212, 191, 115); background:rgba(18, 34, 56, 210); color:#FFFFFF;
}
QScrollArea#studentPortalPage QPushButton[kind="danger"],
QWidget[studentPortal="true"] QPushButton[kind="danger"] {
    background:rgba(244, 63, 94, 24); color:#FDA4AF;
    border:1px solid rgba(244, 63, 94, 78); border-radius:9px;
}
QScrollArea#studentPortalPage QPushButton[kind="danger"]:hover,
QWidget[studentPortal="true"] QPushButton[kind="danger"]:hover {
    background:rgba(244, 63, 94, 44);
}
QScrollArea#studentPortalPage QPushButton[kind="link"],
QWidget[studentPortal="true"] QPushButton[kind="link"] { color:#5EEAD4; }
QScrollArea#studentPortalPage QPushButton[kind="link"]:hover,
QWidget[studentPortal="true"] QPushButton[kind="link"]:hover { color:#99F6E4; }

QWidget[studentPortal="true"] QFrame#surfaceCard,
QWidget[studentPortal="true"] QFrame#softCard,
QWidget[studentPortal="true"] QFrame#resumeScoreCard,
QWidget[studentPortal="true"] QFrame#resumeWorkspacePanel,
QWidget[studentPortal="true"] QFrame#resumePreviewPanel {
    background:rgba(13, 23, 38, 178);
    border:1px solid rgba(255, 255, 255, 28);
    border-radius:14px;
}
QWidget[studentPortal="true"] QFrame#resumeNavigationPanel,
QWidget[studentPortal="true"] QWidget#resumeNavigationPanel {
    background:rgba(10, 18, 32, 200);
    border-right:1px solid rgba(255, 255, 255, 24);
    border-top-left-radius:14px; border-bottom-left-radius:14px;
}
QWidget[studentPortal="true"] QWidget#resumeEditorPanel {
    background:transparent;
}
QWidget[studentPortal="true"] QListWidget#resumeSectionNav {
    background:transparent; border:none;
}
QWidget[studentPortal="true"] QListWidget#resumeSectionNav::item {
    color:#94A3B8; border:1px solid transparent; border-radius:9px;
}
QWidget[studentPortal="true"] QListWidget#resumeSectionNav::item:hover {
    background:rgba(255, 255, 255, 14); color:#F8FAFC;
}
QWidget[studentPortal="true"] QListWidget#resumeSectionNav::item:selected {
    background:rgba(16, 185, 129, 30); color:#5EEAD4;
    border:1px solid rgba(45, 212, 191, 88);
}
QWidget[studentPortal="true"] QFrame#resumeWorkspaceDivider {
    background:rgba(255, 255, 255, 22);
}
QWidget[studentPortal="true"] QFrame#resumePreviewCanvas {
    background:rgba(7, 13, 22, 220);
    border:1px solid rgba(255, 255, 255, 26);
    border-radius:12px;
}
QWidget[studentPortal="true"] QFrame#interviewPrepReadinessCard,
QWidget[studentPortal="true"] QFrame#interviewPrepResourcesCard {
    background:rgba(13, 23, 38, 182);
    border:1px solid rgba(255, 255, 255, 28);
    border-radius:16px;
}
QWidget[studentPortal="true"] QFrame#interviewPrepProgressPanel,
QWidget[studentPortal="true"] QFrame#interviewPrepPracticeCard {
    background:rgba(7, 13, 22, 185);
    border:1px solid rgba(255, 255, 255, 24);
    border-radius:12px;
}
QWidget[studentPortal="true"] QFrame#interviewPrepChecklistRow {
    background:rgba(7, 13, 22, 175);
    border:1px solid rgba(255, 255, 255, 24);
    border-radius:10px;
}
QWidget[studentPortal="true"] QFrame#interviewPrepChecklistRow[done="true"] {
    background:rgba(16, 185, 129, 26);
    border-color:rgba(45, 212, 191, 90);
}
QWidget[studentPortal="true"] QLabel#interviewPrepCheckState[done="true"] {
    color:#5EEAD4; font-weight:750;
}
QWidget[studentPortal="true"] QFrame#interviewPrepAccordion {
    background:rgba(7, 13, 22, 170);
    border:1px solid rgba(255, 255, 255, 24);
    border-radius:11px;
}
QWidget[studentPortal="true"] QToolButton#interviewPrepAccordionHeader {
    background:rgba(13, 23, 38, 200); color:#F8FAFC;
    border:none; border-radius:10px; padding:10px 12px;
    font-size:12px; font-weight:750;
}
QWidget[studentPortal="true"] QToolButton#interviewPrepAccordionHeader:hover {
    background:rgba(19, 36, 62, 220); color:#5EEAD4;
}
QWidget[studentPortal="true"] QFrame#interviewPrepQuestionRow {
    background:transparent;
    border-bottom:1px solid rgba(255, 255, 255, 18);
}
QWidget[studentPortal="true"] QTabWidget#interviewPrepCompanyTabs QTabBar::tab {
    background:rgba(7, 13, 22, 190); color:#94A3B8;
    border:1px solid rgba(255, 255, 255, 26);
    border-radius:9px; padding:7px 12px; margin:2px 6px 8px 0;
}
QWidget[studentPortal="true"] QTabWidget#interviewPrepCompanyTabs QTabBar::tab:selected {
    background:rgba(16, 185, 129, 32); color:#5EEAD4;
    border-color:rgba(45, 212, 191, 95);
}
QWidget[studentPortal="true"] QTabWidget#interviewPrepCompanyTabs QTabBar::tab:hover {
    border-color:#2DD4BF; color:#F8FAFC;
}
QWidget[studentPortal="true"] QTableWidget {
    background:rgba(7, 13, 22, 165); color:#F1F5F9;
    border:1px solid rgba(255, 255, 255, 24); border-radius:12px;
    gridline-color:rgba(255, 255, 255, 14);
}
QWidget[studentPortal="true"] QLineEdit,
QWidget[studentPortal="true"] QComboBox,
QWidget[studentPortal="true"] QTextEdit {
    background:rgba(7, 13, 22, 195); color:#F8FAFC;
    border:1px solid rgba(255, 255, 255, 28); border-radius:9px;
}
QWidget[studentPortal="true"] QLineEdit:focus,
QWidget[studentPortal="true"] QComboBox:focus,
QWidget[studentPortal="true"] QTextEdit:focus {
    border-color:#2DD4BF;
}

/* ----------------------------------------- recruiter suite (dark glass) */
QWidget[recruiterPortal="true"],
QScrollArea#recruiterPortalPage,
QWidget#recruiterPortalBody {
    background:#070D16; color:#F1F5F9;
}
QWidget[recruiterPortal="true"] QScrollArea,
QWidget[recruiterPortal="true"] QWidget#pageBody {
    background:#070D16; color:#F1F5F9;
}
QWidget[recruiterPortal="true"] QFrame#sidebar {
    background:rgba(10, 18, 32, 238);
    border-right:1px solid rgba(255, 255, 255, 24);
}
QWidget[recruiterPortal="true"] QLabel#brandName { color:#F8FAFC; }
QWidget[recruiterPortal="true"] QLabel#brandSub { color:#5EEAD4; }
QWidget[recruiterPortal="true"] QLabel#sideSection { color:#64748B; }
QWidget[recruiterPortal="true"] QPushButton[kind="side"] {
    color:#94A3B8; border-radius:9px; padding:8px 11px;
}
QWidget[recruiterPortal="true"] QPushButton[kind="side"]:hover {
    background:rgba(255, 255, 255, 16); color:#F8FAFC;
}
QWidget[recruiterPortal="true"] QPushButton[kind="side"]:checked {
    background:rgba(16, 185, 129, 34); color:#5EEAD4;
    border:1px solid rgba(45, 212, 191, 78); font-weight:750;
}
QLabel#sideCalendarBadge {
    background:rgba(16, 185, 129, 34); color:#5EEAD4;
    border:1px solid rgba(45, 212, 191, 75);
    border-radius:8px; padding:1px 7px; font-size:10px; font-weight:750;
}
QWidget[recruiterPortal="true"] QFrame#topbar {
    background:rgba(10, 18, 32, 226);
    border-bottom:1px solid rgba(255, 255, 255, 24);
}
QWidget[recruiterPortal="true"] QLabel#pageTitle { color:#F8FAFC; font-size:14px; font-weight:700; }
QWidget[recruiterPortal="true"] QLabel#pageCrumb { color:#94A3B8; font-size:11px; }
QWidget[recruiterPortal="true"] QPushButton#recruiterSearchBtn {
    background:rgba(13, 23, 38, 195); color:#94A3B8;
    border:1px solid rgba(255, 255, 255, 28); border-radius:10px;
    padding:7px 14px; font-size:12px; font-weight:500; text-align:left;
}
QWidget[recruiterPortal="true"] QPushButton#recruiterSearchBtn:hover {
    border-color:rgba(45, 212, 191, 110); color:#E2E8F0;
}
QWidget[recruiterPortal="true"] QLabel#rolePill {
    background:rgba(16, 185, 129, 28); color:#E2E8F0;
    border:1px solid rgba(45, 212, 191, 75); border-radius:14px;
    padding:4px 12px; font-size:11px; font-weight:700;
}
QWidget[recruiterPortal="true"] QLabel#avatar {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #10B981, stop:1 #2DD4BF);
    color:#041019;
}
QWidget[recruiterPortal="true"] QFrame#topbar QPushButton[kind="soft"] {
    background:rgba(13, 23, 38, 185); color:#E2E8F0;
    border:1px solid rgba(255, 255, 255, 26); border-radius:9px;
}
QWidget[recruiterPortal="true"] QFrame#topbar QPushButton[kind="soft"]:hover {
    border-color:rgba(45, 212, 191, 115); background:rgba(19, 36, 62, 215);
}
QWidget[recruiterPortal="true"] QFrame#topbar QPushButton[hasUnread="true"] {
    background:rgba(16, 185, 129, 44); color:#5EEAD4;
    border:1px solid rgba(45, 212, 191, 115);
}

QFrame#recruiterGlassCard, QFrame#recruiterStatCard {
    background:rgba(13, 23, 38, 182);
    border:1px solid rgba(255, 255, 255, 28);
    border-radius:16px;
}
QFrame#recruiterGlassCard:hover, QFrame#recruiterStatCard:hover {
    border-color:rgba(45, 212, 191, 105);
}
QFrame#recruiterKanbanCol {
    background:rgba(8, 16, 29, 190);
    border:1px solid rgba(255, 255, 255, 24);
    border-radius:12px;
}
QFrame#recruiterKanbanCard {
    background:rgba(15, 28, 48, 200);
    border:1px solid rgba(255, 255, 255, 26);
    border-radius:10px;
}
QFrame#recruiterKanbanCard:hover {
    border-color:rgba(45, 212, 191, 115);
}
QFrame#recruiterSubRow {
    background:rgba(8, 16, 29, 175);
    border:1px solid rgba(255, 255, 255, 22);
    border-radius:11px;
}
QFrame#recruiterSubRow:hover {
    border-color:rgba(45, 212, 191, 95);
}

QScrollArea#recruiterPortalPage QLabel[role="h2"],
QScrollArea#recruiterPortalPage QLabel[role="h3"],
QScrollArea#recruiterPortalPage QLabel[role="value"],
QScrollArea#recruiterPortalPage QLabel[role="statValue"],
QScrollArea#recruiterPortalPage QLabel[role="bigName"],
QWidget[recruiterPortal="true"] QLabel[role="h2"],
QWidget[recruiterPortal="true"] QLabel[role="h3"],
QWidget[recruiterPortal="true"] QLabel[role="value"],
QWidget[recruiterPortal="true"] QLabel[role="statValue"],
QWidget[recruiterPortal="true"] QLabel[role="bigName"] { color:#F8FAFC; }

QScrollArea#recruiterPortalPage QLabel[role="muted"],
QScrollArea#recruiterPortalPage QLabel[role="eyebrow"],
QWidget[recruiterPortal="true"] QLabel[role="muted"],
QWidget[recruiterPortal="true"] QLabel[role="eyebrow"] { color:#94A3B8; }

QScrollArea#recruiterPortalPage QLabel[role="skill"],
QWidget[recruiterPortal="true"] QLabel[role="skill"] {
    background:rgba(255, 255, 255, 16); color:#CBD5E1;
    border:1px solid rgba(255, 255, 255, 28); border-radius:9px; padding:2px 8px;
}
QScrollArea#recruiterPortalPage QFrame#divider,
QWidget[recruiterPortal="true"] QFrame#divider { background:rgba(255, 255, 255, 22); }

QScrollArea#recruiterPortalPage QPushButton[kind="primary"],
QWidget[recruiterPortal="true"] QPushButton[kind="primary"] {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10B981, stop:1 #2DD4BF);
    color:#041019; border:1px solid rgba(94, 234, 212, 145);
    border-radius:10px; padding:8px 15px; font-weight:800;
}
QScrollArea#recruiterPortalPage QPushButton[kind="primary"]:hover,
QWidget[recruiterPortal="true"] QPushButton[kind="primary"]:hover {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #34D399, stop:1 #5EEAD4);
}
QScrollArea#recruiterPortalPage QPushButton[kind="soft"],
QScrollArea#recruiterPortalPage QPushButton[kind="ghost"],
QWidget[recruiterPortal="true"] QPushButton[kind="soft"],
QWidget[recruiterPortal="true"] QPushButton[kind="ghost"] {
    background:rgba(13, 23, 38, 190); color:#E2E8F0;
    border:1px solid rgba(255, 255, 255, 28); border-radius:10px; padding:8px 13px; font-weight:650;
}
QScrollArea#recruiterPortalPage QPushButton[kind="soft"]:hover,
QScrollArea#recruiterPortalPage QPushButton[kind="ghost"]:hover,
QWidget[recruiterPortal="true"] QPushButton[kind="soft"]:hover,
QWidget[recruiterPortal="true"] QPushButton[kind="ghost"]:hover {
    border-color:rgba(45, 212, 191, 115); background:rgba(20, 38, 64, 215); color:#FFFFFF;
}
QScrollArea#recruiterPortalPage QPushButton[kind="done"],
QWidget[recruiterPortal="true"] QPushButton[kind="done"] {
    background:rgba(16, 185, 129, 34); color:#5EEAD4;
    border:1px solid rgba(45, 212, 191, 90); border-radius:10px; font-weight:750;
}
QScrollArea#recruiterPortalPage QPushButton[kind="chip"],
QWidget[recruiterPortal="true"] QPushButton[kind="chip"] {
    background:rgba(13, 23, 38, 175); color:#94A3B8;
    border:1px solid rgba(255, 255, 255, 26); border-radius:14px;
    padding:5px 14px; font-size:12px; font-weight:650;
}
QScrollArea#recruiterPortalPage QPushButton[kind="chip"]:hover,
QWidget[recruiterPortal="true"] QPushButton[kind="chip"]:hover {
    border-color:rgba(45, 212, 191, 95); color:#F8FAFC;
}
QScrollArea#recruiterPortalPage QPushButton[kind="chip"]:checked,
QWidget[recruiterPortal="true"] QPushButton[kind="chip"]:checked {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10B981, stop:1 #2DD4BF);
    color:#041019; border-color:#5EEAD4; font-weight:800;
}
QScrollArea#recruiterPortalPage QTableWidget,
QWidget[recruiterPortal="true"] QTableWidget {
    background:transparent; color:#E2E8F0;
}
QScrollArea#recruiterPortalPage QTableWidget::item,
QWidget[recruiterPortal="true"] QTableWidget::item {
    border-bottom:1px solid rgba(255, 255, 255, 16);
}
QScrollArea#recruiterPortalPage QTableWidget::item:hover,
QWidget[recruiterPortal="true"] QTableWidget::item:hover {
    background:rgba(45, 212, 191, 18);
}
QScrollArea#recruiterPortalPage QHeaderView::section,
QWidget[recruiterPortal="true"] QHeaderView::section {
    background:rgba(8, 16, 29, 200); color:#64748B;
    border-bottom:1px solid rgba(255, 255, 255, 22);
}
QScrollArea#recruiterPortalPage QComboBox,
QWidget[recruiterPortal="true"] QComboBox,
QWidget[recruiterPortal="true"] QLineEdit,
QWidget[recruiterPortal="true"] QTextEdit {
    background:rgba(7, 13, 22, 195); color:#F8FAFC;
    border:1px solid rgba(255, 255, 255, 28); border-radius:9px;
}
QScrollArea#recruiterPortalPage QComboBox QAbstractItemView,
QWidget[recruiterPortal="true"] QComboBox QAbstractItemView {
    background:#0D1726; color:#F8FAFC; border:1px solid rgba(45, 212, 191, 80);
}
QWidget[recruiterPortal="true"] QFrame#surfaceCard,
QWidget[recruiterPortal="true"] QFrame#softCard {
    background:rgba(13, 23, 38, 182);
    border:1px solid rgba(255, 255, 255, 28);
    border-radius:14px;
}

/* ---------------------------------------- placement office (dark glass) */
QWidget[placementPortal="true"],
QScrollArea#placementPortalPage,
QWidget#placementPortalBody {
    background:#070D16; color:#F1F5F9;
}
QWidget[placementPortal="true"] QScrollArea,
QWidget[placementPortal="true"] QWidget#pageBody {
    background:#070D16; color:#F1F5F9;
}
QWidget[placementPortal="true"] QFrame#sidebar {
    background:rgba(10, 18, 32, 238);
    border-right:1px solid rgba(255, 255, 255, 24);
}
QWidget[placementPortal="true"] QLabel#brandName { color:#F8FAFC; }
QWidget[placementPortal="true"] QLabel#brandSub { color:#5EEAD4; }
QWidget[placementPortal="true"] QLabel#sideSection { color:#64748B; }
QWidget[placementPortal="true"] QPushButton[kind="side"] {
    color:#94A3B8; border-radius:9px; padding:7px 11px;
}
QWidget[placementPortal="true"] QPushButton[kind="side"]:hover {
    background:rgba(255, 255, 255, 16); color:#F8FAFC;
}
QWidget[placementPortal="true"] QPushButton[kind="side"]:checked {
    background:rgba(16, 185, 129, 34); color:#5EEAD4;
    border:1px solid rgba(45, 212, 191, 78); font-weight:750;
}
QLabel#sideCountBadge {
    background:rgba(255, 255, 255, 20); color:#CBD5E1;
    border:1px solid rgba(255, 255, 255, 28);
    border-radius:8px; padding:1px 7px; font-size:10px; font-weight:700;
}
QLabel#sideSubMeta { color:#64748B; font-size:10px; padding-left:11px; }

QWidget[placementPortal="true"] QFrame#topbar {
    background:rgba(10, 18, 32, 226);
    border-bottom:1px solid rgba(255, 255, 255, 24);
}
QWidget[placementPortal="true"] QLabel#pageTitle { color:#F8FAFC; font-size:14px; font-weight:700; }
QWidget[placementPortal="true"] QLabel#pageCrumb { color:#94A3B8; font-size:11px; }
QWidget[placementPortal="true"] QPushButton#placementSearchBtn {
    background:rgba(13, 23, 38, 195); color:#94A3B8;
    border:1px solid rgba(255, 255, 255, 28); border-radius:10px;
    padding:7px 14px; font-size:12px; font-weight:500; text-align:left;
}
QWidget[placementPortal="true"] QPushButton#placementSearchBtn:hover {
    border-color:rgba(45, 212, 191, 110); color:#E2E8F0;
}
QWidget[placementPortal="true"] QLabel#rolePill {
    background:rgba(16, 185, 129, 24); color:#CBD5E1;
    border:1px solid rgba(255, 255, 255, 32); border-radius:14px;
    padding:4px 12px; font-size:11px; font-weight:700;
}
QWidget[placementPortal="true"] QLabel#avatar {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #10B981, stop:1 #2DD4BF);
    color:#041019;
}
QWidget[placementPortal="true"] QFrame#topbar QPushButton[kind="soft"] {
    background:rgba(13, 23, 38, 185); color:#E2E8F0;
    border:1px solid rgba(255, 255, 255, 26); border-radius:9px;
}
QWidget[placementPortal="true"] QFrame#topbar QPushButton[kind="soft"]:hover {
    border-color:rgba(45, 212, 191, 115); background:rgba(19, 36, 62, 215);
}
QWidget[placementPortal="true"] QFrame#topbar QPushButton[hasUnread="true"] {
    background:rgba(244, 63, 94, 34); color:#FDA4AF;
    border:1px solid rgba(244, 63, 94, 95);
}

QFrame#placementGlassCard, QFrame#placementStatCard {
    background:rgba(13, 23, 38, 182);
    border:1px solid rgba(255, 255, 255, 28);
    border-radius:16px;
}
QFrame#placementGlassCard:hover, QFrame#placementStatCard:hover {
    border-color:rgba(45, 212, 191, 105);
}
QFrame#placementSubRow {
    background:rgba(8, 16, 29, 175);
    border:1px solid rgba(255, 255, 255, 22);
    border-radius:11px;
}
QFrame#placementSubRow:hover {
    border-color:rgba(45, 212, 191, 95);
}
QWidget[placementPortal="true"] QFrame#pageHead {
    border-bottom:1px solid rgba(255, 255, 255, 24);
}
QWidget[placementPortal="true"] QLabel#headTag { color:#5EEAD4; }
QWidget[placementPortal="true"] QLabel#headTitle { color:#F8FAFC; }
QWidget[placementPortal="true"] QLabel#headSub { color:#94A3B8; }

QScrollArea#placementPortalPage QLabel[role="h2"],
QScrollArea#placementPortalPage QLabel[role="h3"],
QScrollArea#placementPortalPage QLabel[role="value"],
QScrollArea#placementPortalPage QLabel[role="statValue"],
QScrollArea#placementPortalPage QLabel[role="bigName"],
QWidget[placementPortal="true"] QLabel[role="h2"],
QWidget[placementPortal="true"] QLabel[role="h3"],
QWidget[placementPortal="true"] QLabel[role="value"],
QWidget[placementPortal="true"] QLabel[role="statValue"],
QWidget[placementPortal="true"] QLabel[role="bigName"] { color:#F8FAFC; }

QScrollArea#placementPortalPage QLabel[role="muted"],
QScrollArea#placementPortalPage QLabel[role="eyebrow"],
QWidget[placementPortal="true"] QLabel[role="muted"],
QWidget[placementPortal="true"] QLabel[role="eyebrow"] { color:#94A3B8; }

QWidget[placementPortal="true"] QFrame#divider { background:rgba(255, 255, 255, 22); }
QWidget[placementPortal="true"] QProgressBar { background:rgba(255, 255, 255, 20); border-radius:4px; }
QWidget[placementPortal="true"] QProgressBar::chunk {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10B981, stop:1 #2DD4BF);
    border-radius:4px;
}
QWidget[placementPortal="true"] QPushButton[kind="primary"] {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10B981, stop:1 #2DD4BF);
    color:#041019; border:1px solid rgba(94, 234, 212, 145);
    border-radius:10px; padding:8px 15px; font-weight:800;
}
QWidget[placementPortal="true"] QPushButton[kind="primary"]:hover {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #34D399, stop:1 #5EEAD4);
}
QWidget[placementPortal="true"] QPushButton[kind="soft"],
QWidget[placementPortal="true"] QPushButton[kind="ghost"] {
    background:rgba(13, 23, 38, 190); color:#E2E8F0;
    border:1px solid rgba(255, 255, 255, 28); border-radius:10px; padding:8px 13px; font-weight:650;
}
QWidget[placementPortal="true"] QPushButton[kind="soft"]:hover,
QWidget[placementPortal="true"] QPushButton[kind="ghost"]:hover {
    border-color:rgba(45, 212, 191, 115); background:rgba(20, 38, 64, 215); color:#FFFFFF;
}
QWidget[placementPortal="true"] QPushButton[kind="link"] { color:#5EEAD4; }
QWidget[placementPortal="true"] QPushButton[kind="link"]:hover { color:#99F6E4; }

QWidget[placementPortal="true"] QTableWidget { background:transparent; color:#E2E8F0; }
QWidget[placementPortal="true"] QTableWidget::item { border-bottom:1px solid rgba(255, 255, 255, 16); }
QWidget[placementPortal="true"] QTableWidget::item:hover { background:rgba(45, 212, 191, 18); }
QWidget[placementPortal="true"] QHeaderView::section {
    background:rgba(8, 16, 29, 200); color:#64748B;
    border-bottom:1px solid rgba(255, 255, 255, 22);
}
QWidget[placementPortal="true"] QComboBox,
QWidget[placementPortal="true"] QLineEdit,
QWidget[placementPortal="true"] QTextEdit {
    background:rgba(7, 13, 22, 195); color:#F8FAFC;
    border:1px solid rgba(255, 255, 255, 28); border-radius:9px;
}
QWidget[placementPortal="true"] QFrame#surfaceCard,
QWidget[placementPortal="true"] QFrame#softCard {
    background:rgba(13, 23, 38, 182);
    border:1px solid rgba(255, 255, 255, 28);
    border-radius:14px;
}
)QSS";

    q += pillRule("success", "@SUCCESSSOFT@", "@SUCCESS@", "@SUCCESSLINE@");
    q += pillRule("info",    "@ACCENTSOFT@",  "@ACCENTTEXT@", "@BORDER@");
    q += pillRule("warning", "@WARNSOFT@",    "@WARNING@", "@WARNLINE@");
    q += pillRule("danger",  "@DANGERSOFT@",  "@DANGER@",  "@DANGERLINE@");
    q += pillRule("neutral", "@SURFACEALT@",  "@MUTED@",   "@BORDER@");
    q += pillRule("amber",   "@WARNSOFT@",    "@WARNING@", "@WARNLINE@");
    q += R"QSS(
QLabel[pillSize="small"] { padding:1px 5px; font-size:10px; border-radius:5px; }
)QSS";

    if (dark) {
        q += R"QSS(
/* -------------------------------- global #070D16 glass + emerald-teal skin */
QDialog, QMessageBox { background:#070D16; color:#F1F5F9; border:1px solid rgba(255, 255, 255, 24); }
QMenu { background:#0D1726; color:#F1F5F9; border:1px solid rgba(45, 212, 191, 80); border-radius:10px; padding:6px; }
QMenu::item { padding:7px 22px 7px 12px; border-radius:6px; }
QMenu::item:selected { background:rgba(16, 185, 129, 36); color:#5EEAD4; }
QFrame#surfaceCard, QFrame#softCard {
    background:rgba(13, 23, 38, 190); border:1px solid rgba(255, 255, 255, 26); border-radius:14px;
}
QFrame#dayCell { background:rgba(13, 23, 38, 185); border:1px solid rgba(255, 255, 255, 24); border-radius:8px; }
QFrame#dayCell[today="true"] { background:rgba(16, 185, 129, 28); border:1px solid #2DD4BF; }
QFrame#dayCell[other="true"] { background:rgba(7, 13, 22, 150); }
QPushButton[kind="primary"] {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10B981, stop:1 #2DD4BF);
    color:#041019; border:1px solid rgba(94, 234, 212, 145); border-radius:10px; font-weight:800;
}
QPushButton[kind="primary"]:hover {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #34D399, stop:1 #5EEAD4);
}
QPushButton[kind="soft"], QPushButton[kind="ghost"] {
    background:rgba(13, 23, 38, 195); color:#E2E8F0;
    border:1px solid rgba(255, 255, 255, 28); border-radius:10px; font-weight:650;
}
QPushButton[kind="soft"]:hover, QPushButton[kind="ghost"]:hover {
    border-color:rgba(45, 212, 191, 115); background:rgba(20, 38, 64, 220); color:#FFFFFF;
}
QPushButton[kind="chip"] {
    background:rgba(13, 23, 38, 185); color:#94A3B8;
    border:1px solid rgba(255, 255, 255, 26); border-radius:14px;
}
QPushButton[kind="chip"]:checked {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10B981, stop:1 #2DD4BF);
    color:#041019; border-color:#5EEAD4; font-weight:800;
}
QDialogButtonBox QPushButton, QMessageBox QPushButton {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10B981, stop:1 #2DD4BF);
    color:#041019; border:none; border-radius:9px; padding:7px 16px; font-weight:800;
}
QLineEdit, QComboBox, QDateEdit, QTimeEdit, QDoubleSpinBox, QSpinBox, QTextEdit, QListWidget {
    background:rgba(7, 13, 22, 200); color:#F8FAFC;
    border:1px solid rgba(255, 255, 255, 28); border-radius:9px;
}
QLineEdit:focus, QComboBox:focus, QDateEdit:focus, QTimeEdit:focus,
QDoubleSpinBox:focus, QSpinBox:focus, QTextEdit:focus { border-color:#2DD4BF; }
QComboBox QAbstractItemView { background:#0D1726; color:#F8FAFC; border:1px solid rgba(45, 212, 191, 80); }
QHeaderView::section { background:rgba(8, 16, 29, 210); color:#64748B; border-bottom:1px solid rgba(255, 255, 255, 22); }
QTableWidget::item { border-bottom:1px solid rgba(255, 255, 255, 16); }
QTableWidget::item:hover { background:rgba(45, 212, 191, 18); }
QProgressBar { background:rgba(255, 255, 255, 20); border-radius:4px; }
QProgressBar::chunk {
    background:qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10B981, stop:1 #2DD4BF);
    border-radius:4px;
}
QFrame#resumeNavigationPanel, QWidget#resumeNavigationPanel {
    background:rgba(13, 23, 38, 190); border:1px solid rgba(255, 255, 255, 24); border-radius:12px;
}
QFrame#resumePreviewCanvas {
    background:rgba(11, 20, 38, 220); border:1px solid rgba(255, 255, 255, 26); border-radius:12px;
}
QFrame#emptyState {
    background:rgba(13, 23, 38, 145); border:1px dashed rgba(255, 255, 255, 34); border-radius:14px;
}
QPushButton[kind="danger"] {
    background:rgba(244, 63, 94, 26); color:#FDA4AF;
    border:1px solid rgba(244, 63, 94, 82); border-radius:10px; font-weight:650;
}
QPushButton[kind="danger"]:hover { background:rgba(244, 63, 94, 46); }
QPushButton[kind="done"] {
    background:rgba(16, 185, 129, 32); color:#5EEAD4;
    border:1px solid rgba(45, 212, 191, 88); border-radius:10px; font-weight:750;
}
QPushButton[kind="link"] { color:#5EEAD4; }
QPushButton[kind="link"]:hover { color:#99F6E4; }
QFrame#pageHead { border-bottom:1px solid rgba(255, 255, 255, 22); }
QLabel#headTag { color:#5EEAD4; letter-spacing:1.2px; }
QLabel#headTitle { color:#F8FAFC; }
QLabel#headSub { color:#94A3B8; }
)QSS";
    }

    // The auth/landing screen uses a dedicated dark-navy SaaS palette in both modes.
    const QString landingBg      = QStringLiteral("#0B1426");
    const QString landingSurface = QStringLiteral("#0F1D36");
    const QString landingBorder  = QStringLiteral("#1E3354");
    const QString landingFg      = QStringLiteral("#F1F5F9");
    const QString landingMuted   = QStringLiteral("#94A3B8");

    const QHash<QString, QString> map {
        { "@TEXT@", c.text }, { "@TEXTC@", mix(c.text, "#000000", dark ? 0.0 : 0.05) },
        { "@MUTED@", c.textMuted }, { "@BG@", c.background },
        { "@SURFACE@", c.surface }, { "@SURFACEALT@", c.surfaceAlt },
        { "@BORDER@", c.border }, { "@ACCENT@", c.accent },
        { "@ACCENTDARK@", c.primaryDark }, { "@ACCENTSOFT@", c.accentSoft },
        { "@ACCENTTEXT@", c.accentText }, { "@SIDEBAR@", c.sidebar },
        { "@SIDEBARTEXT@", c.sidebarText }, { "@HOVER@", hover },
        { "@HOVERHARD@", hoverHard }, { "@ROWHOVER@", rowHover },
        { "@SHADOW@", shadowFg },
        { "@SUCCESS@", c.success }, { "@SUCCESSSOFT@", mix(c.surface, c.success, dark ? 0.16 : 0.10) },
        { "@SUCCESSLINE@", mix(c.border, c.success, 0.35) },
        { "@WARNING@", c.warning }, { "@WARNSOFT@", mix(c.surface, c.warning, dark ? 0.16 : 0.12) },
        { "@WARNLINE@", mix(c.border, c.warning, 0.35) },
        { "@DANGER@", c.danger }, { "@DANGERSOFT@", mix(c.surface, c.danger, dark ? 0.16 : 0.08) },
        { "@DANGERLINE@", mix(c.border, c.danger, 0.35) },
        { "@LBG@", landingBg }, { "@LSURFACE@", landingSurface },
        { "@LBORDER@", landingBorder }, { "@LFG@", landingFg },
        { "@LMUTED@", landingMuted }, { "@LHOVER@", mix(landingBg, landingFg, 0.08) }
    };
    for (auto it = map.cbegin(); it != map.cend(); ++it) q.replace(it.key(), it.value());
    return q;
}

inline void applyPalette(QApplication &app) {
    const Tokens color = tokens();
    QPalette palette = app.palette();
    palette.setColor(QPalette::Window, QColor(color.background));
    palette.setColor(QPalette::Base, QColor(color.surface));
    palette.setColor(QPalette::AlternateBase, QColor(color.background));
    palette.setColor(QPalette::Button, QColor(color.surface));
    palette.setColor(QPalette::Mid, QColor(color.border));
    palette.setColor(QPalette::WindowText, QColor(color.text));
    palette.setColor(QPalette::Text, QColor(color.text));
    palette.setColor(QPalette::ButtonText, QColor(color.text));
    palette.setColor(QPalette::PlaceholderText, QColor(color.textMuted));
    palette.setColor(QPalette::Highlight, QColor(color.primary));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    app.setPalette(palette);
}

inline void install(QApplication &app) {
    QSettings settings;
    if (!settings.value("theme/glassDefaultApplied", false).toBool()) {
        settings.setValue("theme/mode", "Dark");
        settings.setValue("theme/glassDefaultApplied", true);
    }
    invalidateTokens();
    loadBundledFonts();
    app.setStyle("Fusion");               // consistent rendering for style sheets
    QFont f(sans());
    const QString size = QSettings().value("theme/fontSize", "Medium").toString();
    f.setPixelSize(size == "Small" ? 11 : size == "Large" ? 15 : 13);
    app.setFont(f);
    applyPalette(app);
    app.setStyleSheet(stylesheet());
}

inline void refresh(QApplication &app) {
    invalidateTokens();
    const QString size = QSettings().value("theme/fontSize", "Medium").toString();
    QFont f(sans());
    f.setPixelSize(size == "Small" ? 11 : size == "Large" ? 15 : 13);
    app.setFont(f);
    applyPalette(app);
    app.setStyleSheet(stylesheet());
}

inline QIcon appIcon() {
    QPixmap pixmap(64, 64);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(QColor(tokens().accent));
    painter.setPen(Qt::NoPen);
    painter.drawRoundedRect(2, 2, 60, 60, 14, 14);
    painter.setPen(QColor("#FFFFFF"));
    QFont font(sans(), 32, QFont::ExtraBold);
    painter.setFont(font);
    painter.drawText(pixmap.rect(), Qt::AlignCenter, "P");
    return QIcon(pixmap);
}

// ---------------------------------------------------------------- helpers
inline QLabel *label(const QString &text, const char *role = nullptr, QWidget *parent = nullptr,
                     bool wrap = false) {
    auto *l = new QLabel(text, parent);
    l->setTextFormat(Qt::PlainText);
    if (role) l->setProperty("role", QString::fromLatin1(role));
    l->setWordWrap(wrap);
    return l;
}

inline QLabel *pill(const QString &text, const QString &tone) {
    auto *l = new QLabel(text);
    l->setTextFormat(Qt::PlainText);
    l->setProperty("pill", tone);
    l->setAlignment(Qt::AlignCenter);
    l->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    return l;
}

// Maps any status text ("Offer Extended", "Under Review" ...) to a pill colour.
inline QString toneFor(const QString &status) {
    const QString s = status.toLower();
    if (s.contains("not selected") || s.contains("reject") || s.contains("closed")) return "danger";
    if (s.contains("offer") || s.contains("selected") || s.contains("confirmed") || s.contains("placed")) return "success";
    if (s.contains("completed") || s.contains("registered") || s == "applied") return "neutral";
    if (s.contains("open") || s.contains("assessment")) return "info";
    return "warning";   // interview, scheduled, shortlisted, review, awaiting, test ...
}

inline QLabel *statusPill(const QString &status) { return pill(status, toneFor(status)); }

// Painted directly: no style sheet parsing per instance, so long lists stay fast.
class LogoTile : public QWidget {
    QString text;
    bool accented;
    int sz;

public:
    LogoTile(const QString &t, bool useAccent, int size)
        : text(t), accented(useAccent), sz(size) { setFixedSize(size, size); }

protected:
    void paintEvent(QPaintEvent *) override {
        const Tokens c = tokens();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r(rect());
        if (isDark()) {
            if (accented) {
                QLinearGradient g(r.topLeft(), r.bottomRight());
                g.setColorAt(0.0, QColor("#10B981"));
                g.setColorAt(1.0, QColor("#2DD4BF"));
                p.setPen(Qt::NoPen);
                p.setBrush(g);
            } else {
                p.setPen(QPen(QColor(45, 212, 191, 80), 1));
                p.setBrush(QColor(16, 185, 129, 32));
            }
            p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), sz / 3.2, sz / 3.2);
            QFont f(sans());
            f.setPixelSize(qMax(9, int(sz / 2.6)));
            f.setWeight(QFont::ExtraBold);
            f.setLetterSpacing(QFont::AbsoluteSpacing, -0.3);
            p.setFont(f);
            p.setPen(QColor(accented ? QStringLiteral("#041019") : QStringLiteral("#5EEAD4")));
            p.drawText(rect(), Qt::AlignCenter, text);
            return;
        }
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(accented ? c.accent : c.accentSoft));
        p.drawRoundedRect(rect(), sz / 3.2, sz / 3.2);
        QFont f(sans());
        f.setPixelSize(qMax(9, int(sz / 2.6)));
        f.setWeight(QFont::ExtraBold);
        f.setLetterSpacing(QFont::AbsoluteSpacing, -0.3);
        p.setFont(f);
        p.setPen(QColor(accented ? QStringLiteral("#FFFFFF") : c.accentText));
        p.drawText(rect(), Qt::AlignCenter, text);
    }
};

inline QWidget *logo(const QString &initials, bool amber = false, int size = 44) {
    return new LogoTile(initials, amber, size);
}

inline QPushButton *button(const QString &text, const char *kind = "primary") {
    auto *b = new QPushButton(text);
    b->setProperty("kind", QString::fromLatin1(kind));
    b->setCursor(Qt::PointingHandCursor);
    b->setFocusPolicy(Qt::TabFocus);
    const QString k = QString::fromLatin1(kind);
    if (k == "chip" || k == "nav" || k == "role") b->setCheckable(true);
    return b;
}

inline void shadow(QWidget *w, int blur = 30, int dy = 8, int alpha = 30) {
    auto *fx = new QGraphicsDropShadowEffect(w);
    fx->setBlurRadius(blur);
    fx->setOffset(0, dy);
    fx->setColor(QColor(60, 45, 30, alpha));
    w->setGraphicsEffect(fx);
}

// A flat surface panel: 1px border, 9px radius, and a single 1px shadow line
// under the bottom edge. The old card stacked four translucent rounded rects to
// fake a drop shadow, which read as a soft blur and dated the whole UI.
// (Painted rather than styled so long scrolling lists stay fast.)
class CardFrame : public QFrame {
    int radius;

public:
    explicit CardFrame(int r = 9, QWidget *parent = nullptr) : QFrame(parent), radius(r) {}

protected:
    void paintEvent(QPaintEvent *) override {
        const Tokens c = tokens();
        const QWidget *win = window();
        const bool glass = isDark() || (win && (win->property("studentPortal").toBool() ||
                                                win->property("recruiterPortal").toBool() ||
                                                win->property("placementPortal").toBool()));
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -1.5);
        const int rad = glass ? qMax(radius, 14) : radius;
        if (glass) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0, 60));
            p.drawRoundedRect(r.translated(0, 2), rad, rad);
            p.setBrush(QColor(13, 23, 38, 198));
            p.setPen(QPen(QColor(255, 255, 255, 30), 1));
            p.drawRoundedRect(r, rad, rad);
        } else {
            QColor edge(c.text);
            edge.setAlpha(12);
            p.setPen(Qt::NoPen);
            p.setBrush(edge);
            p.drawRoundedRect(r.translated(0, 1), rad, rad);
            p.setBrush(QColor(c.surface));
            p.setPen(QPen(QColor(c.border), 1));
            p.drawRoundedRect(r, rad, rad);
        }
    }
};

// Page header. The old "hero" was a dark gradient slab with amber trim on top of
// every page, which ate the first 170px of vertical space and competed with the
// content for attention. This is a plain typographic header with a rule under
// it: title, one line of context, actions on the right.
class HeroFrame : public QFrame {
    QBoxLayout *contentLayout = nullptr;
    QBoxLayout *actionLayout = nullptr;

public:
    explicit HeroFrame(int = 0, QWidget *parent = nullptr) : QFrame(parent) {
        setObjectName("pageHead");
        setAttribute(Qt::WA_StyledBackground, true);
    }

    void setResponsiveLayouts(QBoxLayout *content, QBoxLayout *actions) {
        contentLayout = content;
        actionLayout = actions;
        updateResponsiveLayout();
    }

protected:
    void resizeEvent(QResizeEvent *event) override {
        QFrame::resizeEvent(event);
        updateResponsiveLayout();
    }

private:
    void updateResponsiveLayout() {
        const bool compact = width() < 680;
        if (property("compact").toBool() != compact) {
            setProperty("compact", compact);
            style()->unpolish(this);
            style()->polish(this);
        }
        if (contentLayout) {
            contentLayout->setDirection(compact ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
            contentLayout->setContentsMargins(0, 2, 0, compact ? 14 : 16);
            contentLayout->setSpacing(compact ? 12 : 20);
        }
        if (actionLayout) {
            actionLayout->setDirection(compact ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
            actionLayout->setSpacing(8);
        }
    }
};

inline QFrame *card(bool = true) { return new CardFrame(9); }

inline QFrame *divider() {
    auto *f = new QFrame;
    f->setObjectName("divider");
    f->setFixedHeight(1);
    return f;
}

inline QVBoxLayout *vbox(QWidget *w, int margin = 16, int spacing = 10) {
    auto *l = new QVBoxLayout(w);
    l->setContentsMargins(margin, margin - 2, margin, margin - 2);
    l->setSpacing(spacing);
    return l;
}

inline QHBoxLayout *hbox(QWidget *w, int margin = 0, int spacing = 12) {
    auto *l = new QHBoxLayout(w);
    l->setContentsMargins(margin, margin, margin, margin);
    l->setSpacing(spacing);
    return l;
}

inline void clearLayout(QLayout *l) {
    while (QLayoutItem *it = l->takeAt(0)) {
        if (QWidget *w = it->widget()) { w->hide(); w->deleteLater(); }
        else if (QLayout *cl = it->layout()) clearLayout(cl);
        delete it;
    }
}

// Left-aligned wrapper (used for buttons / pills inside table cells)
inline QWidget *cell(QWidget *w, int margin = 8) {
    auto *c = new QWidget;
    auto *h = new QHBoxLayout(c);
    h->setContentsMargins(margin, 0, margin, 0);
    h->addWidget(w);
    h->addStretch();
    return c;
}

inline QWidget *cellRow(const QList<QWidget *> &ws, int margin = 8) {
    auto *c = new QWidget;
    auto *h = new QHBoxLayout(c);
    h->setContentsMargins(margin, 0, margin, 0);
    h->setSpacing(8);
    for (QWidget *w : ws) h->addWidget(w);
    h->addStretch();
    return c;
}

class ResponsiveSectionHeader : public QWidget {
    QBoxLayout *box;

public:
    explicit ResponsiveSectionHeader(QWidget *parent = nullptr)
        : QWidget(parent), box(new QBoxLayout(QBoxLayout::LeftToRight, this)) {
        box->setContentsMargins(0, 0, 0, 0);
        box->setSpacing(10);
    }

    QBoxLayout *boxLayout() const { return box; }

protected:
    void resizeEvent(QResizeEvent *event) override {
        QWidget::resizeEvent(event);
        box->setDirection(width() < 500 ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    }
};

inline QWidget *sectionHead(const QString &title, const QString &sub = QString(),
                            QWidget *trailing = nullptr) {
    auto *w = new ResponsiveSectionHeader;
    auto *h = w->boxLayout();
    auto *v = new QVBoxLayout;
    v->setSpacing(2);
    v->addWidget(label(title, "h2"));
    if (!sub.isEmpty()) v->addWidget(label(sub, "muted", nullptr, true));
    h->addLayout(v, 1);
    if (trailing) h->addWidget(trailing, 0, Qt::AlignTop);
    return w;
}

inline QFrame *emptyState(const QString &title, const QString &detail) {
    auto *frame = new QFrame;
    frame->setObjectName("emptyState");
    frame->setMinimumHeight(112);
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(5);
    layout->addStretch();
    auto *heading = label(title, "h3");
    heading->setObjectName("emptyStateTitle");
    heading->setAlignment(Qt::AlignCenter);
    auto *description = label(detail, "muted", nullptr, true);
    description->setObjectName("emptyStateDetail");
    description->setAlignment(Qt::AlignCenter);
    layout->addWidget(heading);
    layout->addWidget(description);
    layout->addStretch();
    return frame;
}

inline QFrame *hero(const QString &tag, const QString &title, const QString &sub,
                    const QList<QPushButton *> &actions = {}) {
    auto *f = new HeroFrame(0);
    auto *h = new QBoxLayout(QBoxLayout::LeftToRight, f);

    auto *left = new QVBoxLayout;
    left->setSpacing(3);
    auto *t = new QLabel(tag.toUpper());
    t->setObjectName("headTag");
    t->setTextFormat(Qt::PlainText);
    auto *ti = new QLabel(title);
    ti->setObjectName("headTitle");
    ti->setTextFormat(Qt::PlainText);
    ti->setWordWrap(true);
    auto *su = new QLabel(sub);
    su->setObjectName("headSub");
    su->setTextFormat(Qt::PlainText);
    su->setWordWrap(true);
    left->addWidget(t, 0, Qt::AlignLeft);
    left->addWidget(ti);
    if (!sub.isEmpty()) left->addWidget(su);
    else su->hide();
    h->addLayout(left, 1);

    if (!actions.isEmpty()) {
        auto *a = new QBoxLayout(QBoxLayout::LeftToRight);
        for (QPushButton *b : actions) a->addWidget(b);
        h->addLayout(a, 0);
        h->setAlignment(a, Qt::AlignTop);
        f->setResponsiveLayouts(h, a);
    } else {
        f->setResponsiveLayouts(h, nullptr);
    }
    return f;
}

inline QFrame *statCard(const QString &title, const QString &value, const QString &note) {
    auto *c = card();
    auto *v = vbox(c, 20, 4);
    v->addWidget(label(title.toUpper(), "eyebrow"));
    v->addWidget(label(value, "statValue"));
    v->addWidget(label(note, "muted", nullptr, true));
    return c;
}

// ----------------------------------------------------------- ring (donut)
// A single percentage, drawn from the theme tokens. Used for placement rate and
// profile completeness, where a bar carries less at a glance than a dial.
class RingChart : public QWidget {
    int percent;
    QString caption;
    QString tone;

public:
    explicit RingChart(int value, QString centreCaption = {}, QString toneName = QStringLiteral("accent"),
                       int diameter = 136, QWidget *parent = nullptr)
        : QWidget(parent), percent(qBound(0, value, 100)), caption(std::move(centreCaption)),
          tone(std::move(toneName)) {
        setFixedSize(diameter, diameter);
        setAccessibleName(caption.isEmpty() ? QStringLiteral("Progress ring") : caption);
        setAccessibleDescription(QString("%1 percent").arg(percent));
    }

protected:
    void paintEvent(QPaintEvent *) override {
        const Tokens colour = tokens();
        const QColor track(colour.border);
        const QColor fill(tone == "forest" ? colour.primary
                        : tone == "success" ? colour.success
                        : tone == "danger" ? colour.danger : colour.accent);
        const qreal thickness = width() / 9.0;
        const QRectF arc = QRectF(rect()).adjusted(thickness / 2 + 1, thickness / 2 + 1,
                                                   -thickness / 2 - 1, -thickness / 2 - 1);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(track, thickness, Qt::SolidLine, Qt::FlatCap));
        p.drawArc(arc, 0, 360 * 16);
        p.setPen(QPen(fill, thickness, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(arc, 90 * 16, -int(360 * 16 * percent / 100.0));

        QFont big(sans());
        big.setPixelSize(int(width() / 3.6));
        big.setLetterSpacing(QFont::AbsoluteSpacing, -1.0);
        big.setWeight(QFont::ExtraBold);
        p.setFont(big);
        p.setPen(QColor(colour.text));
        const QRect centre = rect().adjusted(0, caption.isEmpty() ? 0 : -10, 0, 0);
        p.drawText(centre, Qt::AlignCenter, QString::number(percent) + "%");
        if (caption.isEmpty()) return;
        QFont small(sans());
        small.setPixelSize(qMax(9, int(width() / 13.0)));
        small.setBold(true);
        p.setFont(small);
        p.setPen(QColor(colour.textMuted));
        p.drawText(rect().adjusted(8, height() / 2 + 14, -8, 0),
                   Qt::AlignHCenter | Qt::AlignTop, caption.toUpper());
    }
};

// Stat card with a ring instead of a bare number.
inline QFrame *ringCard(const QString &title, int percent, const QString &note,
                        const QString &centreCaption = {}, const QString &tone = "accent") {
    auto *c = card();
    auto *v = vbox(c, 20, 10);
    v->addWidget(label(title.toUpper(), "eyebrow"));
    v->addWidget(new RingChart(percent, centreCaption, tone), 0, Qt::AlignHCenter);
    v->addWidget(label(note, "muted", nullptr, true));
    return c;
}

inline QProgressBar *bar(int value, const QString &tone = "amber") {
    auto *p = new QProgressBar;
    p->setRange(0, 100);
    p->setValue(qBound(0, value, 100));
    p->setTextVisible(false);
    p->setFixedHeight(6);
    p->setProperty("tone", tone);
    return p;
}

inline QWidget *metricRow(const QString &title, const QString &note, const QString &value,
                          int pct, const QString &tone = "amber") {
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(6);
    auto *top = new QHBoxLayout;
    auto *left = new QVBoxLayout;
    left->setSpacing(1);
    left->addWidget(label(title, "h3"));
    if (!note.isEmpty()) left->addWidget(label(note, "muted"));
    top->addLayout(left, 1);
    auto *valueLabel = label(value, "h3");
    top->addWidget(valueLabel, 0, Qt::AlignRight | Qt::AlignVCenter);
    v->addLayout(top);
    v->addWidget(bar(pct, tone));
    return w;
}

// ----------------------------------------------------------------- tables
inline QTableWidget *table(const QStringList &headers) {
    auto *t = new QTableWidget(0, headers.size());
    t->setHorizontalHeaderLabels(headers);
    t->verticalHeader()->hide();
    t->verticalHeader()->setDefaultSectionSize(46);
    t->horizontalHeader()->setFixedHeight(34);
    t->horizontalHeader()->setHighlightSections(false);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    t->setShowGrid(false);
    t->setFrameShape(QFrame::NoFrame);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionMode(QAbstractItemView::NoSelection);
    t->setFocusPolicy(Qt::NoFocus);
    t->setAlternatingRowColors(false);
    t->setWordWrap(false);
    t->setTextElideMode(Qt::ElideRight);
    t->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    t->horizontalHeader()->setMinimumSectionSize(96);
    return t;
}

// Table grows with its rows instead of scrolling inside the page.
inline void fitTable(QTableWidget *t) {
    t->setFixedHeight(34 + qMax(1, t->rowCount()) * t->verticalHeader()->defaultSectionSize() +
                      t->horizontalScrollBar()->sizeHint().height() + 2);
}

inline void setText(QTableWidget *t, int r, int c, const QString &text, bool bold = false) {
    auto *it = new QTableWidgetItem(text);
    if (bold) { QFont f = it->font(); f.setBold(true); it->setFont(f); }
    t->setItem(r, c, it);
}

inline QFrame *tableCard(const QString &title, const QString &sub, QWidget *trailing, QTableWidget *t) {
    auto *c = card();
    auto *v = new QVBoxLayout(c);
    v->setContentsMargins(0, 0, 0, 2);
    v->setSpacing(0);
    auto *hw = new QWidget;
    auto *hl = new QVBoxLayout(hw);
    hl->setContentsMargins(16, 14, 16, 10);
    hl->addWidget(sectionHead(title, sub, trailing));
    v->addWidget(hw);
    v->addWidget(t);
    return c;
}

// ---------------------------------------------------------- page scaffold
class AmbientPageBody : public QWidget {
public:
    explicit AmbientPageBody(QWidget *parent = nullptr) : QWidget(parent) {
        setObjectName("pageBody");
        setAttribute(Qt::WA_StyledBackground, true);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        const Tokens c = tokens();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r(rect());
        p.fillRect(r, QColor(c.background));
        if (isDark()) {
            QRadialGradient topLeft(QPointF(r.width() * 0.14, 90), qMax(300.0, r.width() * 0.42));
            topLeft.setColorAt(0.0, QColor(16, 185, 129, 26));
            topLeft.setColorAt(1.0, QColor(7, 13, 22, 0));
            p.fillRect(r, topLeft);

            QRadialGradient topRight(QPointF(r.width() * 0.88, 130), qMax(280.0, r.width() * 0.36));
            topRight.setColorAt(0.0, QColor(45, 212, 191, 22));
            topRight.setColorAt(1.0, QColor(7, 13, 22, 0));
            p.fillRect(r, topRight);
        }
    }
};

class Page : public QScrollArea {
public:
    explicit Page(QWidget *parent = nullptr) : QScrollArea(parent) {
        setWidgetResizable(true);
        setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setSizeAdjustPolicy(QAbstractScrollArea::AdjustIgnored);
        body = new AmbientPageBody;
        lay = new QVBoxLayout(body);
        lay->setContentsMargins(28, 22, 28, 32);
        lay->setSpacing(16);
        verticalScrollBar()->setSingleStep(28);   // smoother mouse-wheel scrolling
        setWidget(body);
    }

protected:
    void resizeEvent(QResizeEvent *event) override {
        QScrollArea::resizeEvent(event);
        const int horizontal = width() < 560 ? 14 : width() < 900 ? 20 : 28;
        const int vertical = width() < 560 ? 16 : 22;
        lay->setContentsMargins(horizontal, vertical, horizontal, width() < 560 ? 24 : 32);
    }

    QWidget *body;
    QVBoxLayout *lay;
};

// Number of card columns for a given page width.
inline int columnsFor(int w) { return w >= 1180 ? 3 : (w >= 760 ? 2 : 1); }

class ResponsiveGrid : public QWidget {
    QGridLayout *grid;
    QVector<QWidget *> items;
    int minimumColumnWidth;
    int columnCount = 0;
    bool dirty = false;

public:
    explicit ResponsiveGrid(int minColumnWidth = 280, int spacing = 18, QWidget *parent = nullptr)
        : QWidget(parent), grid(new QGridLayout(this)), minimumColumnWidth(minColumnWidth) {
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setSpacing(spacing);
        setMinimumWidth(0);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    }

    void addWidget(QWidget *widget) {
        items.append(widget);
        dirty = true;
        reflow();
    }

    void clear() {
        while (QLayoutItem *item = grid->takeAt(0)) delete item;
        for (QWidget *w : std::as_const(items)) w->deleteLater();
        items.clear();
        columnCount = 0;
        dirty = true;
    }

protected:
    void resizeEvent(QResizeEvent *event) override {
        QWidget::resizeEvent(event);
        reflow();
    }

private:
    void reflow() {
        if (items.isEmpty()) return;
        const int spacing = grid->horizontalSpacing();
        const int columns = qBound(1, (width() + spacing) / (minimumColumnWidth + spacing),
                                   items.size());
        if (!dirty && columns == columnCount) return;

        const int oldRows = grid->rowCount();
        const int oldColumns = grid->columnCount();
        while (QLayoutItem *item = grid->takeAt(0)) delete item;
        for (int row = 0; row < oldRows; ++row) grid->setRowStretch(row, 0);
        for (int column = 0; column < oldColumns; ++column)
            grid->setColumnStretch(column, 0);
        columnCount = columns;
        dirty = false;
        for (int i = 0; i < items.size(); ++i) {
            const int row = i / columnCount;
            const int column = i % columnCount;
            grid->addWidget(items[i], row, column);
            grid->setColumnStretch(column, 1);
            grid->setRowStretch(row, 1);
        }
    }
};

// Small non-blocking notification at the bottom-right of the window (like the web
// toasts). Several toasts now stack upwards instead of landing on top of each
// other, slide in, and can carry a tone so failures do not look like successes.
inline void toast(QWidget *anchor, const QString &text, const QString &tone = QStringLiteral("default")) {
    QWidget *win = anchor ? anchor->window() : nullptr;
    if (!win) return;

    auto *t = new QLabel(text, win);
    t->setObjectName("toast");
    t->setProperty("tone", tone);
    t->setTextFormat(Qt::PlainText);
    t->setWordWrap(true);
    t->setMaximumWidth(qMax(220, win->width() / 2));
    t->ensurePolished();
    t->adjustSize();

    // stack above any toast already on screen
    int offset = 28;
    for (QLabel *existing : win->findChildren<QLabel *>("toast", Qt::FindDirectChildrenOnly))
        if (existing != t && existing->isVisible()) offset += existing->height() + 10;

    const int targetX = win->width() - t->width() - 28;
    const int targetY = win->height() - t->height() - offset;
    t->move(targetX + 40, targetY);
    t->show();
    t->raise();

    auto *fx = new QGraphicsOpacityEffect(t);
    fx->setOpacity(0.0);
    t->setGraphicsEffect(fx);

    auto *slide = new QPropertyAnimation(t, "pos", t);
    slide->setDuration(190);
    slide->setStartValue(QPoint(targetX + 40, targetY));
    slide->setEndValue(QPoint(targetX, targetY));
    slide->setEasingCurve(QEasingCurve::OutCubic);
    auto *fadeIn = new QPropertyAnimation(fx, "opacity", t);
    fadeIn->setDuration(190);
    fadeIn->setStartValue(0.0);
    fadeIn->setEndValue(1.0);
    slide->start(QAbstractAnimation::DeleteWhenStopped);
    fadeIn->start(QAbstractAnimation::DeleteWhenStopped);

    QTimer::singleShot(2600, t, [t, fx]() {
        auto *fadeOut = new QPropertyAnimation(fx, "opacity", t);
        fadeOut->setDuration(300);
        fadeOut->setStartValue(1.0);
        fadeOut->setEndValue(0.0);
        QObject::connect(fadeOut, &QPropertyAnimation::finished, t, &QObject::deleteLater);
        fadeOut->start();
    });
}

// -------------------------------------------------------------- file export
inline QString csvLine(const QStringList &cols) {
    QStringList q;
    for (QString c : cols) {
        c.replace("\"", "\"\"");
        q << "\"" + c + "\"";
    }
    return q.join(",") + "\n";
}

inline bool saveTextFile(QWidget *parent, const QString &title, const QString &defaultName,
                         const QString &filter, const QString &content) {
    const QString path = QFileDialog::getSaveFileName(
        parent, title, QDir::homePath() + "/" + defaultName, filter);
    if (path.isEmpty()) return false;
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::critical(parent, "Export failed", "Could not write to:\n" + path);
        return false;
    }
    QTextStream out(&f);
    out << content;
    if (!f.commit()) {
        QMessageBox::critical(parent, "Export failed", "Could not safely finish writing to:\n" + path);
        return false;
    }
    QMessageBox::information(parent, "Export complete", "Saved to:\n" + path);
    return true;
}

} // namespace Theme

#endif // THEME_H
