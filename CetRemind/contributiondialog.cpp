#include "contributiondialog.h"
#include "ui_contributiondialog.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTextCodec>
#include <QFileDialog>
#include <QFile>

#define URL_AUTH_LOG                    "http://172.16.1.2/Passport/LoginAuth"
#define URL_GET_WORKOVERTIMEDETAIL      "http://172.16.1.2:8082/WorkOvertime/GetWorkOvertimeDetailList"
#define URL_GET_MONTHSIGNINFO           "http://172.16.1.2:8082/AttendanceBill/GetMonthSignInfo"
//#define URL_GET_FESTIVALHOLIDAY         "http://bitefu.net/jiari/?d="
#define URL_GET_FESTIVALHOLIDAY         "http://tool.bjzrch.com/jiari/?d="


#define METHOD_POST                     "POST"
#define METHOD_GET                      "GET"

#define CONTENTTYPE_FORM_URLENCODED     "application/x-www-form-urlencoded"
#define CONTENTTYPE_JSON                "application/json"

#define CONTRIBUTION_BASE_YUAN          2200
#define CONTRIBUTION_DAYS               21.75

#define CONTRIB_SETTINGS_PREFIX      "ContribConfig"

ContributionDialog::ContributionDialog(QWidget *parent) :
    QDialog(parent)
    , ui(new Ui::ContributionDialog)
    , m_settings(new QSettings("Configs/Contribution.ini", QSettings::IniFormat))
    , m_manager(new QNetworkAccessManager(this))
    , m_cookie()
    , m_redirection()
    , m_holidayType(0)
    , m_contributionBase(CONTRIBUTION_BASE_YUAN)
{
    ui->setupUi(this);
    setWindowTitle("贡献计算");

    m_settings->beginGroup(QLatin1String(CONTRIB_SETTINGS_PREFIX));
    QString contribBase = m_settings->value(QLatin1String("contribBase"), "2200").toString();
    m_settings->endGroup();
    m_contributionBase = contribBase.toInt();
    ui->baseLineEdit->setText(contribBase);

    int column = 0;
    ui->tableWidget->setColumnWidth(column++, 160); // 部门
    ui->tableWidget->setColumnWidth(column++, 80);  // 姓名
    ui->tableWidget->setColumnWidth(column++, 90);  // 日期
    ui->tableWidget->setColumnWidth(column++, 80);  // 节假类型
    ui->tableWidget->setColumnWidth(column++, 90);  // 工作时数
    ui->tableWidget->setColumnWidth(column++, 180); // 贡献时间
    ui->tableWidget->setColumnWidth(column++, 80);  // 贡献时数
    ui->tableWidget->setColumnWidth(column++, 100); // 贡献意见
    ui->tableWidget->setColumnWidth(column++, 120); // 状态
    ui->tableWidget->setColumnWidth(column++, 80);  // 加班费
    ui->tableWidget->setColumnWidth(column++, 80);  // 补贴

    QDate curDate = QDate::currentDate();
    QDate endDate(curDate.year(), curDate.month(), 25);
    
    curDate = curDate.addMonths(-1); // 上个月
    QDate startDate(curDate.year(), curDate.month(), 26);
    
    ui->startTimeLineEdit->setText(startDate.toString("yyyy-MM-dd"));
    ui->endTimeLineEdit->setText(endDate.toString("yyyy-MM-dd"));

    connect(m_manager, &QNetworkAccessManager::finished, this, &ContributionDialog::doReplyFinished);
}

ContributionDialog::~ContributionDialog()
{
    delete m_manager;
    delete ui;
}

void ContributionDialog::getUserInfo(QString &username, QString &password)
{
    username = ui->userLineEdit->text();
    password = ui->passwordLineEdit->text();
}

void ContributionDialog::setUserInfo(const QString &username, const QString &password)
{
    ui->userLineEdit->setText(username);
    ui->passwordLineEdit->setText(password);
}

void ContributionDialog::on_calculateButton_clicked()
{
    if (m_cookie.isEmpty()) {
        passportLoginAuth();
    } else {
        getMonthSignInfo();
    }
}

