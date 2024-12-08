#include "mainwindow.h"

#include <QApplication>
#include <QStyleFactory>
#include <QSharedMemory>
#include <QSettings>
#include <QDir>
#include <QMessageBox>

// 设置应用程序开机自启动
static void setApplicationStartup(bool isAutoStart)
{
#define AUTO_RUN    "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"
    QSettings settings(AUTO_RUN, QSettings::NativeFormat); // 创建QSetting, 需要添加QSetting头文件
    QString applicationName = QApplication::applicationName();// 获取应用名称
    QString oldPath = settings.value(applicationName).toString();

    if (isAutoStart) {
        QString newPath = QDir::toNativeSeparators(QApplication::applicationFilePath());
        if (oldPath != newPath) {
            settings.setValue(applicationName, newPath); // 写入注册表
        }
    } else {
        settings.remove(applicationName);
    }
}

int main(int argc, char *argv[])
{
    /* 支持程序支持高分辨率自动调整 */
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    /* 设置高 DPI 缩放因子的四舍五入策略 */
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);

    QApplication a(argc, argv);
    
    QSharedMemory shared(QApplication::applicationName());      // 绑定共享内存
    if (shared.attach()) {              // 如果绑定成功，则表示共享内存已存在
        QMessageBox::warning(nullptr, "warning", 
            QObject::tr("%1:\nThe program already has an instance running!")
            .arg(QApplication::applicationName()));
        return 0;
    }
    shared.create(1);

    setApplicationStartup(true);
    QStringList list = QStyleFactory::keys();
    QApplication::setStyle(QStyleFactory::create(list.last()));

    MainWindow w;
    w.show();
    return a.exec();
}
