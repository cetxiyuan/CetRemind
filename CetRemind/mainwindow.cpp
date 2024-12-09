#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "version.h"

#include <QTextCodec>
#include <QMessageBox>
#include <QDesktopServices>
#include <QSettings>
#include <QTimer>
#include <QFileInfo>
#include <QPointer>
#include <QProcess>
#include <QMenu>
#include <QUrl>
#include <QDir>

#include <QDebug>

#define CETREMIND_VERSION       "CetRemind V" APP_VERSION " " TIP_VERSION

#define ENABLE_DEBUG_TOFILE     1

#if (ENABLE_DEBUG_TOFILE > 0)
static void customMessageHandler(QtMsgType type, 
    const QMessageLogContext &ctx, const QString &msg)
{
    const char *stype = NULL;
    switch (type) {
    case QtDebugMsg: stype = "Debug"; break;
    case QtInfoMsg: stype = "Info"; break;
    case QtWarningMsg: stype = "Warning"; break;
    case QtCriticalMsg: stype = "Critical"; break;
    case QtFatalMsg: stype = "Fatal"; abort(); break;
    default: break;
    }

    // 前缀处理
    qint64 processId = QCoreApplication::applicationPid();
    QByteArray time = QTime::currentTime().toString("hh:mm:ss.zzz").toLocal8Bit();
    QByteArray file = QByteArray(ctx.file).split('\\').last();
    QString prefix = QString::asprintf("[(PID:%d)(%s)(%s:%d)(%s) %s] ", (int)processId,
        time.constData(), file.constData(), ctx.line, ctx.function, stype);

    // 日志路径处理
    QString appRunLog = QString("%1/Log/%2").arg(QCoreApplication::applicationDirPath(), 
        QDate::currentDate().toString("yyyy-MM-dd"));
    if (!QFile::exists(appRunLog))
        QDir().mkpath(appRunLog);

    appRunLog.append(QString("/%1-AppRun.log")
        .arg(QCoreApplication::applicationName()));
    QFile outFile(appRunLog);
    outFile.open(QIODevice::WriteOnly | QIODevice::Append);
    QTextStream ts(&outFile);
    ts.setCodec("UTF-8");
    ts << prefix << msg.toUtf8() << "\n";
}
#endif  // (ENABLE_DEBUG_TOFILE > 0)


MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    QTextCodec *codec = QTextCodec::codecForName("UTF-8");
    QTextCodec::setCodecForLocale(codec);

    ui->setupUi(this);
#if (ENABLE_DEBUG_TOFILE > 0)
    //初始化qdebug的输出重定向到文件
    qInstallMessageHandler(customMessageHandler);