// "Date(1665707139000)" -> QDateTime
QDateTime ContributionDialog::date2QDateTime(const QString &date)
{
    QDateTime dateTime;

    if (date.contains("Date(")) {
        int start = date.indexOf("(") + 1;
        int end = date.indexOf(")");
        qint64 msecs = date.mid(start, end-start).toLongLong();
        dateTime = QDateTime::fromMSecsSinceEpoch(msecs);
    }
    
    return dateTime;
}

void ContributionDialog::startRequest(const QString &method, const QString &url, 
    const QString &contentType, const QByteArray &data, const QByteArray &cookie)
{
    QNetworkRequest quest;

    qDebug() << QTime::currentTime() << "startRequest: url" << url 
             << "contentType" << contentType << "data" << data << "cookie" << cookie;
    
    quest.setUrl(QUrl(url));
    if (!contentType.isEmpty()) {
        quest.setHeader(QNetworkRequest::ContentTypeHeader, contentType);
    }
    if (!cookie.isEmpty()) {
        quest.setRawHeader("Cookie", cookie);
    }

    if (method.startsWith(METHOD_GET)) {
        m_manager->get(quest);
    } else if (method.startsWith(METHOD_POST)) {
        m_manager->post(quest, data);
    }
}

// 登入操作
void ContributionDialog::passportLoginAuth(void)
{
    QString user = ui->userLineEdit->text();
    QString password = ui->passwordLineEdit->text();
    
    QByteArray data;
    data.append("UserName=");
    data.append(QUrl::toPercentEncoding(user));
    data.append("&Password=");
    data.append(QUrl::toPercentEncoding(password));
    data.append("&AppKey=");
    qDebug() << "user" << user << "password" << password << "data" << data;
    
    startRequest(METHOD_POST, URL_AUTH_LOG, CONTENTTYPE_FORM_URLENCODED, data);
}

// 请求贡献数据
void ContributionDialog::getWorkOvertimeDetailList(void)
{
    m_contrInfo.clear();
    
    QString startTime = ui->startTimeLineEdit->text();
    QString endTime = ui->endTimeLineEdit->text();
    QDate startDate = QDate::fromString(startTime, "yyyy-MM-dd");
    QDate endDate = QDate::fromString(endTime, "yyyy-MM-dd");
    
    QJsonObject data;
    data.insert("FlowState", "99");
    data.insert("begintime", startTime);
    data.insert("deptId", "-1");
    data.insert("employeeId", "-1");
    data.insert("endtime", endTime);
    data.insert("limit", startDate.daysTo(endDate));
    data.insert("offset", 0);
    data.insert("overtimeType", "0");
    QJsonDocument hrsp(data);
    QByteArray dataArray = hrsp.toJson(QJsonDocument::Compact);
    qDebug() << "dataArray" << dataArray;

    startRequest(METHOD_POST, URL_GET_WORKOVERTIMEDETAIL, 
        CONTENTTYPE_JSON, dataArray, m_cookie);
}

// 请求打卡记录
void ContributionDialog::getMonthSignInfo(void)
{
    QDate startDate = QDate::fromString(ui->startTimeLineEdit->text(), "yyyy-MM-dd");
    QDate endDate = QDate::fromString(ui->endTimeLineEdit->text(), "yyyy-MM-dd");

    m_tipBox.setWindowTitle(tr("提示框"));
    m_tipBox.setText(tr("数据加载中，请稍等...\t"));
    m_tipBox.show();

    // 获取每天的工作时数
    m_dayHours.clear();
    qDebug() << "startDate" << startDate << "endDate" << endDate;
    while (startDate < endDate || startDate.month() == endDate.month()) {
        QJsonObject data;
        data.insert("deptId", "-1");
        data.insert("employeeId", "-1");
        data.insert("limit", 50);
        data.insert("offset", 0);
        data.insert("queryMonth", startDate.toString("yyyy-MM"));
        QJsonDocument hrsp(data);
        QByteArray dataArray = hrsp.toJson(QJsonDocument::Compact);

        startRequest(METHOD_POST, URL_GET_MONTHSIGNINFO, CONTENTTYPE_JSON, dataArray, m_cookie);

        QEventLoop eventLoop; // 挂起等待服务器响应
        connect(m_manager, &QNetworkAccessManager::finished, &eventLoop, &QEventLoop::quit);
        eventLoop.exec(QEventLoop::ExcludeUserInputEvents);

        startDate = startDate.addMonths(1); // 指向下一个月
    }

    // 获取贡献列表信息
    getWorkOvertimeDetailList();
}

