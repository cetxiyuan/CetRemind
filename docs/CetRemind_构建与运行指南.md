# CetRemind 构建与运行指南

> 版本：V1.3.3 | 适用平台：Windows 7/10/11 (32位/64位)

---

## 一、环境要求

### 1.1 必需软件

| 软件 | 版本要求 | 用途 |
|------|----------|------|
| Qt | 5.15.2 (MinGW 8.1.0, 32位) | 框架库 |
| 编译器 | MinGW 32-bit / MSVC 2019+ | 代码编译 |
| CMake | 3.16 或更高 | 构建工具(可选) |
| Git | 2.0 或更高 | 版本控制 |

### 1.2 Qt 模块依赖

```pro
QT += core gui widgets network
```

---

## 二、获取源代码

### 2.1 从 Git 仓库克隆

```bash
git clone <仓库地址>
cd CetRemind
```

### 2.2 目录结构

```
CetRemind/
├── CetRemind/                  # 源码目录
│   ├── *.cpp, *.h             # 源文件和头文件
│   ├── *.ui                   # Qt Designer 界面文件
│   ├── CetRemind.pro          # qmake 项目文件
│   ├── CMakeLists.txt         # CMake 项目文件
│   └── libs/
│       └── CetProductWizard.dll
├── CetRemind-Setup/           # 安装包脚本
└── docs/                      # 文档目录
```

---

## 三、依赖安装

### 3.1 Windows

#### 安装 Qt

**官方在线安装器**:
```bash
# 下载安装器
https://www.qt.io/download-qt-installer

# 运行安装器,选择以下组件:
- Qt 5.15.2
  - MinGW 8.1.0 32-bit
  - Qt Creator
```

#### 配置环境变量

```bash
set PATH=C:\Qt\5.15.2\mingw81_32\bin;%PATH%
set PATH=C:\Qt\Tools\mingw810_32\bin;%PATH%
```

#### 验证安装

```bash
qmake -v
# 输出: QMake version 3.1
#       Using Qt version 5.15.2
```

---

## 四、构建步骤

### 4.1 方式1: 使用 qmake (推荐)

#### 命令行构建

```bash
# 进入源代码目录
cd CetRemind/CetRemind

# 生成 Makefile
qmake CetRemind.pro

# 编译(Windows MinGW)
mingw32-make

# 编译输出
# CetRemind/release/CetRemind.exe
```

#### 清理构建产物

```bash
mingw32-make clean
mingw32-make distclean
```

### 4.2 方式2: 使用 Qt Creator

#### 打开项目

```
Qt Creator → 文件 → 打开文件或项目
选择: CetRemind/CetRemind/CetRemind.pro
```

#### 配置构建套件

```
Qt Creator → 工具 → 选项 → 构建和运行 → Kits
选择: Desktop Qt 5.15.2 MinGW 32-bit
```

#### 构建项目

```
快捷键: Ctrl+B
或菜单: 构建 → 构建项目 "CetRemind"
```

### 4.3 方式3: 使用 CMake

```bash
cd CetRemind/CetRemind
mkdir build
cd build

# 配置项目
cmake .. -G "MinGW Makefiles" -DCMAKE_PREFIX_PATH=C:/Qt/5.15.2/mingw81_32

# 编译
cmake --build .

# 指定构建类型
cmake --build . --config Release
```

---

## 五、运行方式

### 5.1 调试模式运行

#### Qt Creator 中运行

```
快捷键: Ctrl+R
或菜单: 调试 → 开始调试(F5)
```

#### 命令行运行

```bash
# Windows
cd CetRemind/debug
CetRemind.exe
```

### 5.2 发布模式运行

#### 部署依赖库(Windows)

```bash
# 创建发布目录
mkdir CetRemind-Release
cd CetRemind-Release

# 复制可执行文件
copy ..\CetRemind\release\CetRemind.exe .

# 复制第三方库
copy ..\CetRemind\libs\CetProductWizard.dll .

# 部署 Qt 依赖
windeployqt CetRemind.exe
```

#### 运行发布版本

```bash
cd CetRemind-Release
CetRemind.exe
```

---

## 六、打包安装包(Windows)

### 6.1 使用 Inno Setup

