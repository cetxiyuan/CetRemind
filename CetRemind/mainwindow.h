#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSystemTrayIcon>

#include "reminditem.h"
#include "reminddialog.h"
#include "contributiondialog.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class QListWidgetItem;
class QSettings;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

protected:
    void closeEvent(QCloseEvent *event);

private slots:
    void doEventTimeout();
    void trayIconActivated(QSystemTrayIcon::ActivationReason activationReason);

    void on_addButton_clicked();

    void on_remindListWidget_itemDoubleClicked(QListWidgetItem *item);

    void on_remindListWidget_customContextMenuRequested(const QPoint &pos);

    void on_everyDayRadioButton_clicked(bool checked);

    void on_weekRadioButton_clicked(bool checked);

    void on_dateRadioButton_clicked(bool checked);

    void on_contributionButton_clicked();

private:
    void appendToRemindList(int id, RemindItem::Kind kind, 
        RemindItem::Type type, const QString &name, const QString &remind,
        const QDate &date, int weekIndex, const QTime &time);
    void updateRemindList();
    
private:
    Ui::MainWindow *ui;
    RemindDialog *m_remindDlg;
    ContributionDialog *m_contributionDlg;
    QTimer *m_eventTimer;
    QSettings *m_settings;
    RemindItem::Kind m_kind;
    int m_seconds;
};
#endif // MAINWINDOW_H