// 贡献列表信息解析
bool ContributionDialog::parseWorkOvertimeDetailListJSON(const QString &data)
{
    QJsonParseError errRpt;
    QJsonDocument document = QJsonDocument::fromJson(data.toUtf8(), &errRpt);
    if (QJsonParseError::NoError != errRpt.error) {
        qDebug() << "JSON error1:" << errRpt.errorString();
        return false;
    }

    QTableWidget *tblWidget = ui->tableWidget;
    QAbstractItemModel *model = tblWidget->model();
    model->removeRows(0, model->rowCount());

    if (document.isObject()) {
        QJsonObject root = document.object();
        if (root.isEmpty()) return false;

        QJsonArray rows = root.value("rows").toArray();
        if (rows.isEmpty()) return false;

        QString deptName;
        QString employeeName;
        for (int i = 0; i < rows.size(); ++i) {
            QJsonObject row = rows.at(i).toObject();
            if (row.isEmpty())
                continue;

            deptName = row.value("DeptName").toString();
            employeeName = row.value("EmployeeName").toString();

            contributionInfo info;
            info.timeValue        = row.value("TimeValue").toString();
            info.realHours        = row.value("RealHours").toDouble();
            info.overTimeTypeName = row.value("OverTimeTypeName").toString();
            info.status           = row.value("Status").toInt();
            qDebug() << "deptName" << i << deptName << "employeeName" << employeeName
                     << "timeValue" << info.timeValue << "realHours" << info.realHours
                     << "overTimeTypeName" << info.overTimeTypeName << "status" << info.status;

            QString date = info.timeValue.split(" ").first().remove("-");
            if (3 /* 已撤销 */ != info.status) { // 不等于已撤销的才保存
                m_contrInfo.insert(date, info);
            }
        }

        double realHoursTotal = 0.0;        // 总计时长(贡献+调休)
        double contHoursTotal = 0.0;        // 贡献时长
        double overtimePayTotal = 0.0;      // 总加班费
        double lunchSubsidyTotal = 0.0;     // 午餐总补助的钱
        double dinnerSubsidyTotal = 0.0;    // 晚餐总补助的钱
        double contBonusTotal = 0.0;        // 贡献津贴
        double otherBonusTotal = 0.0;       // 其他津贴
        for (int i = 0; i < m_dayHours.keys().size(); ++i) {
            QString date = m_dayHours.keys().at(i);
            if (date.isEmpty()) continue;

            // 获取当前日期是 2：法定节假日 1：休息日 0：工作日
            startRequest(METHOD_GET, tr("%1%2").arg(URL_GET_FESTIVALHOLIDAY, date));
            QEventLoop eventLoop; // 挂起等待服务器响应
            connect(m_manager, &QNetworkAccessManager::finished, &eventLoop, &QEventLoop::quit);
            eventLoop.exec(QEventLoop::ExcludeUserInputEvents);

            QString strHolidayType;
            switch (m_holidayType) {
                case 0: strHolidayType = tr("工作日"); break; // 0：工作日
                case 1: strHolidayType = tr("休息日"); break; // 1：休息日
                case 2: strHolidayType = tr("法定节假日"); break; // 2：法定节假日
                default: strHolidayType = tr("未知"); break;
            }

            double workhours = (double)m_dayHours.value(date);
            // 午餐补助 工作日工作至少5.5小时才有5元午餐补贴
            double lunchSubsidy = (0 == m_holidayType && workhours >= 5.5)? 5.0 : 0.0;
            qDebug() << QTime::currentTime() << "date" << date << "holidayType" 
                     << strHolidayType
                     << "workhours" << workhours << "lunchSubsidy" << lunchSubsidy;

            QString strTimeValue;
            QString strContHours;
            QString strOverTimeTypeName;
            QString strStatus;
            QString strOvertimePay;
            QString strSubsidy;
            double dinnerSubsidy = 0.0; // 当天晚餐补贴
            if (!m_contrInfo.keys().contains(date)) {
                strTimeValue.append("-");
                strContHours.append("0");
                strOverTimeTypeName.append("-");
                strStatus.append("-");
                strOvertimePay.append("0");
                strSubsidy = QString::number(lunchSubsidy, 'g', 2);
            } else {
                contributionInfo info = (contributionInfo)m_contrInfo.value(date);
                switch (info.status) {
                    case 0: strStatus = tr("审批中"); break;
                    case 1: strStatus = tr("审批通过"); break;
                    case 3: strStatus = tr("已撤销"); break;
                    default: qDebug() << "status error" << info.status; break;
                }
                if (info.status == 3) info.realHours = 0.0; // 已撤销 工作时数清零
                if (info.overTimeTypeName.isEmpty()) info.overTimeTypeName.append("-");

                double multiple = 0.0;
                switch (m_holidayType) {
                    case 0: multiple = 1.5; break; // 0：工作日 加班1.5倍
                    case 1: multiple = 2.0; break; // 1：休息日 加班2.0倍
                    case 2: multiple = 3.0; break; // 2：法定节假日 加班3.0倍
                    default: break;
                }

                /* 工作日 真实加班超过5个小时 说明表示是公司年假调休假期 */
                if (0 == m_holidayType && info.realHours > 5.0) {
                    m_holidayType = 1;
                    strHolidayType = tr("休息日(公司)");
                    multiple = 2.0;
                }

                double overtimePay = 0.0;
                /* 审批中 && 审批通过 && 领贡献补贴 && 节假类型有效 */
                if (info.status <= 1 && m_holidayType >= 0 && m_holidayType <= 2) {
                    if (!info.overTimeTypeName.contains("补休")) {
                        overtimePay = m_contributionBase / CONTRIBUTION_DAYS 
                                        / 8 * multiple * info.realHours;
                        overtimePayTotal += overtimePay;      // 总加班费
                        contHoursTotal += info.realHours;     // 贡献时长
                        if (contHoursTotal < 36) {
                            contBonusTotal += overtimePay;
                        } else {
                            otherBonusTotal += overtimePay;
                        }
                        qDebug() << "contHoursTotal" << contHoursTotal 
                                 << "info.realHours" << info.realHours
                                 << "overtimePay" << overtimePay
                                 << "contBonusTotal" << contBonusTotal
                                 << "otherBonusTotal" << otherBonusTotal;
                    }
                    
                    /* 工作日加班至少2小时才有晚餐补贴 */
                    if (0 == m_holidayType && info.realHours >= 2.0) {
                        dinnerSubsidy = 20.0;
                    }
                }

                realHoursTotal     += info.realHours;         // 总计时长
                strTimeValue        = info.timeValue;
                strContHours        = QString::number(info.realHours, 'g', 2);
                strOverTimeTypeName = info.overTimeTypeName;
                strOvertimePay      = QString::number(overtimePay, 'g', 4);
                strSubsidy          = QString::number(lunchSubsidy + dinnerSubsidy, 'g', 2);
            }

            lunchSubsidyTotal += lunchSubsidy;      // 午餐总补贴
            dinnerSubsidyTotal += dinnerSubsidy;    // 晚餐总补贴
            otherBonusTotal += lunchSubsidy + dinnerSubsidy;

            QTableWidgetItem *deptNameItem = new QTableWidgetItem(deptName);
            QTableWidgetItem *employeeNameItem = new QTableWidgetItem(employeeName);
            QTableWidgetItem *dateItem = new QTableWidgetItem(date);
            QTableWidgetItem *workhoursItem = new QTableWidgetItem(QString::number(workhours, 'g', 3));
            QTableWidgetItem *timeValueItem = new QTableWidgetItem(strTimeValue);
            QTableWidgetItem *holidayTypeItem = new QTableWidgetItem(strHolidayType);
            QTableWidgetItem *applyHoursItem = new QTableWidgetItem(strContHours);
            QTableWidgetItem *overTimeTypeNameItem = new QTableWidgetItem(strOverTimeTypeName);
            QTableWidgetItem *statusItem = new QTableWidgetItem(strStatus);
            QTableWidgetItem *overtimePayItem = new QTableWidgetItem(strOvertimePay);
            QTableWidgetItem *subsidyItem = new QTableWidgetItem(strSubsidy);

            int column = 0;
            tblWidget->setRowCount(model->rowCount() + 1);
            tblWidget->setItem(i, column++, deptNameItem);
            tblWidget->setItem(i, column++, employeeNameItem);
            tblWidget->setItem(i, column++, dateItem);
            tblWidget->setItem(i, column++, workhoursItem);
            tblWidget->setItem(i, column++, holidayTypeItem);
            tblWidget->setItem(i, column++, timeValueItem);
            tblWidget->setItem(i, column++, applyHoursItem);
            tblWidget->setItem(i, column++, overTimeTypeNameItem);
            tblWidget->setItem(i, column++, statusItem);
            tblWidget->setItem(i, column++, overtimePayItem);
            tblWidget->setItem(i, column++, subsidyItem);
        }

        int index = model->rowCount();
        tblWidget->setRowCount(model->rowCount() + 5);
        for (int col = 8; (8 == col); index += 1) {
            QString strRealHoursTotal = QString::number(realHoursTotal, 'g', 6);
            QString strContHoursTotal = QString::number(contHoursTotal, 'g', 6);
            tblWidget->setItem(index, col++, new QTableWidgetItem("总计/贡献(小时)"));
            tblWidget->setItem(index, col++, new QTableWidgetItem(strRealHoursTotal));
            tblWidget->setItem(index, col++, new QTableWidgetItem(strContHoursTotal));
        }
        for (int col = 8; (8 == col); index += 1) {
            QString strFactor;
            double maxTimeOff = 0.0;
            if (realHoursTotal > 36.0) {
                maxTimeOff = realHoursTotal * 0.20;
                strFactor = "20%";
            } else if (realHoursTotal > 24.0) {
                maxTimeOff = realHoursTotal * 0.15;
                strFactor = "15%";
            } else if (realHoursTotal > 16.0) {
                maxTimeOff = realHoursTotal * 0.10;
                strFactor = "10%";
            } else {
                maxTimeOff = realHoursTotal * 0.05;
                strFactor = "5%";
            }
            QString strMaxTimeOff = QString::number(maxTimeOff, 'g', 6);
            tblWidget->setItem(index, col++, new QTableWidgetItem("可调休(小时)/系数"));
            tblWidget->setItem(index, col++, new QTableWidgetItem(strMaxTimeOff));
            tblWidget->setItem(index, col++, new QTableWidgetItem(strFactor));
        }
        for (int col = 8; (8 == col); index += 1) {
            QString strOvertimePayTotal = QString::number(overtimePayTotal, 'g', 6);
            QString strSubsidyTotal = QString::number(lunchSubsidyTotal + dinnerSubsidyTotal, 'g', 6);
            tblWidget->setItem(index, col++, new QTableWidgetItem("总计单项(元)"));
            tblWidget->setItem(index, col++, new QTableWidgetItem(strOvertimePayTotal));
            tblWidget->setItem(index, col++, new QTableWidgetItem(strSubsidyTotal));
        }
        for (int col = 8; (8 == col); index += 1) {
            #if 0
            QString strContBonusTotal = QString::number(overtimePayTotal + dinnerSubsidyTotal, 'g', 6);
            QString strOtherBonusTotal = QString::number(lunchSubsidyTotal, 'g', 6);
            tblWidget->setItem(index, col++, new QTableWidgetItem("贡献/其他津贴"));
            tblWidget->setItem(index, col++, new QTableWidgetItem(strContBonusTotal));
            tblWidget->setItem(index, col++, new QTableWidgetItem(strOtherBonusTotal));
            #endif
            
            QString strContBonusTotal = QString::number(contBonusTotal, 'g', 6);
            QString strOtherBonusTotal = QString::number(otherBonusTotal, 'g', 6);
            tblWidget->setItem(index, col++, new QTableWidgetItem("贡献/其他津贴(元)"));
            tblWidget->setItem(index, col++, new QTableWidgetItem(strContBonusTotal));
            tblWidget->setItem(index, col++, new QTableWidgetItem(strOtherBonusTotal));
        }
        for (int col = 8; (8 == col); index += 1) {
            QString strAmountTotal = QString::number(overtimePayTotal + lunchSubsidyTotal 
                                                     + dinnerSubsidyTotal, 'g', 6);
            tblWidget->setItem(index, col++, new QTableWidgetItem("总计(元)"));
            tblWidget->setItem(index, col++, new QTableWidgetItem(strAmountTotal));
        }
        tblWidget->setCurrentIndex(model->index(index, 10));
        m_tipBox.hide();
    }

    return true;
}