```bash
# 1. 安装 Inno Setup
https://jrsoftware.org/isdl.php

# 2. 准备发布文件
# 将 CetRemind-Release/ 目录中的所有文件复制到指定位置

# 3. 编译安装脚本
"C:\Program Files (x86)\Inno Setup 6\ISCC.exe" CetRemind-Setup\CetRemind.iss

# 4. 生成的安装包
# CetRemind-Setup\Output\CetRemind-Setup-Release-V1.3.3.exe
```

---

## 七、用户安装与使用

### 7.1 安装

1. 双击 `CetRemind-Setup-Release-V1.3.3.exe` 运行安装程序
2. 按向导提示完成安装
3. 安装完成后桌面会生成快捷方式

### 7.2 首次启动

- 双击桌面快捷方式启动
- 软件启动后会**自动注册开机自启动**
- 系统托盘会出现 ⭐ 图标

### 7.3 防多开

软件内置单实例保护，已有实例运行时再次启动会弹出警告并退出。

---

## 八、运行时文件

| 文件/目录 | 说明 |
|-----------|------|
| `CetRemind.exe` | 主程序 |
| `CetProductWizard.dll` | 自定义依赖库(必须同目录) |
| `libssl-1_1.dll` / `libcrypto-1_1.dll` | OpenSSL 1.1.1t 运行时（HTTPS 请求需要） |
| `Qt5Core/Gui/Widgets/Network.dll` | Qt 运行时 |
| `Settings.ini` | 运行时自动生成，存储提醒规则 |
| `Log/<yyyy-MM-dd>/CetRemind-AppRun.log` | 运行日志(`ENABLE_DEBUG_TOFILE=1`，当前默认开启) |
| `platforms/qwindows.dll` | Qt Windows 平台插件 |

---

## 九、常见问题

### 问题1: 找不到 Qt 库

**错误信息**:
```
Project ERROR: Unknown module(s) in QT: widgets network
```

**解决方法**:
```bash
# 方法1: 设置环境变量
set QTDIR=C:\Qt\5.15.2\mingw81_32
set PATH=%QTDIR%\bin;%PATH%

# 方法2: 使用完整路径的 qmake
C:\Qt\5.15.2\mingw81_32\bin\qmake CetRemind.pro
```

### 问题2: 编译错误 - 找不到 CetProductWizard.dll

**错误信息**:
```
cannot find -lCetProductWizard
```

**解决方法**:
```bash
# 确认 libs/ 目录存在并包含 DLL
ls CetRemind/libs/CetProductWizard.dll
```

### 问题3: 运行时缺少 DLL

**错误信息**:
```
无法启动此程序,因为计算机中丢失 Qt5Core.dll
```

**解决方法**:
```bash
# 方法1: 添加 Qt bin 目录到 PATH
set PATH=C:\Qt\5.15.2\mingw81_32\bin;%PATH%

# 方法2: 使用 windeployqt 部署依赖
windeployqt CetRemind.exe

# 方法3: 手动复制 DLL
copy C:\Qt\5.15.2\mingw81_32\bin\Qt5Core.dll .
copy C:\Qt\5.15.2\mingw81_32\bin\Qt5Gui.dll .
copy C:\Qt\5.15.2\mingw81_32\bin\Qt5Widgets.dll .
copy C:\Qt\5.15.2\mingw81_32\bin\Qt5Network.dll .
```

### 问题4: 单实例检测失败

**错误信息**:
```
CetRemind: The program already has an instance running!
```

**解决方法**:
```bash
# 方法1: 关闭已运行的实例
# 右键系统托盘图标 → 退出

# 方法2: 任务管理器强制结束
# Ctrl+Shift+Esc → 详细信息 → 结束 CetRemind.exe

# 方法3: 重启计算机
```

### 问题5: Settings.ini 配置文件损坏

**症状**: 启动后提醒列表为空

**解决方法**:
```bash
# 1. 备份现有配置
copy Settings.ini Settings.ini.bak

# 2. 手动修复或删除
del Settings.ini

# 3. 重启程序,重新添加提醒
```

---

**文档生成日期**: 2026-07-16
**文档版本**: 1.1
**适用项目版本**: CetRemind V1.3.3

📄 文档转换 · 笔名 CetXiyuan
