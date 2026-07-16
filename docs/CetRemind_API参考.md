# CetRemind API参考

> 版本：V1.3.3 | 技术栈：Qt5.15.2 + C++11 | 平台：Windows

---

## 一、命名空间与全局函数

### 1.1 main.cpp 全局函数

#### setApplicationStartup
```cpp
static void setApplicationStartup(bool isAutoStart)
```
**用途**: 设置应用程序开机自启动(修改 Windows 注册表)。

**参数**:
- `isAutoStart`: true=设置自启动,false=取消自启动

**实现原理**:
- 读写注册表路径: `HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run`
- Key 名称为应用程序名称(`QApplication::applicationName()`)
- Value 为可执行文件完整路径(`QApplication::applicationFilePath()`)

#### customMessageHandler
```cpp
static void customMessageHandler(QtMsgType type,
    const QMessageLogContext &ctx, const QString &msg)
```
**用途**: 自定义 qDebug 输出处理器,将日志重定向到文件。

**参数**:
- `type`: 日志类型(Debug/Info/Warning/Critical/Fatal)
- `ctx`: 日志上下文(文件名、行号、函数名)
- `msg`: 日志消息内容

**输出格式**:
```
[(PID:1234)(12:34:56.789)(file.cpp:123)(functionName Debug) ] Log message
```

**输出路径**: `<exeDir>/Log/<yyyy-MM-dd>/CetRemind-AppRun.log`

---

## 二、核心类API

### 2.1 MainWindow

```cpp
class MainWindow : public QMainWindow
```

**职责**: 主窗口类,应用程序核心控制器

#### 公有方法

##### 构造函数
```cpp
MainWindow(QWidget *parent = nullptr)
```
**用途**: 初始化主窗口,设置 UI、定时器、托盘图标、读取配置文件。

##### 析构函数
```cpp
~MainWindow()
```

#### 保护方法

##### closeEvent
```cpp
void closeEvent(QCloseEvent *event)
```
**用途**: 窗口关闭事件,保存提醒列表和用户信息到配置文件。

#### 私有槽方法

##### doEventTimeout
```cpp
void doEventTimeout()
```
**用途**: 定时器回调(1秒),遍历提醒列表检查触发条件,执行对应动作。

##### on_addButton_clicked
```cpp
void on_addButton_clicked()
```
**用途**: 点击"添加"按钮,收集 UI 输入,弹出 RemindDialog 确认事件名称。

##### on_remindListWidget_itemDoubleClicked
```cpp
void on_remindListWidget_itemDoubleClicked(QListWidgetItem *item)
```
**用途**: 双击列表项,只读模式查看提醒详情。

##### on_remindListWidget_customContextMenuRequested
```cpp
void on_remindListWidget_customContextMenuRequested(const QPoint &pos)
```
**用途**: 右键列表项,弹出上下文菜单(删除、详情)。

##### trayIconActivated
```cpp
void trayIconActivated(QSystemTrayIcon::ActivationReason activationReason)
```
**用途**: 托盘图标被激活(单击),显示主窗口。

##### on_everyDayRadioButton_clicked
```cpp
void on_everyDayRadioButton_clicked(bool checked)
```
**用途**: 选择"每天"提醒类型，启用时间编辑，禁用日期和星期控件。

##### on_weekRadioButton_clicked
```cpp
void on_weekRadioButton_clicked(bool checked)
```
**用途**: 选择"星期"提醒类型，启用时间和星期控件，禁用日期控件。

##### on_dateRadioButton_clicked
```cpp
void on_dateRadioButton_clicked(bool checked)
```
**用途**: 选择"日期"提醒类型，启用时间和日期控件，禁用星期控件。

##### on_contributionButton_clicked
```cpp
void on_contributionButton_clicked()
```
**用途**: 点击"贡献统计"按钮，打开 ContributionDialog 对话框。

#### 私有方法

##### appendToRemindList
```cpp
void appendToRemindList(int id, RemindItem::Kind kind,
    RemindItem::Type type, const QString &name, const QString &remind,
    const QDate &date, int weekIndex, const QTime &time)
```
**用途**: 创建 RemindItem 并添加到列表,设置显示文本。

