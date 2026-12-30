#include "MainWindow.h"
#include "Theme.h"

#include <QApplication>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("Snail"));
    app.setApplicationName(QStringLiteral("Snail"));
    app.setApplicationVersion(QStringLiteral("0.1.0"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/logo.svg")));

    // Theme::apply installs Fusion (real Qt Widgets, consistent cross-platform
    // geometry) and the single token-derived stylesheet.
    Theme::apply(app);

    MainWindow window;
    window.show();
    return app.exec();
}