#endif
    setWindowTitle(CETREMIND_VERSION);
    QApplication::setQuitOnLastWindowClosed(false);

    ui->remindListWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    QString settingPath = tr("%1/Settings.ini").arg(QApplication::applicationDirPath());
    m_settings = new QSettings(settingPath, QSettings::IniFormat);
    m_remindDlg = new RemindDialog(this);
    m_kind = RemindItem::KIND_EVERY_DAY;
    m_contributionDlg = new ContributionDialog(this);

    m_settings->beginGroup(QLatin1String("RemindEvent"));
    for (int i = 0; ;++i) {
        QString name = m_settings->value(tr("name%1").arg(i)).toString();
        if (name.isEmpty())
            break;

        int kind = m_settings->value(tr("kind%1").arg(i)).toInt();
        int type = m_settings->value(tr("type%1").arg(i)).toInt();
        QDate date = m_settings->value(tr("date%1").arg(i)).toDate();
        int weekIndex = m_settings->value(tr("week%1").arg(i)).toInt();
        QTime time = m_settings->value(tr("time%1").arg(i)).toTime();
        QString remind = m_settings->value(tr("remind%1").arg(i)).toString();

        qDebug() << "i" << i << "kind" << kind <<  "type" << type << "name" << name << "weekIndex" 
                 << weekIndex << "date" << date << "time" << time << "remind" <<remind;
        appendToRemindList(i+1, (RemindItem::Kind)kind, (RemindItem::Type)type, name, remind, date, weekIndex, time);
    }
    m_settings->endGroup();

    m_settings->beginGroup(QLatin1String("RemindUser"));
    QString username = m_settings->value("username").toString();
    QString password = m_settings->value("password").toString();
    m_settings->endGroup();
    m_contributionDlg->setUserInfo(username, password);

    /* 设置样式 */
    QStringList qss;
    qss.append(QString("QMainWindow, RemindDialog, ContributionDialog, QMenu, QMessageBox{"
        "background-color:qlineargradient(x1:0, y1:1, x2:0, y2:0, stop:0 rgba(248, 248, 255, 0.9), stop:1 rgb(99, 184, 255));"
        "border:3px solid rgb(100, 149, 237);border-radius:3px;border-style:outset;}"));
    qss.append(QString("QPushButton, QLineEdit, QDateEdit, QTimeEdit, QComboBox"
        "{background-color:rgba(99, 184, 255, 0.3);}"));
    qss.append(QString("QPushButton{padding:6px 20px; border:3px solid rgb(100, 149, 237); border-radius:3px; border-style:outset;}"));
    qss.append(QString("QPushButton:hover {background-color:rgb(223, 215, 200)}"));
    qss.append(QString("QPushButton:pressed {background-color:rgb(203, 195, 180);border-style:inset;}"));
    qss.append(QString("QMainWindow::title{background-color:rgb(248, 248, 255);}"));
    qss.append(QString("QGroupBox, QLabel, QCheckBox, QRadioButton, QPushButton, QLineEdit{color:rgb(54, 54, 54);}"));
    setStyleSheet(qss.join(""));

    ui->dateEdit->setDate(QDate::currentDate());
    ui->timeEdit->setTime(QTime::currentTime());
    
    m_eventTimer = new QTimer(this);
    connect(m_eventTimer, &QTimer::timeout, this, &MainWindow::doEventTimeout);
    m_eventTimer->start(1000);

    { // 创建系统托盘图标
        QSystemTrayIcon *trayIcon = new QSystemTrayIcon(QIcon(":images/favorite.png"), this);
        trayIcon->setToolTip(tr(CETREMIND_VERSION));
        QMenu *menu = new QMenu;
        menu->addAction(tr("退出"), qApp, &QApplication::quit);
        trayIcon->setContextMenu(menu);
        // 托盘图标被激活后进行处理
        connect(trayIcon, &QSystemTrayIcon::activated, this, &MainWindow::trayIconActivated);
        // 显示托盘图标
        trayIcon->show();
    }

    showNormal();
}

MainWindow::~MainWindow()
{
    delete ui;
}

// 系统托盘图标被激活
void MainWindow::trayIconActivated(QSystemTrayIcon::ActivationReason activationReason)
{
    // 如果单击了系统托盘图标,则显示应用程序界面
    if (QSystemTrayIcon::Trigger == activationReason) {
        Qt::WindowStates states = windowState();
        if (states & Qt::WindowMaximized) {
            showMaximized();
        } else {
            showNormal();
        }
    }
}

