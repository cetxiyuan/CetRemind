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

#define DESC_CONTRIB_MULTIPLES  \
    "加班换算倍数：法定日3倍，休息日2倍，工作日1.5倍（工作日：≥5.5小时5元午餐补贴，加班≥2小时20元晚餐补贴）"
#define DESC_CONTRIB_CONVERSION_TABLE   "调休换算表: [0,16]-5% (16,24]-10% (24,36]-15% (36,N]-20%"

#define TIP_CONTRIBUTION_INFO           tr("%1\n%2").arg(DESC_CONTRIB_MULTIPLES, DESC_CONTRIB_CONVERSION_TABLE)

#define URL_AUTH_LOG                    "http://172.16.1.2/Passport/LoginAuth"
#define URL_GET_WORKOVERTIMEDETAIL      "http://172.16.1.2:8082/WorkOvertime/GetWorkOvertimeDetailList"
#define URL_GET_MONTHSIGNINFO           "http://172.16.1.2:8082/AttendanceBill/GetMonthSignInfo"
//#define URL_GET_FESTIVALHOLIDAY         "http://bitefu.net/jiari/?d="
//#define URL_GET_FESTIVALHOLIDAY         "http://tool.bjzrch.com/jiari/?d="
#define URL_GET_FESTIVALHOLIDAY         "http://tool.bitefu.net/jiari/?d="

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
    ui->tipLabel->setText(TIP_CONTRIBUTION_INFO);

    int column = 0;
    ui->tableWidget->setColumnWidth(column++, 160); // 部门
    ui->tableWidget->setColumnWidth(column++, 80);  // 姓名
    ui->tableWidget->setColumnWidth(column++, 90);  // 日期
    ui->tableWidget->setColumnWidth(column++, 80);  // 节假类型
    ui->tableWidget->setColumnWidth(column++, 90);  // 工作时数
    ui->tableWidget->setColumnWidth(column++, 180); // 贡献时间
    ui->tableWidget->setColumnWidth(column++, 80);  // 贡献时数
    ui->tableWidget->setColumnWidth(column++, 150); // 贡献意见
    ui->tableWidget->setColumnWidth(column++, 120); // 状态
    ui->tableWidget->setColumnWidth(column++, 80);  // 加班费
    ui->tableWidget->setColumnWidth(column++, 80);  // 补贴
    ui->tableWidget->setRowHeight(0, 300);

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
#if 0
    QString allData = "{\"total\":17,\"rows\":[{\"BillID\":700758,\"BillCode\":\"24700747\",\"BillDate\":null,\"EmployeeID\":2886,\"DeptID\":80,\"Reason\":\"测试戴姆勒新打的测试包\",\"ApplyBeginTime\":\"\\/Date(1720742400000)\\/\",\"ApplyEndTime\":\"\\/Date(1720744200000)\\/\",\"ApplyHours\":0.5,\"RealBeginTime\":\"\\/Date(-2209017600000)\\/\",\"RealEndTime\":\"\\/Date(-2209017600000)\\/\",\"RealHours\":null,\"OverTimeEffect\":null,\"CompleteDsr\":\"\",\"TaskBillID\":\"2404444\",\"TaskDescription\":null,\"TaskClass\":null,\"OverTimeType\":0,\"IsMeal\":0,\"MealClass\":\"不订餐\",\"flag\":null,\"Status\":0,\"CheckManID\":null,\"CheckTime\":null,\"CreateManID\":null,\"CreateTime\":null,\"ModifyManID\":null,\"ModifyTime\":null,\"DeptName\":\"研发中心.产品研发一部\",\"EmployeeName\":\"郑安峰\",\"OverTimeTypeName\":null,\"career_type\":0,\"Mobile\":null,\"Duty\":null,\"PerformanceTime\":0,\"OverTimeEffectName\":null,\"MessageID\":0,\"IsBack\":0,\"NextStepID\":0,\"FlowID\":0,\"NowStepID\":0,\"TopicID\":869082,\"FormSearchUrl\":\"/WorkOvertime/ShowOverTimeBillDetail\",\"CheckTimeStr\":null,\"DelApplyDate\":null,\"DelApplyBeginTime\":null,\"DelApplyEndTime\":null,\"DelRealDate\":null,\"DelRealBeginTime\":null,\"DelRealEndTime\":null,\"TimeValue\":\"2024-07-12 08:00 至 08:30\",\"BlnEdiOverTimeType\":0,\"OverTimeTypeView\":null,\"recordInfo\":null,\"recordChartInfo\":null},{\"BillID\":700409,\"BillCode\":\"24700398\",\"BillDate\":null,\"EmployeeID\":2886,\"DeptID\":80,\"Reason\":\"戴姆勒整理打包，提供实车测试包\",\"ApplyBeginTime\":\"\\/Date(1720693800000)\\/\","