bool ContributionDialog::parseMonthSignInfoJSON(const QString &data)
{
    QJsonParseError errRpt;
    QJsonDocument document = QJsonDocument::fromJson(data.toUtf8(), &errRpt);
    if (QJsonParseError::NoError != errRpt.error) {
        qDebug() << "JSON error1:" << errRpt.errorString();
        return false;
    }

    if (document.isObject()) {
        QJsonObject root = document.object();
        if (root.isEmpty()) return false;

        int total = root.value("total").toInt();
        if (total <= 0) return false;
        
        QJsonArray rows = root.value("rows").toArray();
        if (rows.isEmpty()) return false;

        QDateTime startTime = QDateTime::fromString(ui->startTimeLineEdit->text(), "yyyy-MM-dd");
        QDateTime endTime = QDateTime::fromString(ui->endTimeLineEdit->text(), "yyyy-MM-dd");
        for (int i = 0; i < rows.size(); ++i) {
            QJsonObject row = rows.at(i).toObject();
            if (row.isEmpty())
                continue;

            QString isBusinessStr = row.value("IsBusinessStr").toString();
            if (isBusinessStr.contains("出差"))
                continue;
            QDateTime signDT = date2QDateTime(row.value("SignDT").toString());
            if (signDT < startTime || signDT > endTime)
                continue;
            
            QDateTime amInTime = date2QDateTime(row.value("AMInTime").toString());
            QDateTime amOutTime = date2QDateTime(row.value("AMOutTime").toString());
            QDateTime pmInTime = date2QDateTime(row.value("PMInTime").toString());
            QDateTime pmOutTime = date2QDateTime(row.value("PMOutTime").toString());
            QDateTime lastCheckTime = date2QDateTime(row.value("LastCheckTime").toString());

            double hours = 0.0;
            if (amInTime.isValid() && amOutTime.isValid()) {
                QDateTime startTime = amInTime;
                if (startTime.time() < QTime(8, 0, 0)) { // 小于8:00:00
                    int minute = startTime.time().minute() + 30;
                    if (minute >= 60) {
                        startTime.setTime(QTime(startTime.time().hour() + 1, 00, 0));
                    } else {
                        startTime.setTime(QTime(startTime.time().hour(), 30, 0));
                    }
                } else { // 大于8:00:00
                    if (startTime.time() <= QTime(8, 45, 59)) { // 15分钟内不算迟到 一个月有三次
                        startTime.setTime(QTime(8, 30, 0));
                    }
                }
                if (amOutTime.time() > QTime(12, 0, 0)) {
                    amOutTime.setTime(QTime(12, 0, 0));
                }
                qint64 minute = startTime.secsTo(amOutTime) / 60;
                hours += (minute / 60 + ((minute % 60 >= 30)? 0.5 : 0.0));
                //qDebug() << "minute" << minute << (minute / 60 + ((minute % 60 >= 30)? 0.5 : 0.0));
            }
            if (pmInTime.isValid() && pmOutTime.isValid()) {
                QDateTime startTime = pmInTime;
                if (startTime.time() <= QTime(13, 30, 0)) {
                    startTime.setTime(QTime(13, 30, 0));
                }
                if (pmOutTime.time() > QTime(17, 50, 0)) {
                    pmOutTime.setTime(QTime(18, 0, 0));
                }
                qint64 minute = startTime.secsTo(pmOutTime) / 60;
                hours += (minute / 60 + ((minute % 60 >= 30)? 0.5 : 0.0));
                //qDebug() << "minute" << minute << (minute / 60 + ((minute % 60 >= 30)? 0.5 : 0.0));
            }

            if (lastCheckTime.isValid()) {
                QDateTime startTime = lastCheckTime;
                startTime.setTime(pmOutTime.time());
                if (startTime.time() < QTime(18, 32, 0)) {
                    startTime.setTime(QTime(18, 30, 0));
                }
                qint64 minute = startTime.secsTo(lastCheckTime) / 60;
                hours += (minute / 60 + ((minute % 60 >= 30)? 0.5 : 0.0));
                //qDebug() << "minute" << minute << (minute / 60 + ((minute % 60 >= 30)? 0.5 : 0.0));
            }

            qDebug() << "signDT" << i << signDT.toString("yyyy-MM-dd hh:mm:ss")
                     << "amInTime" << amInTime.toString("yyyy-MM-dd hh:mm:ss")
                     << "amOutTime" << amOutTime.toString("yyyy-MM-dd hh:mm:ss")
                     << "pmInTime" << pmInTime.toString("yyyy-MM-dd hh:mm:ss")
                     << "pmOutTime" << pmOutTime.toString("yyyy-MM-dd hh:mm:ss")
                     << "lastCheckTime" << lastCheckTime.toString("yyyy-MM-dd hh:mm:ss")
                     << "hours" << hours;
            if (hours > 0) {
                m_dayHours.insert(signDT.toString("yyyyMMdd"), hours);
            }
        }
    }

    return true;
}