##### updateRemindList
```cpp
void updateRemindList()
```
**用途**: 更新列表所有项的显示文本(重新编号 ID)。

#### 私有成员

| 成员 | 类型 | 说明 |
|------|------|------|
| `ui` | `Ui::MainWindow *` | Qt Designer 生成的 UI 对象 |
| `m_remindDlg` | `RemindDialog *` | 提醒对话框实例 |
| `m_contributionDlg` | `ContributionDialog *` | 贡献统计对话框 |
| `m_eventTimer` | `QTimer *` | 1秒定时器 |
| `m_settings` | `QSettings *` | 配置文件对象 |
| `m_kind` | `RemindItem::Kind` | 当前选中的提醒类型 |
| `m_seconds` | `int` | 系统命令倒计时剩余秒数 |

---

### 2.2 RemindItem

```cpp
class RemindItem : public QListWidgetItem
```

**职责**: 提醒项数据模型

#### 枚举类型

##### Kind
```cpp
enum Kind {
    KIND_EVERY_DAY = 0,  // 每天提醒
    KIND_WEEK,           // 星期提醒
    KIND_DATE            // 日期提醒
};
```

##### Type
```cpp
enum Type {
    TYPE_URLPATH = 0,    // 打开URL路径
    TYPE_REMINDBOX,      // 弹出提醒框
    TYPE_SYSTEMCMD       // 执行系统命令
};
```

#### 公有方法

##### 构造函数
```cpp
explicit RemindItem(QListWidget *view, Kind kind, Type type,
    const QString &name, const QString &remind, const QTime &time)

RemindItem(QListWidget *view, Kind kind, Type type, const QString &name,
    const QString &remind, int weekIndex, const QTime &time)

RemindItem(QListWidget *view, Kind kind, Type type, const QString &name,
    const QString &remind, const QDate &date, const QTime &time)
```

##### 属性访问方法
```cpp
Kind kind()           // 获取提醒类型
Type type()           // 获取动作类型
QString name()        // 获取事件名称
QString remind()      // 获取提醒内容
QTime time()          // 获取原始触发时间
int weekIndex()       // 获取星期索引
QDate date()          // 获取触发日期
QTime tmpTime()       // 获取临时触发时间
void setTmpTime(const QTime &time)  // 设置临时触发时间
```

#### 私有成员

| 成员 | 类型 | 说明 |
|------|------|------|
| `m_kind` | `Kind` | 提醒类型(每天/星期/日期) |
| `m_type` | `Type` | 动作类型(URL/提醒框/命令) |
| `m_name` | `QString` | 事件名称 |
| `m_remind` | `QString` | 提醒内容(URL、文本、命令) |
| `m_time` | `QTime` | 原始触发时间(持久化用) |
| `m_weekIndex` | `int` | 星期索引（-1=不适用，有效值来自 weekComboBox.currentIndex()） |
| `m_date` | `QDate` | 触发日期(KIND_DATE时有效) |
| `m_tmpTime` | `QTime` | 临时触发时间(可被"5分钟后提醒"动态修改) |

---

### 2.3 RemindDialog

```cpp
class RemindDialog : public QDialog
```

**职责**: 提醒确认对话框

#### 公有方法

```cpp
explicit RemindDialog(QWidget *parent = nullptr)
~RemindDialog()
void setShowInfo(RemindItem::Kind kind, RemindItem::Type type,
    const QString &remind, const QDate &date, const QString &week,
    const QTime &time, const QString &name = QString())
QString name()
void setModeReadOnly(bool flag)
```

#### 私有槽方法

##### on_okButton_clicked
```cpp
void on_okButton_clicked()
```
**用途**: 点击"确定"按钮，校验事件名称非空后调用 `done(Accepted)` 关闭对话框。

---

### 2.4 ContributionDialog

```cpp
class ContributionDialog : public QDialog
```

**职责**: 贡献统计对话框

#### 公有方法

```cpp
explicit ContributionDialog(QWidget *parent = nullptr)
~ContributionDialog()
void getUserInfo(QString &username, QString &password)
void setUserInfo(const QString &username, const QString &password)
```

#### 私有槽方法

