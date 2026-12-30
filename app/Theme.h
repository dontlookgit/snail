#pragma once

#include <QColor>
#include <QString>

class QApplication;
class QWidget;

// Theme turns app/DesignTokens.h into the application stylesheet and provides
// small helpers for the parts QSS cannot express (font fallback and text
// shadows). It contains no visual values of its own.
namespace Theme {

void apply(QApplication &app);
QString styleSheet();
QColor color(const char *hexToken);
void applyTextShadow(QWidget *widget, int blurRadius, int offsetY, int alpha);

} // namespace Theme