void MainWindow::doEventTimeout()
{
    for (int i = 0; i < ui->remindListWidget->count(); ++i) {
        RemindItem *ritem = static_cast<RemindItem *>(ui->remindListWidget->item(i));
        if (!ritem)
            return;

        bool trigger = false;
        QDate cdate = QDate::currentDate();
        QTime ctime = QTime::currentTime();
        QTime ttime = ritem->tmpTime();
        RemindItem::Kind kind = ritem->kind();
        //qDebug() << "->weekIndex()" << ritem->weekIndex() << ".dayOfWeek()" << cdate.dayOfWeek();
        switch (kind) {
            case RemindItem::KIND_EVERY_DAY: {
                trigger = (ctime.hour() == ttime.hour() && ctime.minute() == ttime.minute()
                           && ctime.second() == ttime.second());
                break;
            }
            case RemindItem::KIND_WEEK: {
                trigger = (ctime.hour() == ttime.hour() && ctime.minute() == ttime.minute()
                           && ctime.second() == ttime.second() && ritem->weekIndex() == cdate.dayOfWeek());
                break;
            }
            case RemindItem::KIND_DATE: {
                trigger = (cdate == ritem->date() && ctime.hour() == ttime.hour() 
                            && ctime.minute() == ttime.minute()
                            && ctime.second() == ttime.second());
                break;
            }
            default:
                break;
        }
        
        if (trigger) {
            if (ui->recordListWidget->count() > 1000) {
                ui->recordListWidget->clear();
            }
            qDebug() << "ctime" << ctime << "ttime" << ttime;
            QString dateTime = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss");
            QListWidgetItem *item = new QListWidgetItem(tr("%1\t事件ID：%2\t事件名称：%3\t被触发")
                .arg(dateTime).arg(i+1).arg(ritem->name()), ui->recordListWidget);
            ui->recordListWidget->addItem(item);

            switch (ritem->type()) {
                case RemindItem::TYPE_URLPATH: // 页面事件处理
                    QDesktopServices::openUrl(QUrl(ritem->remind()));
                    break;
                case RemindItem::TYPE_REMINDBOX: { // 提醒框事件处理
                    QString remind = tr("事件名称：%1\n提醒内容：%2\t").arg(ritem->name(), ritem->remind());
                    QPointer<QMessageBox> messageBox = new QMessageBox(QMessageBox::Information, 
                        tr("提醒"), remind, QMessageBox::NoButton, this);
                    messageBox->addButton("确定", QMessageBox::AcceptRole);
                    messageBox->addButton("5分钟后提醒", QMessageBox::ActionRole);
                    messageBox->setWindowFlag(Qt::WindowStaysOnTopHint, true);
                    if (QMessageBox::ActionRole == messageBox->exec()) {
                        ritem->setTmpTime(QTime::currentTime().addSecs(300));
                        qDebug() << "ritem->tmpTime()" << ritem->tmpTime();
                    }
                    break;
                }
                case RemindItem::TYPE_SYSTEMCMD: { // 执行系统命令处理
                    QString cmdtip = ritem->remind().split('(').last();
                    QString remind = tr("事件名称：%1\n提醒内容：%2\t").arg(ritem->name(), ritem->remind());
                    QPointer<QMessageBox> messageBox = new QMessageBox(QMessageBox::Information, 
                        tr("提醒"), remind, QMessageBox::NoButton, this);
                    m_seconds = 30;
                    QPushButton *button = messageBox->addButton(tr("%1 秒后执行(%2")
                        .arg(m_seconds).arg(cmdtip), QMessageBox::ActionRole);
                    messageBox->addButton(tr("取消执行(%1").arg(cmdtip), QMessageBox::RejectRole);
                    messageBox->setWindowFlag(Qt::WindowStaysOnTopHint, true);

                    QTimer timer;
                    connect(&timer, &QTimer::timeout, this, [=]() {
                            button->setText(tr("%1 秒后执行(%2").arg(--m_seconds).arg(cmdtip));
                            if (m_seconds <= 0) {
                                messageBox->reject();
                                QString command = ritem->remind().split('(').first();
                                qDebug() << "remind()" << ritem->remind() << "command" << command;
                                
                                QProcess process;
                                QString program = command.split(" ").first();
                                QStringList arguments(command.split(" ").mid(1));
                                process.start(program, arguments);
                                process.waitForFinished(-1);
                                process.close();
                            }
                        });
                    timer.start(1000);
                    if (QMessageBox::RejectRole == messageBox->exec()) {
                        timer.stop();
                    }
                    break;
                }
            }
            continue; // 继续执行 同一秒内有多个事件
        }
    }
}

void MainWindow::updateRemindList()
{
    for (int i = 0; i < ui->remindListWidget->count();++i) {
        RemindItem *ritem = static_cast<RemindItem *>(ui->remindListWidget->item(i));
        if (!ritem)
            return;

        QString text;
        switch (ritem->kind()) {
            case RemindItem::KIND_EVERY_DAY: {
                text.append("每天提醒：" + ritem->time().toString("hh:mm"));
                break;
            }
            case RemindItem::KIND_WEEK: {
                text.append("星期提醒：" + ui->weekComboBox->itemText(ritem->weekIndex()) 
                    + " " + ritem->time().toString("hh:mm"));
                break;
            }
            case RemindItem::KIND_DATE: {
                text.append("日期提醒：" + ritem->date().toString("yyyy-MM-dd") + " " 
                    + ritem->time().toString("hh:mm"));
                break;
            }
            default:
                break;
        }

        if (!text.isEmpty()) {
            text.insert(0, tr("ID：%1\t事件名称：%2\t").arg(i+1).arg(ritem->name()));
            QString stype;
            switch (ritem->type()) {
            case RemindItem::TYPE_URLPATH:
                stype = "页面";
                break;
            case RemindItem::TYPE_REMINDBOX:
                stype = "提醒框";
                break;
            case RemindItem::TYPE_SYSTEMCMD:
                stype = "命令";
                break;
            }
            if (RemindItem::KIND_DATE == ritem->kind()) {
                text.append(tr("\t%1").arg(stype));
            } else {
                text.append(tr("\t\t%1").arg(stype));
            }
            ritem->setText(text);
        }
    }
}