"\"ApplyEndTime\":\"\\/Date(1720787400000)\\/\",\"ApplyHours\":2,\"RealBeginTime\":\"\\/Date(1720693800000)\\/\",\"RealEndTime\":\"\\/Date(1720704600000)\\/\",\"RealHours\":3,\"OverTimeEffect\":null,\"CompleteDsr\":\"集成算法  dvrserver重新打包测试\",\"TaskBillID\":\"2404444\",\"TaskDescription\":null,\"TaskClass\":null,\"OverTimeType\":3,\"IsMeal\":0,\"MealClass\":\"不订餐\",\"flag\":null,\"Status\":0,\"CheckManID\":null,\"CheckTime\":null,\"CreateManID\":null,\"CreateTime\":null,\"ModifyManID\":null,\"ModifyTime\":null,\"DeptName\":\"研发中心.产品研发一部\",\"EmployeeName\":\"郑安峰\",\"OverTimeTypeName\":\"领贡献补贴\",\"career_type\":0,\"Mobile\":null,\"Duty\":null,\"PerformanceTime\":0,\"OverTimeEffectName\":null,\"MessageID\":0,\"IsBack\":0,\"NextStepID\":0,\"FlowID\":0,\"NowStepID\":0,\"TopicID\":868706,\"FormSearchUrl\":\"/WorkOvertime/ShowOverTimeBillDetail\",\"CheckTimeStr\":null,\"DelApplyDate\":null,\"DelApplyBeginTime\":null,\"DelApplyEndTime\":null,\"DelRealDate\":null,\"DelRealBeginTime\":null,\"DelRealEndTime\":null,\"TimeValue\":\"2024-07-11 18:30 至 21:30\",\"BlnEdiOverTimeType\":0,\"OverTimeTypeView\":null,\"recordInfo\":null,\"recordChartInfo\":null},{\"BillID\":699399,\"BillCode\":\"24699388\",\"BillDate\":null,\"EmployeeID\":2886,\"DeptID\":80,\"Reason\":\"排查RA定位数据问题\",\"ApplyBeginTime\":\"\\/Date(1720569600000)\\/\",\"ApplyEndTime\":\"\\/Date(1720744200000)\\/\",\"ApplyHours\":0.5,\"RealBeginTime\":\"\\/Date(1720569600000)\\/\",\"RealEndTime\":\"\\/Date(1720571400000)\\/\",\"RealHours\":0.5,"
"\"OverTimeEffect\":null,\"CompleteDsr\":\"未发现丢失数据，待继续挂机排查\",\"TaskBillID\":\"2404444\",\"TaskDescription\":null,\"TaskClass\":null,\"OverTimeType\":1,\"IsMeal\":0,\"MealClass\":\"不订餐\",\"flag\":null,\"Status\":1,\"CheckManID\":null,\"CheckTime\":null,\"CreateManID\":null,\"CreateTime\":null,\"ModifyManID\":null,\"ModifyTime\":null,\"DeptName\":\"研发中心.产品研发一部\",\"EmployeeName\":\"郑安峰\",\"OverTimeTypeName\":\"补休\",\"career_type\":0,\"Mobile\":null,\"Duty\":null,\"PerformanceTime\":0,\"OverTimeEffectName\":null,\"MessageID\":0,\"IsBack\":0,\"NextStepID\":0,\"FlowID\":0,\"NowStepID\":0,\"TopicID\":867494,\"FormSearchUrl\":\"/WorkOvertime/ShowOverTimeBillDetail\",\"CheckTimeStr\":null,\"DelApplyDate\":null,\"DelApplyBeginTime\":null,\"DelApplyEndTime\":null,\"DelRealDate\":null,\"DelRealBeginTime\":null,\"DelRealEndTime\":null,\"TimeValue\":\"2024-07-10 08:00 至 08:30\",\"BlnEdiOverTimeType\":1,\"OverTimeTypeView\":null,\"recordInfo\":null,\"recordChartInfo\":null},{\"BillID\":698837,\"BillCode\":\"24698826\",\"BillDate\":null,\"EmployeeID\":2886,\"DeptID\":80,\"Reason\":\"整理spec资料，准备开列会讨论\",\"ApplyBeginTime\":\"\\/Date(1720483200000)\\/\",\"ApplyEndTime\":\"\\/Date(1720744200000)\\/\",\"ApplyHours\":0.5,\"RealBeginTime\":\"\\/Date(1720483200000)\\/\",\"RealEndTime\":\"\\/Date(1720485000000)\\/\",\"RealHours\":0.5,\"OverTimeEffect\":null,\"CompleteDsr\":\"完成spec资料整理，待开列会讨论\",\"TaskBillID\":\"2404444\",\"TaskDescription\":null,\"TaskClass\":null,\"OverTimeType\":1,\"IsMeal\":0,"
"\"MealClass\":\"不订餐\",\"flag\":null,\"Status\":1,\"CheckManID\":null,\"CheckTime\":null,\"CreateManID\":null,\"CreateTime\":null,\"ModifyManID\":null,\"ModifyTime\":null,\"DeptName\":\"研发中心.产品研发一部\",\"EmployeeName\":\"郑安峰\",\"OverTimeTypeName\":\"补休\",\"career_type\":0,\"Mobile\":null,\"Duty\":null,\"PerformanceTime\":0,\"OverTimeEffectName\":null,\"MessageID\":0,\"IsBack\":0,\"NextStepID\":0,\"FlowID\":0,\"NowStepID\":0,\"TopicID\":866860,\"FormSearchUrl\":\"/WorkOvertime/ShowOverTimeBillDetail\",\"CheckTimeStr\":null,\"DelApplyDate\":null,\"DelApplyBeginTime\":null,\"DelApplyEndTime\":null,\"DelRealDate\":null,\"DelRealBeginTime\":null,\"DelRealEndTime\":null,\"TimeValue\":\"2024-07-09 08:00 至 08:30\",\"BlnEdiOverTimeType\":1,\"OverTimeTypeView\":null,\"recordInfo\":null,\"recordChartInfo\":null},{\"BillID\":698337,\"BillCode\":\"24698326\",\"BillDate\":null,\"EmployeeID\":2886,\"DeptID\":80,\"Reason\":\"scania的spec评估\",\"ApplyBeginTime\":\"\\/Date(1720434600000)\\/\",\"ApplyEndTime\":\"\\/Date(1720787400000)\\/\",\"ApplyHours\":2,\"RealBeginTime\":\"\\/Date(1720434600000)\\/\",\"RealEndTime\":\"\\/Date(1720443600000)\\/\",\"RealHours\":2.5,\"OverTimeEffect\":null,\"CompleteDsr\":\"完成spec评估，发现两个问题，已经反馈给项目经理和客户，待继续反馈\",\"TaskBillID\":\"2404444\",\"TaskDescription\":null,\"TaskClass\":null,\"OverTimeType\":3,\"IsMeal\":0,\"MealClass\":\"不订餐\",\"flag\":null,\"Status\":1,\"CheckManID\":null,\"CheckTime\":null,\"CreateManID\":null,\"CreateTime\":null,\"ModifyManID\":null,"
"\"ModifyTime\":null,\"DeptName\":\"研发中心.产品研发一部\",\"EmployeeName\":\"郑安峰\",\"OverTimeTypeName\":\"领贡献补贴\",\"career_type\":0,\"Mobile\":null,\"Duty\":null,\"PerformanceTime\":0,\"OverTimeEffectName\":null,\"MessageID\":0,\"IsBack\":0,\"NextStepID\":0,\"FlowID\":0,\"NowStepID\":0,\"TopicID\":866295,\"FormSearchUrl\":\"/WorkOvertime/ShowOverTimeBillDetail\",\"CheckTimeStr\":null,\"DelApplyDate\":null,\"DelApplyBeginTime\":null,\"DelApplyEndTime\":null,\"DelRealDate\":null,\"DelRealBeginTime\":null,\"DelRealEndTime\":null,\"TimeValue\":\"2024-07-08 18:30 至 21:00\",\"BlnEdiOverTimeType\":0,\"OverTimeTypeView\":null,\"recordInfo\":null,\"recordChartInfo\":null},{\"BillID\":698100,\"BillCode\":\"24698089\",\"BillDate\":null,\"EmployeeID\":2886,\"DeptID\":80,\"Reason\":\"排查挂机日志\",\"ApplyBeginTime\":\"\\/Date(1720396800000)\\/\",\"ApplyEndTime\":\"\\/Date(1720744200000)\\/\",\"ApplyHours\":0.5,\"RealBeginTime\":\"\\/Date(1720396800000)\\/\",\"RealEndTime\":\"\\/Date(1720398600000)\\/\",\"RealHours\":0.5,\"OverTimeEffect\":null,\"CompleteDsr\":\"排查挂机日志，未发现复位问题\",\"TaskBillID\":\"2404444\",\"TaskDescription\":null,\"TaskClass\":null,\"OverTimeType\":1,\"IsMeal\":0,\"MealClass\":\"不订餐\",\"flag\":null,\"Status\":1,\"CheckManID\":null,\"CheckTime\":null,\"CreateManID\":null,\"CreateTime\":null,\"ModifyManID\":null,\"ModifyTime\":null,\"DeptName\":\"研发中心.产品研发一部\",\"EmployeeName\":\"郑安峰\",\"OverTimeTypeName\":\"补休\",\"career_type\":0,\"Mobile\":null,\"Duty\":null,\"PerformanceTime\":0,"
"\"OverTimeEffectName\":null,\"MessageID\":0,\"IsBack\":0,\"NextStepID\":0,\"FlowID\":0,\"NowStepID\":0,\"TopicID\":865962,\"FormSearchUrl\":\"/WorkOvertime/ShowOverTimeBillDetail\",\"CheckTimeStr\":null,\"DelApplyDate\":null,\"DelApplyBeginTime\":null,\"DelApplyEndTime\":null,\"DelRealDate\":null,\"DelRealBeginTime\":null,\"DelRealEndTime\":null,\"TimeValue\":\"2024-07-08 08:00 至 08:30\",\"BlnEdiOverTimeType\":1,\"OverTimeTypeView\":null,\"recordInfo\":null,\"recordChartInfo\":null},{\"BillID\":697886,\"BillCode\":\"24697875\",\"BillDate\":null,\"EmployeeID\":2886,\"DeptID\":80,\"Reason\":\"pingcode 填写\",\"ApplyBeginTime\":\"\\/Date(1720330200000)\\/\",\"ApplyEndTime\":\"\\/Date(1720778400000)\\/\",\"ApplyHours\":4.5,\"RealBeginTime\":\"\\/Date(1720330200000)\\/\",\"RealEndTime\":\"\\/Date(1720346400000)\\/\",\"RealHours\":4.5,\"OverTimeEffect\":null,\"CompleteDsr\":\"1.排查 scania的dv can1丢帧问题\\r\\n2.填写部分pingcode工时\",\"TaskBillID\":\"2404444\",\"TaskDescription\":null,\"TaskClass\":null,\"OverTimeType\":3,\"IsMeal\":0,\"MealClass\":\"不订餐\",\"flag\":null,\"Status\":1,\"CheckManID\":null,\"CheckTime\":null,\"CreateManID\":null,\"CreateTime\":null,\"ModifyManID\":null,\"ModifyTime\":null,\"DeptName\":\"研发中心.产品研发一部\",\"EmployeeName\":\"郑安峰\",\"OverTimeTypeName\":\"领贡献补贴\",\"career_type\":0,\"Mobile\":null,\"Duty\":null,\"PerformanceTime\":0,\"OverTimeEffectName\":null,\"MessageID\":0,\"IsBack\":0,\"NextStepID\":0,\"FlowID\":0,\"NowStepID\":0,\"TopicID\":865714,\"FormSearchUrl\":\"/WorkOvertime/ShowOverTimeBillDetail\","
"\"CheckTimeStr\":null,\"DelApplyDate\":null,\"DelApplyBeginTime\":null,\"DelApplyEndTime\":null,\"DelRealDate\":null,\"DelRealBeginTime\":null,\"DelRealEndTime\":null,\"TimeValue\":\"2024-07-07 13:30 至 18:00\",\"BlnEdiOverTimeType\":0,\"OverTimeTypeView\":null,\"recordInfo\":null,\"recordChartInfo\":null},{\"BillID\":697025,\"BillCode\":\"24697014\",\"BillDate\":null,\"EmployeeID\":2886,\"DeptID\":80,\"Reason\":\"dml实车反馈问题整理及回复客户\",\"ApplyBeginTime\":\"\\/Date(1720137600000)\\/\",\"ApplyEndTime\":\"\\/Date(1720744200000)\\/\",\"ApplyHours\":0.5,\"RealBeginTime\":\"\\/Date(1720137600000)\\/\",\"RealEndTime\":\"\\/Date(1720139400000)\\/\",\"RealHours\":0.5,\"OverTimeEffect\":null,\"CompleteDsr\":\"整理客户实车反馈的问题表格，并邮件回复客户\",\"TaskBillID\":\"2404444\",\"TaskDescription\":null,\"TaskClass\":null,\"OverTimeType\":3,\"IsMeal\":0,\"MealClass\":\"不订餐\",\"flag\":null,\"Status\":1,\"CheckManID\":null,\"CheckTime\":null,\"CreateManID\":null,\"CreateTime\":null,\"ModifyManID\":null,\"ModifyTime\":null,\"DeptName\":\"研发中心.产品研发一部\",\"EmployeeName\":\"郑安峰\",\"OverTimeTypeName\":\"领贡献补贴\",\"career_type\":0,\"Mobile\":null,\"Duty\":null,\"PerformanceTime\":0,\"OverTimeEffectName\":null,\"MessageID\":0,\"IsBack\":0,\"NextStepID\":0,\"FlowID\":0,\"NowStepID\":0,\"TopicID\":864712,\"FormSearchUrl\":\"/WorkOvertime/ShowOverTimeBillDetail\",\"CheckTimeStr\":null,\"DelApplyDate\":null,\"DelApplyBeginTime\":null,\"DelApplyEndTime\":null,\"DelRealDate\":null,\"DelRealBeginTime\":null,\"DelRealEndTime\":null,"
"\"TimeValue\":\"2024-07-05 08:00 至 08:30\",\"BlnEdiOverTimeType\":0,\"OverTimeTypeView\":null,\"recordInfo\":null,\"recordChartInfo\":null},{\"BillID\":697024,\"BillCode\":\"24697013\",\"BillDate\":null,\"EmployeeID\":2886,\"DeptID\":80,\"Reason\":\"dml 客户反馈的问题排查\",\"ApplyBeginTime\":\"\\/Date(1720089000000)\\/\",\"ApplyEndTime\":\"\\/Date(1720787400000)\\/\",\"ApplyHours\":2,\"RealBeginTime\":\"\\/Date(1720089000000)\\/\",\"RealEndTime\":\"\\/Date(1720096200000)\\/\",\"RealHours\":2,\"OverTimeEffect\":null,\"CompleteDsr\":\"排查6.28号客户实车反馈的bug\",\"TaskBillID\":\"2404444\",\"TaskDescription\":null,\"TaskClass\":null,\"OverTimeType\":3,\"IsMeal\":0,\"MealClass\":\"不订餐\",\"flag\":null,\"Status\":1,\"CheckManID\":null,\"CheckTime\":null,\"CreateManID\":null,\"CreateTime\":null,\"ModifyManID\":null,\"ModifyTime\":null,\"DeptName\":\"研发中心.产品研发一部\",\"EmployeeName\":\"郑安峰\",\"OverTimeTypeName\":\"领贡献补贴\",\"career_type\":0,\"Mobile\":null,\"Duty\":null,\"PerformanceTime\":0,\"OverTimeEffectName\":null,\"MessageID\":0,\"IsBack\":0,\"NextStepID\":0,\"FlowID\":0,\"NowStepID\":0,\"TopicID\":864711,\"FormSearchUrl\":\"/WorkOvertime/ShowOverTimeBillDetail\",\"CheckTimeStr\":null,\"DelApplyDate\":null,\"DelApplyBeginTime\":null,\"DelApplyEndTime\":null,\"DelRealDate\":null,\"DelRealBeginTime\":null,\"DelRealEndTime\":null,\"TimeValue\":\"2024-07-04 18:30 至 20:30\",\"BlnEdiOverTimeType\":0,\"OverTimeTypeView\":null,\"recordInfo\":null,\"recordChartInfo\":null},{\"BillID\":697023,\"BillCode\":\"24697012\",\"BillDate\":null,"
"\"EmployeeID\":2886,\"DeptID\":80,\"Reason\":\"排查天行健无心跳自锁漏报的问题\",\"ApplyBeginTime\":\"\\/Date(1720051200000)\\/\",\"ApplyEndTime\":\"\\/Date(1720744200000)\\/\",\"ApplyHours\":0.5,\"RealBeginTime\":\"\\/Date(1720051200000)\\/\",\"RealEndTime\":\"\\/Date(1720053000000)\\/\",\"RealHours\":0.5,\"OverTimeEffect\":null,\"CompleteDsr\":\"已完成排查，并修改\",\"TaskBillID\":\"2404444\",\"TaskDescription\":null,\"TaskClass\":null,\"OverTimeType\":3,\"IsMeal\":0,\"MealClass\":\"不订餐\",\"flag\":null,\"Status\":1,\"CheckManID\":null,\"CheckTime\":null,\"CreateManID\":null,\"CreateTime\":null,\"ModifyManID\":null,\"ModifyTime\":null,\"DeptName\":\"研发中心.产品研发一部\",\"EmployeeName\":\"郑安峰\",\"OverTimeTypeName\":\"领贡献补贴\",\"career_type\":0,\"Mobile\":null,\"Duty\":null,\"PerformanceTime\":0,\"OverTimeEffectName\":null,\"MessageID\":0,\"IsBack\":0,\"NextStepID\":0,\"FlowID\":0,\"NowStepID\":0,\"TopicID\":864710,\"FormSearchUrl\":\"/WorkOvertime/ShowOverTimeBillDetail\",\"CheckTimeStr\":null,\"DelApplyDate\":null,\"DelApplyBeginTime\":null,\"DelApplyEndTime\":null,\"DelRealDate\":null,\"DelRealBeginTime\":null,\"DelRealEndTime\":null,\"TimeValue\":\"2024-07-04 08:00 至 08:30\",\"BlnEdiOverTimeType\":0,\"OverTimeTypeView\":null,\"recordInfo\":null,\"recordChartInfo\":null},{\"BillID\":695341,\"BillCode\":\"24695330\",\"BillDate\":null,\"EmployeeID\":2886,\"DeptID\":80,\"Reason\":\"scania dv测试程序can丢帧排查\",\"ApplyBeginTime\":\"\\/Date(1719916200000)\\/\",\"ApplyEndTime\":\"\\/Date(1720787400000)\\/\",\"ApplyHours\":2,"
"\"RealBeginTime\":\"\\/Date(1719916200000)\\/\",\"RealEndTime\":\"\\/Date(1719923400000)\\/\",\"RealHours\":2,\"OverTimeEffect\":null,\"CompleteDsr\":\"未确定具体问题，添加日志，继续挂机排查\\r\\n\",\"TaskBillID\":\"2404444\",\"TaskDescription\":null,\"TaskClass\":null,\"OverTimeType\":3,\"IsMeal\":0,\"MealClass\":\"不订餐\",\"flag\":null,\"Status\":1,\"CheckManID\":null,\"CheckTime\":null,\"CreateManID\":null,\"CreateTime\":null,\"ModifyManID\":null,\"ModifyTime\":null,\"DeptName\":\"研发中心.产品研发一部\",\"EmployeeName\":\"郑安峰\",\"OverTimeTypeName\":\"领贡献补贴\",\"career_type\":0,\"Mobile\":null,\"Duty\":null,\"PerformanceTime\":0,\"OverTimeEffectName\":null,\"MessageID\":0,\"IsBack\":0,\"NextStepID\":0,\"FlowID\":0,\"NowStepID\":0,\"TopicID\":862802,\"FormSearchUrl\":\"/WorkOvertime/ShowOverTimeBillDetail\",\"CheckTimeStr\":null,\"DelApplyDate\":null,\"DelApplyBeginTime\":null,\"DelApplyEndTime\":null,\"DelRealDate\":null,\"DelRealBeginTime\":null,\"DelRealEndTime\":null,\"TimeValue\":\"2024-07-02 18:30 至 20:30\",\"BlnEdiOverTimeType\":0,\"OverTimeTypeView\":null,\"recordInfo\":null,\"recordChartInfo\":null},{\"BillID\":695015,\"BillCode\":\"24695004\",\"BillDate\":null,\"EmployeeID\":2886,\"DeptID\":80,\"Reason\":\"天行健打测试包\",\"ApplyBeginTime\":\"\\/Date(1719878400000)\\/\",\"ApplyEndTime\":\"\\/Date(1720744200000)\\/\",\"ApplyHours\":0.5,\"RealBeginTime\":\"\\/Date(1719878400000)\\/\",\"RealEndTime\":\"\\/Date(1719880200000)\\/\",\"RealHours\":0.5,\"OverTimeEffect\":null,\"CompleteDsr\":\"完成天行健打测试包，并提供给客户，待验证\","
"\"TaskBillID\":\"2404444\",\"TaskDescription\":null,\"TaskClass\":null,\"OverTimeType\":3,\"IsMeal\":0,\"MealClass\":\"不订餐\",\"flag\":null,\"Status\":1,\"CheckManID\":null,\"CheckTime\":null,\"CreateManID\":null,\"CreateTime\":null,\"ModifyManID\":null,\"ModifyTime\":null,\"DeptName\":\"研发中心.产品研发一部\",\"EmployeeName\":\"郑安峰\",\"OverTimeTypeName\":\"领贡献补贴\",\"career_type\":0,\"Mobile\":null,\"Duty\":null,\"PerformanceTime\":0,\"OverTimeEffectName\":null,\"MessageID\":0,\"IsBack\":0,\"NextStepID\":0,\"FlowID\":0,\"NowStepID\":0,\"TopicID\":862378,\"FormSearchUrl\":\"/WorkOvertime/ShowOverTimeBillDetail\",\"CheckTimeStr\":null,\"DelApplyDate\":null,\"DelApplyBeginTime\":null,\"DelApplyEndTime\":null,\"DelRealDate\":null,\"DelRealBeginTime\":null,\"DelRealEndTime\":null,\"TimeValue\":\"2024-07-02 08:00 至 08:30\",\"BlnEdiOverTimeType\":0,\"OverTimeTypeView\":null,\"recordInfo\":null,\"recordChartInfo\":null},{\"BillID\":694861,\"BillCode\":\"24694850\",\"BillDate\":null,\"EmployeeID\":2886,\"DeptID\":80,\"Reason\":\"排查天行健枚举没有上报的原因\",\"ApplyBeginTime\":\"\\/Date(1719829800000)\\/\",\"ApplyEndTime\":\"\\/Date(1720787400000)\\/\",\"ApplyHours\":2,\"RealBeginTime\":\"\\/Date(1719829800000)\\/\",\"RealEndTime\":\"\\/Date(1719837000000)\\/\",\"RealHours\":2,\"OverTimeEffect\":null,\"CompleteDsr\":\"完成排查，已按客户新的要求修改，待测试验证\",\"TaskBillID\":\"2404444\",\"TaskDescription\":null,\"TaskClass\":null,\"OverTimeType\":3,\"IsMeal\":0,\"MealClass\":\"不订餐\",\"flag\":null,\"Status\":1,\"CheckManID\":null,\"CheckTime\":null,"
"\"CreateManID\":null,\"CreateTime\":null,\"ModifyManID\":null,\"ModifyTime\":null,\"DeptName\":\"研发中心.产品研发一部\",\"EmployeeName\":\"郑安峰\",\"OverTimeTypeName\":\"领贡献补贴\",\"career_type\":0,\"Mobile\":null,\"Duty\":null,\"PerformanceTime\":0,\"OverTimeEffectName\":null,\"MessageID\":0,\"IsBack\":0,\"NextStepID\":0,\"FlowID\":0,\"NowStepID\":0,\"TopicID\":862218,\"FormSearchUrl\":\"/WorkOvertime/ShowOverTimeBillDetail\",\"CheckTimeStr\":null,\"DelApplyDate\":null,\"DelApplyBeginTime\":null,\"DelApplyEndTime\":null,\"DelRealDate\":null,\"DelRealBeginTime\":null,\"DelRealEndTime\":null,\"TimeValue\":\"2024-07-01 18:30 至 20:30\",\"BlnEdiOverTimeType\":0,\"OverTimeTypeView\":null,\"recordInfo\":null,\"recordChartInfo\":null},{\"BillID\":694347,\"BillCode\":\"24694336\",\"BillDate\":null,\"EmployeeID\":2886,\"DeptID\":80,\"Reason\":\"v+文档撰写\",\"ApplyBeginTime\":\"\\/Date(1719792000000)\\/\",\"ApplyEndTime\":\"\\/Date(1720744200000)\\/\",\"ApplyHours\":0.5,\"RealBeginTime\":\"\\/Date(1719792000000)\\/\",\"RealEndTime\":\"\\/Date(1719793800000)\\/\",\"RealHours\":0.5,\"OverTimeEffect\":null,\"CompleteDsr\":\"完成函数YX_ALG_InitDrv的详细设计撰写\",\"TaskBillID\":\"2404444\",\"TaskDescription\":null,\"TaskClass\":null,\"OverTimeType\":3,\"IsMeal\":0,\"MealClass\":\"不订餐\",\"flag\":null,\"Status\":1,\"CheckManID\":null,\"CheckTime\":null,\"CreateManID\":null,\"CreateTime\":null,\"ModifyManID\":null,\"ModifyTime\":null,\"DeptName\":\"研发中心.产品研发一部\",\"EmployeeName\":\"郑安峰\",\"OverTimeTypeName\":\"领贡献补贴\",\"career_type\":0,\"Mobile\":null,"
"\"Duty\":null,\"PerformanceTime\":0,\"OverTimeEffectName\":null,\"MessageID\":0,\"IsBack\":0,\"NextStepID\":0,\"FlowID\":0,\"NowStepID\":0,\"TopicID\":861559,\"FormSearchUrl\":\"/WorkOvertime/ShowOverTimeBillDetail\",\"CheckTimeStr\":null,\"DelApplyDate\":null,\"DelApplyBeginTime\":null,\"DelApplyEndTime\":null,\"DelRealDate\":null,\"DelRealBeginTime\":null,\"DelRealEndTime\":null,\"TimeValue\":\"2024-07-01 08:00 至 08:30\",\"BlnEdiOverTimeType\":0,\"OverTimeTypeView\":null,\"recordInfo\":null,\"recordChartInfo\":null},{\"BillID\":694270,\"BillCode\":\"24694259\",\"BillDate\":null,\"EmployeeID\":2886,\"DeptID\":80,\"Reason\":\"撰写戴姆勒V+文档\",\"ApplyBeginTime\":\"\\/Date(1719709200000)\\/\",\"ApplyEndTime\":\"\\/Date(1720778400000)\\/\",\"ApplyHours\":7.5,\"RealBeginTime\":\"\\/Date(1719709200000)\\/\",\"RealEndTime\":\"\\/Date(1719750600000)\\/\",\"RealHours\":9.5,\"OverTimeEffect\":null,\"CompleteDsr\":\"撰写戴姆勒软件设计说明书，完成一部分待后续继续添加详细设计\",\"TaskBillID\":\"2404444\",\"TaskDescription\":null,\"TaskClass\":null,\"OverTimeType\":3,\"IsMeal\":0,\"MealClass\":\"不订餐\",\"flag\":null,\"Status\":1,\"CheckManID\":null,\"CheckTime\":null,\"CreateManID\":null,\"CreateTime\":null,\"ModifyManID\":null,\"ModifyTime\":null,\"DeptName\":\"研发中心.产品研发一部\",\"EmployeeName\":\"郑安峰\",\"OverTimeTypeName\":\"领贡献补贴\",\"career_type\":0,\"Mobile\":null,\"Duty\":null,\"PerformanceTime\":0,\"OverTimeEffectName\":null,\"MessageID\":0,\"IsBack\":0,\"NextStepID\":0,\"FlowID\":0,\"NowStepID\":0,\"TopicID\":861478,"
"\"FormSearchUrl\":\"/WorkOvertime/ShowOverTimeBillDetail\",\"CheckTimeStr\":null,\"DelApplyDate\":null,\"DelApplyBeginTime\":null,\"DelApplyEndTime\":null,\"DelRealDate\":null,\"DelRealBeginTime\":null,\"DelRealEndTime\":null,\"TimeValue\":\"2024-06-30 09:00 至 20:30\",\"BlnEdiOverTimeType\":0,\"OverTimeTypeView\":null,\"recordInfo\":null,\"recordChartInfo\":null},{\"BillID\":693502,\"BillCode\":\"24693491\",\"BillDate\":null,\"EmployeeID\":2886,\"DeptID\":80,\"Reason\":\"跟踪金百信RA的三台设备上线情况\",\"ApplyBeginTime\":\"\\/Date(1719532800000)\\/\",\"ApplyEndTime\":\"\\/Date(1720744200000)\\/\",\"ApplyHours\":0.5,\"RealBeginTime\":\"\\/Date(1719532800000)\\/\",\"RealEndTime\":\"\\/Date(1719534600000)\\/\",\"RealHours\":0.5,\"OverTimeEffect\":null,\"CompleteDsr\":\"三辆车多不在线，无法提前日志\",\"TaskBillID\":\"2404444\",\"TaskDescription\":null,\"TaskClass\":null,\"OverTimeType\":3,\"IsMeal\":0,\"MealClass\":\"不订餐\",\"flag\":null,\"Status\":1,\"CheckManID\":null,\"CheckTime\":null,\"CreateManID\":null,\"CreateTime\":null,\"ModifyManID\":null,\"ModifyTime\":null,\"DeptName\":\"研发中心.产品研发一部\",\"EmployeeName\":\"郑安峰\",\"OverTimeTypeName\":\"领贡献补贴\",\"career_type\":0,\"Mobile\":null,\"Duty\":null,\"PerformanceTime\":0,\"OverTimeEffectName\":null,\"MessageID\":0,\"IsBack\":0,\"NextStepID\":0,\"FlowID\":0,\"NowStepID\":0,\"TopicID\":860570,\"FormSearchUrl\":\"/WorkOvertime/ShowOverTimeBillDetail\",\"CheckTimeStr\":null,\"DelApplyDate\":null,\"DelApplyBeginTime\":null,\"DelApplyEndTime\":null,\"DelRealDate\":null,\"DelRealBeginTime\":null,"
"\"DelRealEndTime\":null,\"TimeValue\":\"2024-06-28 08:00 至 08:30\",\"BlnEdiOverTimeType\":0,\"OverTimeTypeView\":null,\"recordInfo\":null,\"recordChartInfo\":null},{\"BillID\":693268,\"BillCode\":\"24693257\",\"BillDate\":null,\"EmployeeID\":2886,\"DeptID\":80,\"Reason\":\"0x17人脸识别失败报警\",\"ApplyBeginTime\":\"\\/Date(1719484200000)\\/\",\"ApplyEndTime\":\"\\/Date(1720787400000)\\/\",\"ApplyHours\":2,\"RealBeginTime\":\"\\/Date(1719484200000)\\/\",\"RealEndTime\":\"\\/Date(1719491400000)\\/\",\"RealHours\":2,\"OverTimeEffect\":null,\"CompleteDsr\":\"完成添加，待验证\",\"TaskBillID\":\"2404444\",\"TaskDescription\":null,\"TaskClass\":null,\"OverTimeType\":3,\"IsMeal\":0,\"MealClass\":\"不订餐\",\"flag\":null,\"Status\":1,\"CheckManID\":null,\"CheckTime\":null,\"CreateManID\":null,\"CreateTime\":null,\"ModifyManID\":null,\"ModifyTime\":null,\"DeptName\":\"研发中心.产品研发一部\",\"EmployeeName\":\"郑安峰\",\"OverTimeTypeName\":\"领贡献补贴\",\"career_type\":0,\"Mobile\":null,\"Duty\":null,\"PerformanceTime\":0,\"OverTimeEffectName\":null,\"MessageID\":0,\"IsBack\":0,\"NextStepID\":0,\"FlowID\":0,\"NowStepID\":0,\"TopicID\":860327,\"FormSearchUrl\":\"/WorkOvertime/ShowOverTimeBillDetail\",\"CheckTimeStr\":null,\"DelApplyDate\":null,\"DelApplyBeginTime\":null,\"DelApplyEndTime\":null,\"DelRealDate\":null,\"DelRealBeginTime\":null,\"DelRealEndTime\":null,\"TimeValue\":\"2024-06-27 18:30 至 20:30\",\"BlnEdiOverTimeType\":0,\"OverTimeTypeView\":null,\"recordInfo\":null,\"recordChartInfo\":null}]}";
#endif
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
        QList<QString> dayHours = m_dayHours.keys();
        for (int i = 0; i < dayHours.size(); ++i) {
            QString date = dayHours.at(i);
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
            double contHoursDay = 0.0;  // 贡献时长(单天)
            double overtimePay = 0.0;   // 加班费(单天)
            QList<QString> contrInfo = m_contrInfo.keys();
            if (!contrInfo.contains(date)) {
                strTimeValue.append("-");
                strContHours.append("0");
                strOverTimeTypeName.append("-");
                strStatus.append("-");
                strOvertimePay.append("0");
                strSubsidy = QString::number(lunchSubsidy, 'g', 2);
            } else {
                QList<contributionInfo> infos = m_contrInfo.values(date);
                for (int n = 0; n < infos.size(); ++n) {
                    contributionInfo info = (contributionInfo)infos.at(n);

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
                        
                        workhours = info.realHours;
                    } else if (0 != m_holidayType) {
                        workhours = info.realHours;
                    } else {
                        workhours += info.realHours;
                    }

                    /* 审批中 && 审批通过 && 领贡献补贴 && 节假类型有效 */
                    if (info.status <= 1 && m_holidayType >= 0 && m_holidayType <= 2) {
                        if (!info.overTimeTypeName.contains("补休")) {
                            double cost = m_contributionBase / CONTRIBUTION_DAYS 
                                            / 8 * multiple * info.realHours;
                            overtimePay += cost;
                            overtimePayTotal += cost;      // 总加班费
                            contHoursTotal += info.realHours;     // 贡献时长
                            if (contHoursTotal < 36) {
                                contBonusTotal += cost;
                            } else {
                                otherBonusTotal += cost;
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
                    contHoursDay       += info.realHours;
                    
                    strContHours        = QString::number(contHoursDay, 'g', 2);
                    strOvertimePay      = QString::number(overtimePay, 'g', 4);
                    strSubsidy          = QString::number(lunchSubsidy + dinnerSubsidy, 'g', 2);
                    if (0 == n) {
                        strTimeValue.append(info.timeValue);
                        strOverTimeTypeName.append(info.overTimeTypeName);
                    } else {
                        int index = info.timeValue.indexOf(" ");
                        strTimeValue.append(";" + info.timeValue.mid(index));
                        if (!strOverTimeTypeName.endsWith(info.overTimeTypeName))
                            strOverTimeTypeName.append("|" + info.overTimeTypeName);
                    }

                    qDebug() << QTime::currentTime() << "date" << date << "workhours" << workhours 
                             << "timeValue" << info.timeValue << "realHours" << info.realHours
                             << "status" << info.status;
                }
            }

            lunchSubsidyTotal += lunchSubsidy;      // 午餐总补贴
            dinnerSubsidyTotal += dinnerSubsidy;    // 晚餐总补贴
            otherBonusTotal += lunchSubsidy + dinnerSubsidy;

            QString timeValue = strTimeValue;
            if (strTimeValue.contains(";")) { // 单天多个贡献用省略号 在提醒中体现
                timeValue = strTimeValue.split(";").first() + " ...";
            }
            QTableWidgetItem *deptNameItem = new QTableWidgetItem(deptName);
            QTableWidgetItem *employeeNameItem = new QTableWidgetItem(employeeName);
            QTableWidgetItem *dateItem = new QTableWidgetItem(date);
            QTableWidgetItem *workhoursItem = new QTableWidgetItem(QString::number(workhours, 'g', 3));
            QTableWidgetItem *holidayTypeItem = new QTableWidgetItem(strHolidayType);
            QTableWidgetItem *timeValueItem = new QTableWidgetItem(timeValue);
            QTableWidgetItem *applyHoursItem = new QTableWidgetItem(strContHours);
            QTableWidgetItem *overTimeTypeNameItem = new QTableWidgetItem(strOverTimeTypeName);
            QTableWidgetItem *statusItem = new QTableWidgetItem(strStatus);
            QTableWidgetItem *overtimePayItem = new QTableWidgetItem(strOvertimePay);
            QTableWidgetItem *subsidyItem = new QTableWidgetItem(strSubsidy);
            timeValueItem->setToolTip(strTimeValue);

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
        tblWidget->setRowCount(model->rowCount() + 6);
        for (int col = 5; (5 == col); index += 1) {
            QString strRealHoursTotal = QString::number(realHoursTotal, 'g', 6);
            QString strContHoursTotal = QString::number(contHoursTotal, 'g', 6);
            tblWidget->setItem(index, col++, new QTableWidgetItem("总计/贡献(时)"));
            tblWidget->setItem(index, col++, new QTableWidgetItem(strRealHoursTotal));
            tblWidget->setItem(index, col++, new QTableWidgetItem(strContHoursTotal));
        }
        for (int col = 5; (5 == col); index += 1) {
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
            //maxTimeOff = qRound(maxTimeOff * 2) / 2.0;  // 四舍五入到0.5
            QString strMaxTimeOff = QString::number(maxTimeOff, 'g', 6);
            tblWidget->setItem(index, col++, new QTableWidgetItem("可调休(时)/系数"));
            tblWidget->setItem(index, col++, new QTableWidgetItem(strMaxTimeOff));
            tblWidget->setItem(index, col++, new QTableWidgetItem(strFactor));
        }

        index -= 2;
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

        index -= 1;
        for (int col = 5; (5 == col); index += 1) {
            double hoursNeed = 0.0;
            double hoursOff = ui->hoursOffLineEdit->text().toDouble(nullptr);
            if (hoursOff <= 0.8) { // [0-16 5%] 16 * 0.05 = 0.8
                hoursNeed = hoursOff / 0.05;
            } else if (hoursOff <= 2.4) { // (16-24 10%] 24 * 0.1 = 2.4
                hoursNeed = (hoursOff / 0.1);
                if (hoursNeed <= 16) hoursNeed = 16.5;
            } else if (hoursOff <= 5.4) { // (24-36 15%] 36 * 0.15 = 5.4
                hoursNeed = (hoursOff / 0.15);
                if (hoursNeed <= 24) hoursNeed = 24.5;
            } else { // (36-N 20%] N * 0.2
                hoursNeed = hoursOff / 0.2;
                if (hoursNeed <= 36) hoursNeed = 36.5;
            }

            // 小数点前5位有值 就转成 X.5 小时
            hoursNeed = ((int)(hoursNeed * 10000) % 10000)? ((int)hoursNeed + 0.5) : hoursNeed;

            double hoursStill = hoursNeed - realHoursTotal;
            if (hoursStill < 0.0) hoursStill = 0.0;
            qDebug() << "hoursOff" << hoursOff << "hoursNeed" << hoursNeed;

            QString strHoursOff = QString::number(hoursOff);
            QString strHoursNeed = QString::number(hoursNeed, 'g', 6);
            QString strHoursStill = QString::number(hoursStill, 'g', 6);
            tblWidget->setItem(index, col++, new QTableWidgetItem(tr("预存(%1H)：总需/还需(时)").arg(strHoursOff)));
            //tblWidget->setItem(index, col++, new QTableWidgetItem(strHoursOff));
            tblWidget->setItem(index, col++, new QTableWidgetItem(strHoursNeed));
            tblWidget->setItem(index, col++, new QTableWidgetItem(strHoursStill));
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
                if (startTime.time() <= QTime(8, 45, 59)) { // 15分钟内不算迟到 一个月有三次
                    startTime.setTime(QTime(8, 30, 0));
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
                if (hours > 8.0) hours = 8.0; /* 多余的小时在共享那边加 */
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