##### on_calculateButton_clicked
```cpp
void on_calculateButton_clicked()
```
**用途**: 点击"计算"按钮，发起登录和数据拉取流程。

##### on_baseLineEdit_textChanged
```cpp
void on_baseLineEdit_textChanged(const QString &arg1)
```
**用途**: 贡献基数输入框文本变化时更新 `m_contributionBase`。

##### on_exportButton_clicked
```cpp
void on_exportButton_clicked()
```
**用途**: 点击"导出"按钮，将统计数据导出到文件。

##### doReplyFinished
```cpp
void doReplyFinished(QNetworkReply *reply)
```
**用途**: 统一处理所有网络请求的响应，根据 URL 路由到对应的解析函数。

#### 私有方法

```cpp
void startRequest(const QString &method, const QString &url,
    const QString &contentType = QString(), const QByteArray &data = QByteArray(),
    const QByteArray &cookie = QByteArray())
```
**用途**: 封装 HTTP 请求发送逻辑，支持 GET/POST、自定义 Content-Type 和 Cookie。

```cpp
QDateTime date2QDateTime(const QString &date)
```
**用途**: 将字符串日期转换为 `QDateTime` 对象。

```cpp
void passportLoginAuth()          // POST 登录请求
void getMonthSignInfo()           // 请求打卡记录
void getWorkOvertimeDetailList()  // 请求加班申请
bool parseMonthSignInfoJSON(const QString &data)
bool parseWorkOvertimeDetailListJSON(const QString &data)
```

#### 私有成员

| 成员 | 类型 | 说明 |
|------|------|------|
| `m_settings` | `QSettings *const` | 配置文件对象，指向 `Configs/Contribution.ini`（独立于 MainWindow 的 Settings.ini） |
| `m_manager` | `QNetworkAccessManager *const` | 网络请求管理器（成员初始化列表赋值） |
| `m_cookie` | `QByteArray` | 登录后的 Cookie |
| `m_redirection` | `QUrl` | 登录重定向 URL |
| `m_holidayType` | `int` | 节假日类型(0=工作日,1=休息日,2=法定节假日) |
| `m_contributionBase` | `int` | 贡献基数(元),默认 2200 |
| `m_tipBox` | `QMessageBox` | 提示消息框 |
| `m_dayHours` | `QMap<QString, double>` | 每天工作时数(key=yyyyMMdd, value=小时) |
| `m_dayRecords` | `QMap<QString, QString>` | 每天打卡记录(key=yyyyMMdd, value=记录字符串) |
| `m_contrInfo` | `QMultiMap<QString, contributionInfo>` | 每天加班申请详情(key=yyyyMMdd) |

##### contributionInfo 结构体
```cpp
struct contributionInfo {
    QString timeValue;        // 贡献时间(如 "2024-07-12 08:00 至 08:30")
    double realHours;         // 实际加班时数
    QString overTimeTypeName; // 加班类型(补休/领贡献补贴)
    int status;               // 状态(0=审批中,1=审批通过,3=已撤销)
};
```

---

## 三、version.h 宏定义

### 3.1 版本号宏

| 宏 | 值 | 说明 |
|----|----|------|
| `VER_MAJOR` | 1 | 主版本号 |
| `VER_MINOR` | 3 | 次版本号 |
| `VER_MICRO` | 3 | 小版本号 |
| `IS_RELEASE_VERSION` | 1 | 是否为正式版（1=正式版, 0=补丁版） |
| `APP_VERSION` | "1.3.3" | 应用版本字符串（正式版不含补丁号） |
| `RELEASE_DATE` | "(CXYQK5152.CRMD130.G214)" | 发布日期标识 |
| `PATCH_PACKET` | "9201" | 补丁包号（月+日+序号，仅非正式版显示在版本号中） |

### 3.2 产品信息宏

| 宏 | 值 | 说明 |
|----|----|------|
| `APP_NAME` | "CetRemind" | 应用名称 |
| `COMPANY_NAME` | "CetXiyuan" | 公司名称 |
| `PRODUCT_NAME` | "CetRemind130" | 产品名称 |

---

**文档生成日期**: 2026-07-16
**文档版本**: 1.1
**适用项目版本**: CetRemind V1.3.3

📄 文档转换 · 笔名 CetXiyuan
