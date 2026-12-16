#include "Theme.h"
#include <QApplication>
#include <QFontDatabase>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QStyleFactory>

namespace {
QString g_mono = QStringLiteral("monospace");

QString styleSheet() {
    // Colors are substituted from the palette constants in Theme.h.
    QString qss = R"(
* { font-family: "Inter"; font-size: 10pt; color: %TEXT%; }
QMainWindow, QDialog, QWidget#captureWindow { background: %BG%; }
QWidget#welcome, QWidget#logPage { background: %BG%; }

/* ---- menu bar & menus ---- */
QMenuBar { background: %BG%; border: none; padding: 4px 8px; }
QMenuBar::item { padding: 6px 10px; border-radius: 6px; background: transparent; }
QMenuBar::item:selected { background: #EDECE7; }
QMenu { background: %SURFACE%; border: 1px solid %BORDER%; border-radius: 10px; padding: 6px; }
QMenu::item { padding: 7px 28px 7px 14px; border-radius: 6px; }
QMenu::item:selected { background: %ACCENTSOFT%; color: %ACCENT%; }
QMenu::item:disabled { color: #A9AFAB; }
QMenu::separator { height: 1px; background: %BORDER%; margin: 5px 8px; }

/* ---- toolbar ---- */
QToolBar { background: %BG%; border: none; border-bottom: 1px solid %BORDER%; padding: 6px 12px; spacing: 4px; }
QToolBar::separator { width: 1px; background: %BORDER%; margin: 6px 6px; }
QToolButton { background: transparent; border: 1px solid transparent; border-radius: 8px;
              padding: 6px 12px; font-weight: 500; min-height: 18px; }
QToolButton:hover { background: #EDECE7; }
QToolButton:pressed { background: #E4E2DC; }
QToolButton:checked { background: %ACCENTSOFT%; color: %ACCENT%; border-color: #C9DDD2; }
QToolButton:disabled { color: #A9AFAB; }
QToolButton#primaryTool { background: %ACCENT%; color: white; }
QToolButton#primaryTool:hover { background: %ACCENTHOVER%; }

/* ---- cards ---- */
QFrame#card { background: %SURFACE%; border: 1px solid %BORDER%; border-radius: 14px; }
QLabel#title { font-size: 17pt; font-weight: 700; }
QLabel#brand { font-size: 16pt; font-weight: 700; }
QLabel#subtitle, QLabel#hint, QLabel#muted { color: %MUTED%; }
QLabel#subtitle { font-size: 11pt; }
QLabel#fieldLabel { font-weight: 600; }
QLabel#error { color: #B3261E; }

/* ---- inputs ---- */
QLineEdit, QSpinBox, QComboBox {
    background: %FIELD%; border: 1px solid %FIELDBORDER%; border-radius: 8px;
    padding: 6px 10px; min-height: 22px; selection-background-color: %ACCENT%; selection-color: white; }
QLineEdit:focus, QSpinBox:focus, QComboBox:focus { border: 1px solid %ACCENT%; background: white; }
QToolBar QLineEdit { padding: 4px 10px; min-height: 20px; }
QComboBox::drop-down { border: none; width: 24px; }
QComboBox QAbstractItemView { background: white; border: 1px solid %BORDER%; border-radius: 8px;
    selection-background-color: %ACCENTSOFT%; selection-color: %ACCENT%; padding: 4px; }
QSpinBox::up-button, QSpinBox::down-button { width: 18px; border: none; background: transparent; }

/* ---- buttons ---- */
QPushButton { background: %SURFACE%; border: 1px solid %FIELDBORDER%; border-radius: 8px;
              padding: 6px 16px; font-weight: 500; min-height: 22px; }
QPushButton:hover { background: #F1F0EC; }
QPushButton:pressed { background: #E8E6E0; }
QPushButton:disabled { color: #A9AFAB; border-color: %BORDER%; }
QPushButton#primary { background: %ACCENT%; color: white; border: 1px solid %ACCENT%;
                      font-weight: 600; padding: 8px 18px; font-size: 11pt; min-height: 26px; }
QPushButton#primary:hover { background: %ACCENTHOVER%; }
QPushButton#primary:disabled { background: %ACCENTDISABLED%; border-color: %ACCENTDISABLED%; color: white; }
QPushButton#link { background: transparent; border: none; color: %ACCENT%; font-weight: 600;
                   padding: 2px 4px; text-align: left; }
QPushButton#link:hover { text-decoration: underline; }

/* segmented control (like the Sign up / Sign in switch) */
QFrame#segment { background: #EDECE7; border-radius: 10px; }
QPushButton#segmentButton { background: transparent; border: none; border-radius: 8px;
                            padding: 6px 12px; color: %MUTED%; font-size: 11pt; min-height: 24px; }
QPushButton#segmentButton:checked { background: white; color: %TEXT%; border: 1px solid #E2E0DA; }

QCheckBox { spacing: 8px; }
QCheckBox::indicator { width: 16px; height: 16px; border: 1px solid %FIELDBORDER%; border-radius: 4px; background: white; }
QCheckBox::indicator:checked { background: %ACCENT%; border-color: %ACCENT%; image: none; }

/* ---- log + text views ---- */
QPlainTextEdit { font-family: "%MONO%"; font-size: 9.5pt; background: %SURFACE%; border: none; selection-background-color: #CFE3D8;
                 selection-color: %TEXT%; }
QPlainTextEdit#captureEdit { border: 1px solid %BORDER%; border-radius: 12px; padding: 6px; }
QListWidget { background: white; border: 1px solid %BORDER%; border-radius: 10px; padding: 4px; }
QListWidget::item { padding: 6px; border-radius: 6px; }
QListWidget::item:selected { border: 2px solid %ACCENT%; }
QGroupBox { background: white; border: 1px solid %BORDER%; border-radius: 12px; margin-top: 22px; padding: 14px 12px 10px 12px; font-weight: 600; }
QGroupBox::title { subcontrol-origin: margin; left: 4px; padding: 0 4px; }

/* ---- scroll bars ---- */
QScrollBar:vertical { background: transparent; width: 12px; margin: 4px 2px; }
QScrollBar::handle:vertical { background: #D6D3CC; border-radius: 4px; min-height: 30px; }
QScrollBar::handle:vertical:hover { background: #BDB9B1; }
QScrollBar:horizontal { background: transparent; height: 12px; margin: 2px 4px; }
QScrollBar::handle:horizontal { background: #D6D3CC; border-radius: 4px; min-width: 30px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }

/* ---- status bar ---- */
QStatusBar { background: %BG%; border-top: 1px solid %BORDER%; color: %MUTED%; }
QStatusBar::item { border: none; }
QStatusBar QLabel { color: %MUTED%; padding: 4px 8px; }
QLabel#statePill { border-radius: 10px; padding: 3px 10px; font-weight: 600; }
QLabel#statePill[state="tailing"] { background: %ACCENTSOFT%; color: %ACCENT%; }
QLabel#statePill[state="paused"] { background: #FBE8C4; color: #7A5200; }
QLabel#statePill[state="none"] { background: #EDECE7; color: %MUTED%; }

QToolTip { background: %TEXT%; color: white; border: none; border-radius: 6px; padding: 6px 8px; }
QMessageBox { background: %BG%; }
)";
    const QList<QPair<QString, QColor>> vars = {
        {"%BG%", Theme::Background}, {"%SURFACE%", Theme::Surface}, {"%FIELD%", Theme::Field},
        {"%BORDER%", Theme::Border}, {"%FIELDBORDER%", Theme::FieldBorder}, {"%TEXT%", Theme::Text},
        {"%MUTED%", Theme::Muted}, {"%ACCENT%", Theme::Accent}, {"%ACCENTHOVER%", Theme::AccentHover},
        {"%ACCENTSOFT%", Theme::AccentSoft}, {"%ACCENTDISABLED%", Theme::AccentDisabled}};
    for (const auto& v : vars) qss.replace(v.first, v.second.name());
    qss.replace("%MONO%", g_mono);
    return qss;
}
} // namespace

void Theme::apply(QApplication& app) {
    for (const char* f : {":/fonts/Inter-Regular.ttf", ":/fonts/Inter-SemiBold.ttf",
                          ":/fonts/Inter-Bold.ttf"})
        QFontDatabase::addApplicationFont(f);
    const int mono = QFontDatabase::addApplicationFont(":/fonts/JetBrainsMono-Regular.ttf");
    const QStringList monoFamilies = QFontDatabase::applicationFontFamilies(mono);
    g_mono = monoFamilies.isEmpty() ? QFontDatabase::systemFont(QFontDatabase::FixedFont).family()
                                    : monoFamilies.first();

    app.setStyle(QStyleFactory::create("Fusion"));    // consistent on Windows/macOS/Linux
    QPalette p;
    p.setColor(QPalette::Window, Background);
    p.setColor(QPalette::Base, Surface);
    p.setColor(QPalette::AlternateBase, Field);
    p.setColor(QPalette::Text, Text);
    p.setColor(QPalette::WindowText, Text);
    p.setColor(QPalette::ButtonText, Text);
    p.setColor(QPalette::Button, Surface);
    p.setColor(QPalette::Highlight, Accent);
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::PlaceholderText, QColor("#9AA19D"));
    app.setPalette(p);
    QFont f("Inter", 10);
    app.setFont(f);
    app.setStyleSheet(styleSheet());
    app.setWindowIcon(appIcon());
}

QString Theme::monoFamily() { return g_mono; }

QPixmap Theme::logo(int size) {
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath path;
    path.addRoundedRect(QRectF(0, 0, size, size), size * 0.24, size * 0.24);
    p.fillPath(path, Accent);
    // Stylised "L" with two tail lines, hinting at log lines.
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::white);
    const qreal u = size / 16.0;
    p.drawRoundedRect(QRectF(4.5 * u, 3.5 * u, 2.2 * u, 9 * u), u * 0.6, u * 0.6);
    p.drawRoundedRect(QRectF(4.5 * u, 10.3 * u, 7 * u, 2.2 * u), u * 0.6, u * 0.6);
    p.setBrush(QColor(255, 255, 255, 150));
    p.drawRoundedRect(QRectF(8.2 * u, 4.2 * u, 3.4 * u, 1.4 * u), u * 0.5, u * 0.5);
    p.drawRoundedRect(QRectF(8.2 * u, 7.0 * u, 2.4 * u, 1.4 * u), u * 0.5, u * 0.5);
    return pm;
}

QIcon Theme::appIcon() {
    QIcon icon;
    for (int s : {16, 24, 32, 48, 64, 128, 256}) icon.addPixmap(logo(s));
    return icon;
}