void MainWindow::appendToRemindList(int id, RemindItem::Kind kind, 
        RemindItem::Type type, const QString &name, const QString &remind,
        const QDate &date, int weekIndex, const QTime &time)
{
    QString text;
    RemindItem *item = nullptr;
    switch (kind) {
        case RemindItem::KIND_EVERY_DAY: {
            item = new RemindItem(ui->remindListWidget, kind, type, name, remind, time);
            text.append("每天提醒：" + time.toString("hh:mm"));
            break;
        }
        case RemindItem::KIND_WEEK: {
            item = new RemindItem(ui->remindListWidget, kind, type, name, remind, weekIndex, time);
            text.append("星期提醒：" + ui->weekComboBox->itemText(weekIndex) + " " + time.toString("hh:mm"));
            break;
        }
        case RemindItem::KIND_DATE: {
            item = new RemindItem(ui->remindListWidget, kind, type, name, remind, date, time);
            text.append("日期提醒：" + date.toString("yyyy-MM-dd") + " " + time.toString("hh:mm"));
            break;
        }
        default:
            break;
    }

    if (item) {
        text.insert(0, tr("ID：%1\t事件名称：%2\t").arg(id).arg(name));
        QString stype;
        switch (type) {
        case RemindItem::TYPE_URLPATH:
            stype = "页面";
            break;
        case RemindItem::TYPE_REMINDBOX:
            stype = "提醒框";
            break;
        case RemindItem::TYPE_SYSTEMCMD:
            stype = "命令";
            break;
        }
        if (RemindItem::KIND_DATE == kind) {
            text.append(tr("\t%1").arg(stype));
        } else {
            text.append(tr("\t\t%1").arg(stype));
        }
        qDebug() << "weekIndex" << weekIndex << "append text" << text;
        
        item->setSizeHint(QSize(0, 35));
        item->setText(text);
        ui->remindListWidget->addItem(item);
    }
}

void MainWindow::on_addButton_clicked()
{
    RemindItem::Type type = RemindItem::TYPE_URLPATH;
    if (ui->urlPathRadioButton->isChecked())
        type = RemindItem::TYPE_URLPATH;
    else if (ui->remindBoxRadioButton->isChecked())
        type = RemindItem::TYPE_REMINDBOX;
    else if (ui->systemCommandRadioButton->isChecked())
        type = RemindItem::TYPE_SYSTEMCMD;
    
    QDate date = ui->dateEdit->date();
    QString week = ui->weekComboBox->currentText();
    QTime time = ui->timeEdit->time();
    QString remind;
    switch (type) {
    case RemindItem::TYPE_URLPATH:
        remind = ui->urlPathLineEdit->text();
        break;
    case RemindItem::TYPE_REMINDBOX:
        remind = ui->remindBoxTextEdit->toPlainText();
        break;
    case RemindItem::TYPE_SYSTEMCMD:
        remind = ui->systemCommandLineEdit->text();
        break;
    }
    time.setHMS(time.hour(), time.minute(), QTime::currentTime().second(), 0);
    m_remindDlg->setModeReadOnly(false);
    m_remindDlg->setShowInfo(m_kind, type, remind, date, week, time);

    int ret = m_remindDlg->exec();
    if (QDialog::Accepted == ret) {
        appendToRemindList(ui->remindListWidget->count()+1, m_kind, type, 
            m_remindDlg->name(), remind, date, ui->weekComboBox->currentIndex(), time);
    }
}

