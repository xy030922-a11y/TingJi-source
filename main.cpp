#include "window.h"
#include "design.h"

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("TingJi");
    app.setOrganizationName("TingJi");
    QTranslator chinese;
    if (chinese.load("qtbase_zh_CN", appDir() + "/translations"))
        app.installTranslator(&chinese);
    app.setWindowIcon(QFileIconProvider().icon(QFileInfo(QCoreApplication::applicationFilePath())));
    ui::applyStyle();
    Window w;
    const auto a = app.arguments();
    if (a.value(1) == "--smoke" || a.value(1) == "--screenshot")
        w.setAttribute(Qt::WA_DontShowOnScreen);
    w.show();
    if (a.value(1) == "--smoke" && a.size() >= 4) {
        QTimer::singleShot(0, &w, [&] { w.smoke(a[2], a[3], a.value(4, "standard")); });
    } else if (a.value(1) == "--screenshot" && a.size() > 2) {
        if (a.size() > 3)
            w.openPath(a[3]);
        QTimer::singleShot(2000, &w, [&] { app.exit(w.grab().save(a[2]) ? 0 : 3); });
    } else if (a.size() > 1)
        w.openPath(a[1]);
    return app.exec();
}
