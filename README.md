# CetRemind

> Windows 桌面定时提醒工具，基于 Qt5 + C++ 开发

## 简介

CetRemind 是一款轻量级的 Windows 定时提醒工具，支持三种提醒周期（每天/每周/指定日期），触发后可执行打开网页、弹出提醒框、执行系统命令等操作。附带企业打卡贡献统计功能。

## 功能特性

- **三种提醒类型**：每天定时、指定星期、指定日期
- **三种触发动作**：打开 URL、弹出提醒框（支持"5分钟后提醒"）、执行系统命令（30秒倒计时确认）
- **系统托盘**：最小化到系统托盘后台运行，单击图标恢复窗口
- **开机自启**：自动写入注册表，随系统启动
- **单实例保护**：通过共享内存确保只有一个实例运行
- **贡献统计**：登录内部系统，拉取加班/打卡数据并导出报表
- **日志记录**：触发记录保存在 `Log/<日期>/` 目录

## 系统要求

- 操作系统：Windows 7 / 8 / 10 / 11（32位或64位）
- 运行库：已附带所有 Qt5 DLL，无需额外安装

## 安装使用

### 方式一：安装包（推荐）

1. 下载 `CetRemind-Setup-Release-VX.X.X.exe`
2. 双击安装，按向导完成安装
3. 程序自动随系统启动

### 方式二：绿色版

1. 解压 Release 包到任意目录
2. 确保 `CetProductWizard.dll` 与 `CetRemind.exe` 在同一目录
3. 双击 `CetRemind.exe` 运行

## 添加提醒

1. 在主界面选择提醒周期（每天/星期/日期）
2. 设置触发时间
3. 选择触发动作类型（页面/提醒框/命令）
4. 填写对应内容
5. 点击"添加"，输入事件名称后确认

**系统命令格式**：`命令 参数(显示文字`，例如 `shutdown /s /t 0(关机`

## 构建方式

**环境要求**：Qt 5.15.2 (MinGW 8.1.0, 32位)

```bash
# qmake 方式（推荐）
cd CetRemind
qmake CetRemind.pro
mingw32-make

# CMake 方式
cd CetRemind
cmake -B build -G "MinGW Makefiles" -DCMAKE_PREFIX_PATH=<Qt5安装路径>
cmake --build build
```

**打包安装包**：使用 Inno Setup 打开 `CetRemind-Setup/CetRemind.iss` 编译即可。

## 目录结构

```
CetRemind/
├── CetRemind/          # 源代码目录
├── CetRemind-Release/  # 发布文件（含所有依赖 DLL）
├── CetRemind-Setup/    # Inno Setup 打包脚本
└── CetRemind-Patch/    # 补丁包目录
```

## 版本历史

详见 [CHANGELOG.md](CHANGELOG.md)

## 许可证

Copyright 2008-2035 The CetXiyuan Ltd. All rights reserved.
