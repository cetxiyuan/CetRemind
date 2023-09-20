#include "reminddialog.h"
#include "ui_reminddialog.h"
#include "reminditem.h"

#include <QMessageBox>
#include <QDate>
#include <QTime>
#include <QDebug>

RemindDialog::RemindDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::RemindDialog)
{
    ui->setupUi(this);
    setWindowTitle("CetRemind");
}

RemindDialog::~RemindDialog()
{
    delete ui;
}

void RemindDialog::setShowInfo(RemindItem::Kind kind, RemindItem::Type type, 
        const QString &remind, const QDate &date, const QString &week, 
        const QTime &time, const QString &name)
{
    //qDebug() << "kind" << kind << "week" << week;
    bool kindValid = true;
    switch (kind) {
        case RemindItem::KIND_EVERY_DAY: {
            ui->remindKindLabel->setText(tr("每天提醒"));
            ui->timeLabel->setText(time.toString("hh:mm"));
            break;
        }
        case RemindItem::KIND_WEEK: {
            ui->remindKindLabel->setText(tr("星期提醒"));
            ui->timeLabel->setText(week + " " + time.toString("hh:mm"));
            break;
        }
        case RemindItem::KIND_DATE: {
            ui->remindKindLabel->setText(tr("日期提醒"));
            ui->timeLabel->setText(date.toString("yyyy-MM-dd") + " " + time.toString("hh:mm"));
            break;
        }
        default: {
            kindValid = false;
            break;
        }
    }

    if (kindValid) {
        ui->namelineEdit->setText(name);
        if (RemindItem::TYPE_URLPATH == type) {
            ui->remindLabel->setText(tr("打开指定页面："));
        } else if (RemindItem::TYPE_REMINDBOX == type) {
            ui->remindLabel->setText(tr("打开提醒框："));
        } else {
            ui->remindLabel->setText(tr("关机操作："));
        }
        ui->remindTextEdit->setPlainText(remind);
        ui->remindTextEdit->setEnabled(false);
    }
}

QString RemindDialog::name()
{
    return ui->namelineEdit->text();
}

void RemindDialog::on_okButton_clicked()
{
    if (ui->namelineEdit->text().isEmpty()) {
        QMessageBox::information(this, tr("提醒"), tr("请输入事件名称？\t"), QMessageBox::Ok);
        return;
    }

    done(Accepted);
}

void RemindDialog::setModeReadOnly(bool flag)
{
    ui->okButton->setVisible(!flag);
    ui->namelineEdit->setEnabled(!flag);
}