void MainWindow::on_remindListWidget_itemDoubleClicked(QListWidgetItem *item)
{
    RemindItem *ritem = static_cast<RemindItem *>(item);
    if (!ritem)
        return;

    RemindItem::Kind kind = ritem->kind();
    RemindItem::Type type = ritem->type();
    QString remind = ritem->remind();
    QDate date = ritem->date();
    QString week = ui->weekComboBox->itemText(ritem->weekIndex());
    QTime time = ritem->time();
    QString name = ritem->name();
    
    m_remindDlg->setModeReadOnly(true);
    m_remindDlg->setShowInfo(kind, type, remind, date, week, time, name);
    m_remindDlg->show();
}

void MainWindow::on_remindListWidget_customContextMenuRequested(const QPoint &pos)
{
    // 创建菜单，并向其中添加动作
    QMenu *contextMenu = new QMenu(this);
    QAction *deletes = contextMenu->addAction(tr("删除"));
    connect(deletes, &QAction::triggered, this, [=]() {
        int row = ui->remindListWidget->currentRow();
        QListWidgetItem *item = ui->remindListWidget->takeItem(row);
        delete item;
        updateRemindList();
    });
    
    QAction *details = contextMenu->addAction(tr("详情"));
    connect(details, &QAction::triggered, this, [=]() {
        on_remindListWidget_itemDoubleClicked(ui->remindListWidget->currentItem());
    });

    QPoint globalPos = mapToGlobal(pos);
    globalPos.ry() += 50;

    // 获取鼠标的位置，然后在这个位置显示菜单
    contextMenu->exec(globalPos);

    delete contextMenu;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    m_settings->beginGroup(QLatin1String("RemindEvent"));
    for (int i = 0; ; ++i) {
        if (i < ui->remindListWidget->count()) {
            RemindItem *item = static_cast<RemindItem *>(ui->remindListWidget->item(i));
            if (!item) continue;
            m_settings->setValue(tr("kind%1").arg(i), item->kind());
            m_settings->setValue(tr("type%1").arg(i), item->type());
            m_settings->setValue(tr("name%1").arg(i), item->name());
            m_settings->setValue(tr("date%1").arg(i), item->date());
            m_settings->setValue(tr("week%1").arg(i), item->weekIndex());
            m_settings->setValue(tr("time%1").arg(i), item->time());
            m_settings->setValue(tr("remind%1").arg(i), item->remind());
        } else {
            QString name = m_settings->value(tr("name%1").arg(i)).toString();
            if (name.isEmpty())
                break;
            m_settings->setValue(tr("kind%1").arg(i), -1);
            m_settings->setValue(tr("type%1").arg(i), -1);
            m_settings->setValue(tr("name%1").arg(i), "");
            m_settings->setValue(tr("date%1").arg(i), "");
            m_settings->setValue(tr("week%1").arg(i), -1);
            m_settings->setValue(tr("time%1").arg(i), "");
            m_settings->setValue(tr("remind%1").arg(i), "");
        }
    }
    m_settings->endGroup();

    QString username;
    QString password;
    m_contributionDlg->getUserInfo(username, password);
    m_settings->beginGroup(QLatin1String("RemindUser"));
    m_settings->setValue("username", username);
    m_settings->setValue("password", password);
    m_settings->endGroup();

    QMainWindow::closeEvent(event);
}

void MainWindow::on_everyDayRadioButton_clicked(bool checked)
{
    m_kind = RemindItem::KIND_EVERY_DAY;
    ui->dateEdit->setEnabled(!checked);
    ui->weekComboBox->setEnabled(!checked);
    ui->timeEdit->setEnabled(checked);
}

void MainWindow::on_weekRadioButton_clicked(bool checked)
{
    m_kind = RemindItem::KIND_WEEK;
    ui->dateEdit->setEnabled(!checked);
    ui->weekComboBox->setEnabled(checked);
    ui->timeEdit->setEnabled(checked);
}

void MainWindow::on_dateRadioButton_clicked(bool checked)
{
    m_kind = RemindItem::KIND_DATE;
    ui->dateEdit->setEnabled(checked);
    ui->weekComboBox->setEnabled(!checked);
    ui->timeEdit->setEnabled(checked);
}

void MainWindow::on_contributionButton_clicked()
{
    m_contributionDlg->show();
}