void ContributionDialog::doReplyFinished(QNetworkReply *reply)
{
    QTextCodec *tc = QTextCodec::codecForName("UTF-8");
    QString allData = tc->toUnicode(reply->readAll());
    QUrl url = reply->url().toString();
    m_cookie = reply->rawHeader("Set-Cookie");

    qDebug() << QTime::currentTime() << "doReplyFinished: url" 
             << url << "m_cookie" << m_cookie << "allData" << allData;
    if (url == QUrl(URL_AUTH_LOG)) {
        m_redirection = reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
        if (!m_redirection.isEmpty()) {
            startRequest(METHOD_GET, m_redirection.toString());
        }
    } else if (url == m_redirection) {
        qDebug() << QTime::currentTime() << "doReplyFinished: url" 
                 << url << "m_redirection" << m_redirection;
        getMonthSignInfo();
    } else if (url == QUrl(URL_GET_MONTHSIGNINFO)) {
        if (!parseMonthSignInfoJSON(allData)) {
            m_cookie.clear();
        }
    } else if (url == QUrl(URL_GET_WORKOVERTIMEDETAIL)) {
        if (!parseWorkOvertimeDetailListJSON(allData)) {
            m_cookie.clear();
            m_tipBox.hide();
        }
    } else if (url.toString().contains(URL_GET_FESTIVALHOLIDAY)) {
        m_holidayType = allData.toInt();
    }

    reply->deleteLater();
}


