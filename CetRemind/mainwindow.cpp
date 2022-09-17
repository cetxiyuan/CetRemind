#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "version.h"

#include <QMessageBox>
#include <QDesktopServices>
#include <QSettings>
#include <QTimer>
#include <QFileInfo>
#include <QPointer>
#include <QMenu>
#include <QUrl>
#include <QDebug>

#define CETREMIND_VERSION       "CetRemind V" PRODUCT_VERSION_STR " " VERSION_TIP
#define CETREMIND_SETUP         "CetRemind-Setup"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    setWindowTitle(CETREMIND_VERSION);
    QApplication::setQuitOnLastWindowClosed(false);

    ui->remindListWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    QString settingPath = tr("%1/Settings.ini").arg(QApplication::applicationDirPath());
    m_settings = new QSettings(settingPath, QSettings::IniFormat);
    m_remindDlg = new RemindDialog(this);
    m_kind = RemindItem::KIND_EVERY_DAY;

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

    /* 设置样式 */
    QStringList qss;
    qss.append(QString("QMainWindow, RemindDialog, QMenu, QMessageBox{"
        "background-color:qlineargradient(x1:0, y1:1, x2:0, y2:0, stop:0 rgba(248, 248, 255, 0.9), stop:1 rgb(99, 184, 255));"
        "border:3px solid rgb(100, 149, 237);border-radius:3px;border-style:outset;}"));
    qss.append(QString("QPushButton, QLineEdit, QDateEdit, QTimeEdit, QComboBox"
        "{background-color:rgba(99, 184, 255, 0.3);}"));
    qss.append(QString("QPushButton{padding:6px 20px; border:3px solid rgb(100, 149, 237); border-radius:3px; border-style:outset;}"));
    qss.append(QString("QPushButton:hover, QLineEdit:hover, QDateEdit:hover, QTimeEdit:hover, "
        "QRadioButton:hover, QCheckBox:hover, QComboBox:hover,{background-color:rgb(253, 245, 230);}"));
    qss.append(QString("QMainWindow::title{background-color:rgb(248, 248, 255);}"));
    qss.append(QString("QGroupBox, QLabel, QCheckBox, QRadioButton, QPushButton, QLineEdit{color:rgb(54, 54, 54);}"));
    setStyleSheet(qss.join(""));

    ui->dateEdit->setDate(QDate::currentDate());
    ui->timeEdit->setTime(QTime::currentTime());
    
    m_eventTimer = new QTimer(this);
    m_eventTimer->start(1000);
    connect(m_eventTimer, &QTimer::timeout, this, &MainWindow::doEventTimeout);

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

    showMinimized();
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

            RemindItem::Type type = ritem->type();
            if (RemindItem::TYPE_URLPATH == type) { // 页面事件处理
                QDesktopServices::openUrl(QUrl(ritem->remind()));
            } else { // 提醒框事件处理
                QString remind = tr("事件名称：%1\n提醒内容：%2\t").arg(ritem->name(), ritem->remind());
                QPointer<QMessageBox> messageBox = new QMessageBox(QMessageBox::Information, 
                    tr("提醒"), remind, QMessageBox::NoButton, this);
                messageBox->addButton("确定", QMessageBox::AcceptRole);
                messageBox->addButton("5分钟后提醒", QMessageBox::RejectRole);
                messageBox->setWindowFlag(Qt::WindowStaysOnTopHint, true);
                if (QMessageBox::RejectRole == messageBox->exec()) {
                    ritem->setTmpTime(QTime::currentTime().addSecs(300));
                    qDebug() << "ritem->tmpTime()" << ritem->tmpTime();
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
            if (RemindItem::KIND_DATE == ritem->kind()) {
                text.append(tr("\t%1").arg(RemindItem::TYPE_URLPATH == ritem->type()? "页面" : "提醒框"));
            } else {
                text.append(tr("\t\t%1").arg(RemindItem::TYPE_URLPATH == ritem->type()? "页面" : "提醒框"));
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
        if (RemindItem::KIND_DATE == kind) {
            text.append(tr("\t%1").arg(RemindItem::TYPE_URLPATH == type? "页面" : "提醒框"));
        } else {
            text.append(tr("\t\t%1").arg(RemindItem::TYPE_URLPATH == type? "页面" : "提醒框"));
        }
        qDebug() << "weekIndex" << weekIndex << "append text" << text;
        
        item->setSizeHint(QSize(item->sizeHint().width(), 35));
        item->setText(text);
        ui->remindListWidget->addItem(item);
    }
}

void MainWindow::on_addButton_clicked()
{
    RemindItem::Type type = ui->urlPathRadioButton->isChecked()
        ? RemindItem::TYPE_URLPATH : RemindItem::TYPE_REMINDBOX;
    QDate date = ui->dateEdit->date();
    QString week = ui->weekComboBox->currentText();
    QTime time = ui->timeEdit->time();
    QString remind = (RemindItem::TYPE_URLPATH == type)
        ? ui->urlPathLineEdit->text() : ui->remindBoxTextEdit->toPlainText();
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
    connect(deletes, &deletes->triggered, [this]() {
        int row = ui->remindListWidget->currentRow();
        QListWidgetItem *item = ui->remindListWidget->takeItem(row);
        delete item;
        updateRemindList();
    });
    
    QAction *details = contextMenu->addAction(tr("详情"));
    connect(details, &details->triggered, [this]() {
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
