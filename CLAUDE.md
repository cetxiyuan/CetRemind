# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## 项目简介

CetRemind 是一个基于 **Qt5 + C++** 的 Windows 桌面定时提醒工具。支持三种提醒方式（每天/星期/指定日期），触发动作包括打开 URL、弹出提醒框、执行系统命令。附带打卡贡献统计功能（`ContributionDialog`）。

## 构建方式

项目同时提供 **qmake**（主用）和 **CMake** 两套构建文件，均位于 `CetRemind/` 目录。

**qmake（推荐，Qt Creator 直接打开 .pro）：**
```bash
cd CetRemind
qmake CetRemind.pro
mingw32-make
```

**CMake：**
```bash
cd CetRemind
cmake -B build -G "MinGW Makefiles" -DCMAKE_PREFIX_PATH=<Qt5安装路径>
cmake --build build
```

运行时依赖 `CetRemind/libs/CetProductWizard.dll`（已包含在仓库中），需与可执行文件同目录。

**打包安装包：** 使用 `CetRemind-Setup/CetRemind.iss`（Inno Setup 脚本），从 `CetRemind-Release/` 目录取文件，输出到 `CetRemind-Setup/Output/`。

## 架构概览

所有源文件平铺在 `CetRemind/` 目录下，无子目录分层。

### 核心模块

| 文件 | 职责 |
|------|------|
| `main.cpp` | 入口：防多实例（`QSharedMemory`）、设置开机自启（写注册表）、创建 `MainWindow` |
| `mainwindow.h/cpp` | 主窗口：持有提醒列表（`QListWidget`）、1秒定时器逐项检查触发、读写 `Settings.ini`、内嵌系统托盘 |
| `reminditem.h/cpp` | `QListWidgetItem` 子类，存储单条提醒的所有属性（Kind/Type/时间/日期/周索引）；`tmpTime` 用于「5分钟后提醒」延迟 |
| `reminddialog.h/cpp` | 新增提醒时的确认对话框（也用于只读查看），输入事件名称 |
| `contributiondialog.h/cpp` | 打卡贡献统计：通过 `QNetworkAccessManager` 登录内部系统、拉取加班/打卡数据、计算并导出 |
| `version.h` | 版本号宏定义（`VER_MAJOR/MINOR/MICRO`），修改版本只需改此文件 |

### 数据流

1. 启动时 `MainWindow` 从同目录的 `Settings.ini`（`[RemindEvent]` 组）按索引 `name0/kind0/type0/...` 顺序读取所有提醒，重建列表。
2. 每秒 `doEventTimeout()` 轮询列表：精确匹配时分秒（以及日期/星期），触发时按 Type 执行对应动作。`TYPE_SYSTEMCMD` 触发时有 30 秒倒计时确认框；`TYPE_REMINDBOX` 支持「5分钟后提醒」（修改 `tmpTime` 实现延迟）。
3. 关闭窗口（`closeEvent`）时将列表所有项写回 `Settings.ini`，超出当前列表数量的旧条目用空值覆盖以删除。
4. `ContributionDialog` 的用户名/密码保存在 `Settings.ini` 的 `[RemindUser]` 组，由 `MainWindow` 的 `closeEvent` 统一持久化。

### 关键细节

- **单实例**：通过 `QSharedMemory` 实现，已有实例运行时弹出警告直接退出。
- **日志**：`ENABLE_DEBUG_TOFILE=1` 时所有 `qDebug` 输出重定向到 `<exeDir>/Log/<日期>/CetRemind-AppRun.log`。
- **提醒时间精度**：新增提醒时 `time.setHMS(h, m, currentSecond, 0)`，即触发秒与添加时的当前秒对齐，不是整分钟触发。
- **系统命令格式**：`remind` 字段用 `(` 分隔命令和显示文本，格式为 `command args(显示文字`。

## 版本管理

版本号在 `version.h` 中维护，`IS_RELEASE_VERSION=1` 为正式版（`APP_VERSION` 不含补丁号），`=0` 为补丁版本（含 `PATCH_PACKET`）。发布时打 `V主.次.修` 格式的 git tag。

## 文件编码

`.gitattributes` 配置所有 `*.cpp`、`*.h`、`*.ui`、`*.txt`、`*.md` 使用 CRLF 换行，开发时保持一致。