void ContributionDialog::on_baseLineEdit_textChanged(const QString &arg1)
{
    m_contributionBase = arg1.toInt();
    m_settings->beginGroup(QLatin1String(CONTRIB_SETTINGS_PREFIX));
    m_settings->setValue(QLatin1String("contribBase"), arg1);
    m_settings->endGroup();
}

void ContributionDialog::on_exportButton_clicked()
{
    QString filename = QFileDialog::getSaveFileName(this, tr("导出"), "./", "CSV文件 (*.csv)");
    if (filename.isEmpty()) {
        return;
    }

    QFile file(filename);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, tr("警告"), tr("打开文件(%1)失败").arg(filename));
        return;
    }

    QTextStream out(&file);
    int columnCount = ui->tableWidget->columnCount();
    for (int col = 0; col < columnCount; ++col) { // 表头打印
        QTableWidgetItem *item = ui->tableWidget->horizontalHeaderItem(col);
        if (!item) {
            continue;
        }
        out << item->text();
        if (col == (columnCount-1)) {
            out << "\n";
        } else {
            out << ",";
        }
    }
    
    for (int row = 0; row < ui->tableWidget->rowCount(); ++row) { // 内容打印
        for (int col = 0; col < columnCount; ++col) {
            QTableWidgetItem *item = ui->tableWidget->item(row, col);
            if (!item) {
                out << ",";
                continue;
            } else {
                out << item->text();
                if (col == (columnCount-1)) {
                    out << "\n";
                } else {
                    out << ",";
                }
            }
        }
    }
    out.flush();
    file.close();
}
