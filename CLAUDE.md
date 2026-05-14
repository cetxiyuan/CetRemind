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

## HTML 文档要求

### 1. 样式统一
- **页面主体**：白色（`#ffffff`）或浅灰色背景（`#fafafa`），深色文字（`#1e2a3e` 或 `#3b3f46`），禁止深色或黑色背景。
- **代码块**：使用深色背景（推荐 `#1e1e1e`、`#282c34` 或 `#2d2d2d`），搭配语法高亮（关键字、字符串、注释、函数名等使用对比鲜明的亮色）。
- **表格、引用、列表**：保持浅色系，使用柔和的边框和底色（如 `#f6f8fa` 背景，`#e2e8f0` 边框）。
- 页面最大宽度 `1000px`，居中显示，移动端自适应；代码块支持横向滚动（`overflow-x: auto`）。

### 2. 语法高亮
- 必须支持至少以下语言：C、C++、Python、Bash、JavaScript、Markdown、JSON、YAML。
- 推荐使用 **highlight.js** 或 **Prism.js**，并加载对应语言插件。若使用纯 CSS 方案，需覆盖常见 token 类型。
- **重要**：highlight.js 的深色主题 CSS（如 `atom-one-dark`）会覆盖所有 `code` 元素的背景色，导致行内代码也变成深色背景。必须对行内代码加 `!important` 强制覆盖：
  ```css
  #doc-content code:not(pre code) {
    background: #f0f4f8 !important;
    color: #c7254e !important;
  }
  ```
- **重要**：highlight.js 无法识别的语言（如 `.pro`、`.iss` 等）不会着色，代码块文字会继承深色主题的暗色，在深色背景上看不清。必须为 `pre code` 设置默认浅色文字：
  ```css
  #doc-content pre code {
    color: #abb2bf;  /* 默认浅灰，hljs 着色后会覆盖此值 */
  }
  ```

### 3. 一键复制全文
- 每个 HTML 文档顶部或右上角有一个 **[Copy]** 按钮。
- 点击按钮复制**整个文档的正文纯文本**（不含按钮、页脚、YAML Frontmatter 等界面元素，但保留段落结构、列表符号、代码块内的缩进与换行）。
- 复制成功后显示短暂提示（如"✅ 已复制全文"），提示浮层需位于页面底部中央，2 秒后自动消失。

### 4. 代码块独立复制
- 每个 `<pre><code>` 代码块右上角增加一个小型"📋 复制"按钮。
- 点击仅复制该代码块内的文本内容，不影响其他内容。
- 如果无法为每个代码块生成独立按钮，则至少保证全文复制时代码块格式完整（不会丢失缩进或变成连续文本）。

### 5. 修复与优化
- 自动修复常见 Markdown 格式错误：
  - 标题 `#标题` → `# 标题`
  - 列表 `-条目` → `- 条目`
  - 代码块标记未闭合时补全
- 忽略 YAML Frontmatter（`--- ... ---` 块），不显示在正文中；但将其中的 `title` 字段值用于 HTML `<title>` 标签。
- 相对路径资源（如图片）需转换为有效路径，或将图片复制到输出目录并更新引用。
- 每页底部添加一行：`📄 文档转换 · 笔名 CetXiyuan`。

### 6. 输出格式与编码
- 使用 `UTF-8` 编码，文档类型为 `<!DOCTYPE html>`。
- **单个 `.md` 文件**：直接输出完整的 HTML 代码。
- **多个 `.md` 文件**：输出一个独立的 **Python 脚本**（依赖 `markdown` 和 `pygments` 或 `highlight.js`
的本地库），该脚本读取所有 `.md` 文件，按上述要求生成对应的 `.html` 文件。
- html文档统一保存到 `docs/html/` 目录下。
- 若 Markdown 中包含本地图片，脚本须将图片复制到 `docs/html/assets/` 并更新引用路径（保留相对目录结构）。
