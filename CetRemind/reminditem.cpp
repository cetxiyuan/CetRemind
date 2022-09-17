#include "reminditem.h"

RemindItem::RemindItem(QListWidget *view, Kind kind, Type type, 
        const QString &name, const QString &remind, const QTime &time)
        : QListWidgetItem(view)
{
    m_kind = kind;
    m_type = type;
    m_name = name;
    m_remind = remind;
    m_time = m_tmpTime = time;
    m_weekIndex = -1;
}

RemindItem::RemindItem(QListWidget *view, Kind kind, Type type, 
        const QString &name, const QString &remind, int weekIndex, 
        const QTime &time) : QListWidgetItem(view)
{
    m_kind = kind;
    m_type = type;
    m_name = name;
    m_remind = remind;
    m_time = m_tmpTime = time;
    m_weekIndex = weekIndex;
}

RemindItem::RemindItem(QListWidget *view, Kind kind, Type type, 
        const QString &name, const QString &remind, const QDate &date, 
        const QTime &time) : QListWidgetItem(view)
{
    m_kind = kind;
    m_type = type;
    m_name = name;
    m_remind = remind;
    m_time = m_tmpTime = time;
    m_date = date;
    m_weekIndex = -1;
}

RemindItem::Kind RemindItem::kind()
{
    return m_kind;
}

RemindItem::Type RemindItem::type()
{
    return m_type;
}

QString RemindItem::name()
{
    return m_name;
}

QString RemindItem::remind()
{
    return m_remind;
}

QTime RemindItem::time()
{
    return m_time;
}

int RemindItem::weekIndex()
{
    return m_weekIndex;
}

QDate RemindItem::date()
{
    return m_date;
}

QTime RemindItem::tmpTime()
{
    return m_tmpTime;
}

void RemindItem::setTmpTime(const QTime &time)
{
    m_tmpTime = time;
}

