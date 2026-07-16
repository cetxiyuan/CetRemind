# CetRemind 架构设计

> 版本：V1.3.3 | 技术栈：Qt5.15.2 + C++11 + MinGW 32bit | 平台：Windows

---

## 一、项目概述

CetRemind 是一款运行于 Windows 系统托盘的桌面定时提醒工具，支持多条提醒规则的管理，可触发打开网页、弹出提醒框、执行系统命令三种动作。同时集成了企业内部打卡/加班贡献统计功能。

**核心特性：**

| 特性 | 说明 |
|------|------|
| 系统托盘驻留 | 关闭主窗口后应用继续在后台运行，托盘单击可恢复窗口 |
| 三种提醒类型 | 每天固定时刻 / 每周某天固定时刻 / 指定日期时刻 |
| 三种触发动作 | 打开 URL、弹出提醒框（支持延迟5分钟）、执行系统命令（30秒倒计时确认）|
| 数据本地持久化 | 所有提醒规则存储于 `Settings.ini`，重启自动恢复 |
| 单实例保护 | 利用共享内存防止重复启动 |
| 开机自启 | 写入 Windows 注册表 Run 键实现 |
| 贡献统计 | 通过 HTTP 接口拉取打卡/加班数据并计算导出 |

---

## 二、整体架构

```
┌─────────────────────────────────────────────────────┐
│                     CetRemind.exe                   │
│                                                     │
│  ┌──────────┐   1秒定时器    ┌──────────────────┐   │
│  │          │ ─────────────▶ │  doEventTimeout  │   │
│  │          │               │  轮询所有提醒项   │   │
│  │   Main   │               └────────┬─────────┘   │
│  │  Window  │                        │ 触发          │
│  │          │          ┌─────────────┼─────────────┐│
│  │          │          ▼             ▼             ▼ │
│  │          │      打开URL      弹出提醒框    执行命令 │
│  └────┬─────┘                                       │
│       │ 管理                                         │
│  ┌────▼──────────────────────────────────────────┐  │
│  │              RemindItem List                  │  │
│  │   [ID | 事件名 | Kind | Type | 时间 | remind]  │  │
│  └───────────────────────────────────────────────┘  │
│                                                     │
│  ┌──────────────┐        ┌────────────────────────┐ │
│  │ RemindDialog │        │  ContributionDialog    │ │
│  │  (新增/查看)  │        │  (打卡贡献统计 + HTTP) │ │
│  └──────────────┘        └────────────────────────┘ │
│                                                     │
│  ┌───────────────────────────────────────────────┐  │
│  │          Settings.ini (本地持久化)             │  │
│  │  [RemindEvent] name0/kind0/type0/time0/...    │  │
│  │  [RemindUser]  username / password            │  │
│  └───────────────────────────────────────────────┘  │
└─────────────────────────────────────────────────────┘
```

---

## 三、模块划分与职责

### 3.1 入口模块 — `main.cpp`

**职责：** 应用初始化与全局保护。

| 功能点 | 实现方式 |
|--------|----------|
| 高 DPI 适配 | `Qt::AA_EnableHighDpiScaling` + `PassThrough` 缩放策略 |
| 单实例保护 | `QSharedMemory` 绑定应用名，`attach()` 成功则已有实例在运行 |
| 开机自启 | 写入注册表 `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` |
| 全局样式 | `QStyleFactory` 取最后一个样式（Windows Vista 风格）|

---

### 3.2 主窗口模块 — `MainWindow`

**文件：** `mainwindow.h` / `mainwindow.cpp` / `mainwindow.ui`

**职责：** 应用核心控制器，负责提醒规则的增删、定时检测、配置持久化、托盘管理。

#### 关键成员

| 成员 | 类型 | 用途 |
|------|------|------|
| `m_eventTimer` | `QTimer*` | 1秒间隔，驱动提醒检测 |
| `m_settings` | `QSettings*` | 读写同目录 `Settings.ini` |
| `m_remindDlg` | `RemindDialog*` | 复用的新增/查看对话框 |
| `m_contributionDlg` | `ContributionDialog*` | 打卡统计对话框 |
| `m_kind` | `RemindItem::Kind` | 当前选中的提醒类型(每天/星期/日期) |
| `m_seconds` | `int` | 系统命令倒计时剩余秒数(用于倒计时显示) |

#### 核心流程

**新增提醒：**
```
用户填写表单 → on_addButton_clicked()
  → 读取 Kind/Type/时间/内容
  → time.setHMS(h, m, currentSecond, 0)  ← 触发秒与当前秒对齐
  → 弹出 RemindDialog 输入事件名
  → appendToRemindList() 添加到 QListWidget
```

