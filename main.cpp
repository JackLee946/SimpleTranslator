#include <QApplication>
#include <QSharedMemory>

#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("SimpleTranslator"));
    app.setApplicationName(QStringLiteral("SimpleTranslator"));
    app.setQuitOnLastWindowClosed(false);     // 关闭主窗口 = 缩到托盘

    // 单实例
    QSharedMemory guard(QStringLiteral("SimpleTranslator_single_instance_guard"));
    if (!guard.create(1))
        return 0;

    MainWindow w;
    if (!app.arguments().contains(QStringLiteral("--tray")))   // --tray:启动后直接驻留托盘
        w.show();
    return app.exec();
}
