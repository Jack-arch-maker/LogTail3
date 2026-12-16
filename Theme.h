#pragma once
#include <QColor>
#include <QIcon>
#include <QPixmap>
#include <QString>

class QApplication;

/**
 * Visual theme for the whole application: loads the bundled fonts, sets the
 * Fusion style with a warm light palette, and installs one global style sheet
 * so every window and dialog shares the same modern look.
 */
namespace Theme {
// Palette
inline const QColor Background{"#F8F7F4"};   ///< window background (warm off-white)
inline const QColor Surface{"#FFFFFF"};      ///< cards
inline const QColor Field{"#F8F7F4"};        ///< input fields
inline const QColor Border{"#E4E2DC"};
inline const QColor FieldBorder{"#D6D3CC"};
inline const QColor Text{"#1B2620"};
inline const QColor Muted{"#6B7570"};
inline const QColor Accent{"#1F6B4F"};       ///< primary green
inline const QColor AccentHover{"#195A42"};
inline const QColor AccentSoft{"#E3EEE8"};
inline const QColor AccentDisabled{"#8FB3A4"};

/// Apply fonts, style, palette and style sheet to the application.
void apply(QApplication& app);
/// The monospace font used for log text.
QString monoFamily();
/// Rounded green square with an "L", drawn at runtime (window icon and logo).
QPixmap logo(int size);
QIcon appIcon();
}
