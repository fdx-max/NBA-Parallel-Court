#include "main_window.h"
#include "ui_common.h"

#include <QApplication>
#include <QCoreApplication>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("NBA 平行赛场"));
    app.setStyle(QStringLiteral("Fusion"));

    ui::installSystemThemeWatcher(app);

    // CSV 默认按可执行文件所在目录定位，可用 --data-dir <目录> 覆盖。
    QString dataDirectory = QCoreApplication::applicationDirPath();
    const QStringList arguments = QCoreApplication::arguments();
    for (int i = 1; i < arguments.size(); ++i)
    {
        if (arguments[i] == QStringLiteral("--data-dir") && i + 1 < arguments.size())
        {
            dataDirectory = arguments[++i];
        }
    }

    MainWindow window(dataDirectory);
    window.show();
    return app.exec();
}