**提醒触发（每秒执行）：**
```
doEventTimeout()
  → 遍历 remindListWidget 所有 RemindItem
  → 按 Kind 匹配：每天(时分秒) / 星期(时分秒+星期) / 日期(日期+时分秒)
  → 匹配成功 → 写入 recordListWidget 触发记录
  → 按 Type 分派：
      TYPE_URLPATH    → QDesktopServices::openUrl()
      TYPE_REMINDBOX  → QMessageBox + 「5分钟后提醒」→ setTmpTime(+300s)
      TYPE_SYSTEMCMD  → 30秒倒计时 QMessageBox → QProcess 执行命令
```

**配置持久化（关闭时触发）：**
```
closeEvent()
  → [RemindEvent] 按索引写入所有提醒项
  → 超出当前数量的旧索引用空值覆盖（实现删除）
  → [RemindUser] 写入 ContributionDialog 的账号密码
```

**日志重定向：**
- `ENABLE_DEBUG_TOFILE` 宏控制（当前代码默认为 `1`），`qInstallMessageHandler` 将所有 `qDebug/qWarning` 输出到：
  `<exeDir>/Log/<yyyy-MM-dd>/CetRemind-AppRun.log`

---

### 3.3 提醒数据模型 — `RemindItem`

**文件：** `reminditem.h` / `reminditem.cpp`

**职责：** `QListWidgetItem` 的子类，每个实例代表一条提醒规则，既作为 UI 列表项，又作为数据载体。

#### 枚举定义

```cpp
enum Kind {
    KIND_EVERY_DAY = 0,  // 每天提醒
    KIND_WEEK,           // 星期提醒
    KIND_DATE,           // 指定日期提醒
};

enum Type {
    TYPE_URLPATH = 0,    // 打开 URL
    TYPE_REMINDBOX,      // 弹出提醒框
    TYPE_SYSTEMCMD,      // 执行系统命令
};
```

#### 关键字段

| 字段 | 说明 |
|------|------|
| `m_time` | 原始设定时间（持久化用）|
| `m_tmpTime` | 实际触发时间（可被「5分钟后提醒」动态修改）|
| `m_weekIndex` | 星期索引（-1=不适用，有效值来自 weekComboBox 当前选中项）|
| `m_date` | 指定日期提醒用，非日期模式时为空 |
| `m_remind` | 触发内容（URL / 提醒文字 / 命令字符串）|

> **注意：** 系统命令的 `m_remind` 格式为 `命令字符串(显示文字`，以 `(` 为分隔符，前半部分是执行命令，后半部分显示在确认框按钮上。

---

### 3.4 提醒确认对话框 — `RemindDialog`

**文件：** `reminddialog.h` / `reminddialog.cpp` / `reminddialog.ui`

**职责：** 双模式对话框——新增提醒时要求用户输入事件名称（编辑模式），双击列表项时只读展示提醒详情（只读模式）。

| 模式 | 触发时机 | 关键差异 |
|------|----------|----------|
| 编辑模式 | 点击「添加」按钮 | 显示「确定」按钮，名称可输入 |
| 只读模式 | 双击列表项 / 右键「详情」 | 隐藏「确定」按钮，名称禁用 |

---

### 3.5 贡献统计模块 — `ContributionDialog`

**文件：** `contributiondialog.h` / `contributiondialog.cpp` / `contributiondialog.ui`

**职责：** 通过 HTTP 接口获取企业内部打卡和加班数据，计算贡献值并支持导出。

#### 网络请求流程

```
on_calculateButton_clicked()  ← 用户点击"计算"按钮
  ↓
passportLoginAuth()           ← 账号密码登录，获取 Cookie
  ↓ (Cookie)
getMonthSignInfo()            ← 拉取当月打卡记录
getWorkOvertimeDetailList()   ← 拉取加班明细列表
  ↓
doReplyFinished()             ← 统一处理所有网络响应
  → parseMonthSignInfoJSON()
  → parseWorkOvertimeDetailListJSON()
  ↓
计算每日工时 / 假期类型 / 贡献基数
  ↓
on_exportButton_clicked()     ← 用户点击"导出"，输出结果
```

#### 关键数据结构

| 字段 | 类型 | 说明 |
|------|------|------|
| `m_dayHours` | `QMap<QString, double>` | 每天实际工时（小时）|
| `m_dayRecords` | `QMap<QString, QString>` | 每天打卡记录文本 |
| `m_contrInfo` | `QMultiMap<QString, contributionInfo>` | 加班贡献明细（支持一天多条）|
| `m_cookie` | `QByteArray` | 登录后的会话 Cookie |

---

### 3.6 版本管理 — `version.h`

所有版本信息集中在此头文件，修改版本号只需改此文件。

```cpp
#define VER_MAJOR    1   // 主版本号
#define VER_MINOR    3   // 次版本号
#define VER_MICRO    3   // 修订号
#define PATCH_PACKET "9201"  // 补丁包号(月+日+序号)

// IS_RELEASE_VERSION = 1：正式版，APP_VERSION = "1.3.3"
// IS_RELEASE_VERSION = 0：补丁版，APP_VERSION = "1.3.3.9201"
```

