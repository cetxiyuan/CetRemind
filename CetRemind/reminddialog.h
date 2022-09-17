#ifndef REMINDDIALOG_H
#define REMINDDIALOG_H

#include <QDialog>

#include "reminditem.h"

namespace Ui {
class RemindDialog;
}

class RemindDialog : public QDialog
{
    Q_OBJECT

public:
    explicit RemindDialog(QWidget *parent = nullptr);
    ~RemindDialog();
    void setShowInfo(RemindItem::Kind kind, RemindItem::Type type, 
        const QString &remind, const QDate &date, const QString &week, 
        const QTime &time, const QString &name = QString());
    QString name();
    void setModeReadOnly(bool flag);

private slots:
    void on_okButton_clicked();

private:
    Ui::RemindDialog *ui;
};

#endif // REMINDDIALOG_H
