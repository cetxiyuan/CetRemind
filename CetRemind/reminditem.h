#ifndef REMINDITEM_H
#define REMINDITEM_H

#include <QDate>
#include <QTime>
#include <QListWidgetItem>

class RemindItem : public QListWidgetItem
{
public:
    enum Type {
        TYPE_URLPATH = 0,   /**< 打开URL路径模式 */
        TYPE_REMINDBOX,     /**< 打开提醒框模式 */
        TYPE_SYSTEMCMD,     /**< 执行系统命令 */
    };
    enum Kind {
        KIND_EVERY_DAY = 0, /**< 每天提醒 */
        KIND_WEEK,          /**< 星期提醒 */
        KIND_DATE,          /**< 日期提醒 */
    };
    explicit RemindItem(QListWidget *view, Kind kind, Type type, 
        const QString &name, const QString &remind, const QTime &time);
    RemindItem(QListWidget *view, Kind kind, Type type, const QString &name, 
        const QString &remind, int weekIndex, const QTime &time);
    RemindItem(QListWidget *view, Kind kind, Type type, const QString &name, 
        const QString &remind, const QDate &date, const QTime &time);

    Kind kind();
    Type type();
    QString name();
    QString remind();
    QTime time();
    int weekIndex();
    QDate date();

    QTime tmpTime();
    void setTmpTime(const QTime &time);

private:
    Kind m_kind;
    Type m_type;
    QString m_name;
    QString m_remind;
    QTime m_time;
    int m_weekIndex;
    QDate m_date;

    QTime m_tmpTime;
};

#endif // REMINDITEM_H