**版本编码规则（`RELEASE_DATE`）：**
`(CXYQK5152.CRMD130.G214)` 含义：
- `CXYQK5152`：CetXiyuan Qt Kernel 5.15.2
- `CRMD130`：CetRemind 版本内部编号 130（对应 V1.3.0）
- `G214`：日期编码（G=2026年, 2=2月, 14经偏移=8日），代表 2026-02-08
  - 年份字母：A=2020, B=2021, C=2022, D=2023, E=2024, F=2025, G=2026...

> **注意**：`PATCH_PACKET` 补丁包号（月+日+当天序号）会频繁更新，非正式版时才体现在版本号字符串中。

---

## 四、目录结构

```
CetRemind/
├── CetRemind/                  # 源码目录
│   ├── main.cpp                # 程序入口
│   ├── mainwindow.h/cpp/ui     # 主窗口
│   ├── reminditem.h/cpp        # 提醒数据模型
│   ├── reminddialog.h/cpp/ui   # 提醒确认对话框
│   ├── contributiondialog.h/cpp/ui  # 打卡贡献统计
│   ├── version.h               # 版本号定义
│   ├── app.rc                  # Windows 资源文件（图标/版本信息）
│   ├── images.qrc              # Qt 资源文件
│   ├── images/                 # 图标资源
│   ├── libs/
│   │   └── CetProductWizard.dll  # 依赖的自定义库
│   ├── CetRemind.pro           # qmake 构建文件（主用）
│   └── CMakeLists.txt          # CMake 构建文件（备用）
├── CetRemind-Release/          # 发布目录（含所有运行时 DLL）
├── CetRemind-Setup/
│   ├── CetRemind.iss           # Inno Setup 打包脚本
│   └── Output/                 # 生成的安装包（不纳入 git）
├── CetRemind-Patch/            # 补丁包目录
├── docs/                       # 文档目录
├── CLAUDE.md                   # AI 协作指引
└── README.md                   # 项目简介
```

---

## 五、数据持久化格式

配置文件路径：`<exe所在目录>/Settings.ini`

```ini
[RemindEvent]
name0=每日站会
kind0=0          ; KIND_EVERY_DAY
type0=1          ; TYPE_REMINDBOX
time0=09:30:00
date0=
week0=-1
remind0=记得参加每日站会！

name1=周报提醒
kind1=1          ; KIND_WEEK
type1=1          ; TYPE_REMINDBOX
time1=17:00:00
week1=5          ; 周五
remind1=请提交本周周报

[RemindUser]
username=your_account
password=encrypted_or_plain
```

---

## 六、模块依赖关系

```
main.cpp
  └── MainWindow
        ├── RemindItem          (数据模型，继承 QListWidgetItem)
        ├── RemindDialog        (依赖 RemindItem 枚举)
        └── ContributionDialog  (独立，仅依赖 Qt Network)
```

**外部库依赖：**

- **Qt5 Core**: QObject, QString, QDate, QTime, QSettings, QTimer, QProcess
- **Qt5 Widgets**: QMainWindow, QDialog, QListWidget, QListWidgetItem, QMessageBox, QSystemTrayIcon, QMenu
- **Qt5 Network**: QNetworkAccessManager, QNetworkReply, QNetworkRequest
- **CetProductWizard.dll**: 由 CMakeLists.txt 的 `-lCetProductWizard` 链接（内部库，未开源）

---

## 七、设计决策与取舍

### 决策1: 使用 QSettings INI 格式存储配置,而非 SQLite 数据库

**理由:**
- 提醒数据量小(通常 <100 条),INI 格式读写性能足够
- 配置文件可直接文本编辑,用户可手动修复损坏数据
- 避免引入 SQLite 依赖,减小安装包体积

**权衡:** 数据量达到数千条时性能会下降,但对定时提醒场景不现实。

### 决策2: 提醒时间精确到秒,且与添加时的当前秒对齐

**实现:**
```cpp
time.setHMS(time.hour(), time.minute(), QTime::currentTime().second(), 0);
```

**理由:**
- 避免整分钟触发时多个提醒同时弹出
- 提供秒级精度,支持未来扩展
- 确保添加后至少 1 分钟内不会立即触发

### 决策3: 单实例检测使用 QSharedMemory

**理由:**
- Qt 原生跨平台方案
- 进程退出时自动释放,无需手动清理
- 避免文件锁残留问题

---

## 八、扩展点

1. **增加新的提醒类型(Type)**: 如 TYPE_EMAIL 发送邮件
2. **支持农历日期提醒**: 添加 KIND_LUNAR 枚举
3. **支持提醒音效**: 引入 Qt5 Multimedia 模块
4. **云同步配置文件**: 使用 QNetworkAccessManager 上传/下载
5. **多语言国际化**: 使用 Qt Linguist 工具

---

**文档生成日期**: 2026-07-16
**文档版本**: 1.1
**适用项目版本**: CetRemind V1.3.3

📄 文档转换 · 笔名 CetXiyuan
