# CetRemind 维护者指南

> 版本：V1.3.3 | 技术栈：Qt5.15.2 + C++11 | 平台：Windows

---

## 一、代码风格规范

### 1.1 命名规则

| 类型 | 风格 | 示例 |
|------|------|------|
| **类名** | 大驼峰(PascalCase) | `MainWindow`, `RemindItem` |
| **成员变量** | 小驼峰 + `m_` 前缀 | `m_eventTimer`, `m_settings` |
| **局部变量** | 小驼峰(camelCase) | `trigger`, `dateTime` |
| **函数/方法** | 小驼峰(camelCase) | `doEventTimeout()`, `appendToRemindList()` |
| **槽函数** | `on_<控件名>_<信号名>` | `on_addButton_clicked()` |
| **宏定义** | 全大写 + 下划线 | `ENABLE_DEBUG_TOFILE` |

### 1.2 缩进与格式

#### 缩进
- **风格**: 4 个空格(不使用 Tab)
- **示例**:
```cpp
void MainWindow::doEventTimeout()
{
    for (int i = 0; i < count; ++i) {
        if (condition) {
            doSomething();
        }
    }
}
```

#### 大括号
- **风格**: K&R 风格(函数、类定义单独一行,控制语句同行)

### 1.3 注释风格

```cpp
// 单行注释
int count = 0;  // 行尾注释

/*
 * 多行注释
 * 第二行
 */
```

---

## 二、版本控制工作流

### 2.1 分支策略

| 分支 | 说明 |
|------|------|
| **master** | 主分支,保持稳定,只接受来自 develop 的合并 |
| **develop** | 开发分支,日常开发在此进行 |
| **feature/<功能名>** | 功能分支,从 develop 创建,完成后合并回 develop |
| **bugfix/<问题描述>** | 修复分支,从 develop 创建,修复后合并回 develop |

### 2.2 Commit 消息格式

#### 格式规范
```
<类型>: <简短描述>

<详细描述(可选)>

<关联问题(可选)>
```

#### 类型标识

| 类型 | 说明 | 示例 |
|------|------|------|
| feat | 新功能 | `feat: 添加农历日期提醒功能` |
| fix | Bug 修复 | `fix: 修复定时器内存泄漏问题` |
| docs | 文档更新 | `docs: 更新 API 参考文档` |
| style | 代码格式调整 | `style: 统一缩进为 4 个空格` |
| refactor | 代码重构 | `refactor: 重构提醒列表管理逻辑` |
| test | 测试相关 | `test: 添加 RemindItem 单元测试` |
| chore | 构建/工具变更 | `chore: 升级 Qt 版本到 5.15.3` |

### 2.3 常用 Git 命令

#### 创建功能分支
```bash
git checkout develop
git pull origin develop
git checkout -b feature/lunar-reminder
```

#### 提交代码
```bash
git status
git add CetRemind/mainwindow.cpp CetRemind/mainwindow.h
git commit -m "feat: 添加农历日期提醒功能"
git push origin feature/lunar-reminder
```

#### 合并分支
```bash
git checkout develop
git merge --no-ff feature/lunar-reminder
git push origin develop
git branch -d feature/lunar-reminder
```

---

## 三、测试方法

### 3.1 功能测试清单

#### 提醒功能
- [ ] 添加每天提醒: 设置时间为 1 分钟后,验证是否触发
- [ ] 添加星期提醒: 设置为当前星期 + 1 分钟后,验证是否触发
- [ ] 添加日期提醒: 设置为今天 + 1 分钟后,验证是否触发
- [ ] URL 类型: 验证是否打开浏览器
- [ ] 提醒框类型: 验证"5分钟后提醒"是否生效
- [ ] 系统命令类型: 验证倒计时和命令执行

#### 编辑/删除
- [ ] 双击列表项查看详情
- [ ] 右键删除提醒
- [ ] 删除后 ID 重新编号

#### 配置持久化
- [ ] 添加提醒后重启,验证是否恢复
- [ ] 删除提醒后重启,验证是否删除成功

#### 系统托盘
- [ ] 最小化窗口,验证托盘图标
- [ ] 单击托盘图标,验证窗口恢复
- [ ] 右键托盘图标 → 退出

#### 贡献统计
- [ ] 登录成功
- [ ] 数据正确显示
- [ ] 导出 CSV 文件

---

## 四、调试技巧

### 4.1 使用 qDebug() 输出

#### 基本用法
```cpp
qDebug() << "变量值:" << value;
qDebug() << "日期:" << date << "时间:" << time;
```

#### 条件输出
```cpp
#ifdef QT_DEBUG
    qDebug() << "仅在 Debug 模式输出";
#endif
```

### 4.2 日志输出位置

#### 启用文件日志
- 设置 `ENABLE_DEBUG_TOFILE = 1`(mainwindow.cpp:22)
- 日志路径: `<exeDir>/Log/<yyyy-MM-dd>/CetRemind-AppRun.log`

#### 查看日志
```bash
# Windows
notepad Log\2026-06-23\CetRemind-AppRun.log

# 过滤关键信息
findstr "trigger" Log\2026-06-23\CetRemind-AppRun.log
```

### 4.3 Qt Creator 调试器

#### 设置断点
```
在代码行号左侧单击,或按 F9
```

#### 启动调试
```
快捷键: F5
或菜单: 调试 → 开始调试
```

---

## 五、发布流程

### 5.1 更新版本号

**version.h**:
```cpp
#define VER_MAJOR               1
#define VER_MINOR               3
#define VER_MICRO               4   // 小版本号 +1

#define IS_RELEASE_VERSION      1   // 正式版
#define PATCH_PACKET            "9201"  // 补丁包号（非正式版时生效）
#define RELEASE_DATE            "(CXYQK5152.CRMD140.G716)"  // 更新日期编码
```

### 5.2 更新 CHANGELOG

**CHANGELOG.md**:
```markdown
## [V1.3.4] - 2026-07-16

### 新增
- 更新为自主编译的 OpenSSL 1.1.1t 版本

### 修复
- 修复定时器内存泄漏问题

### 优化
- 优化配置文件读写性能
```

### 5.3 构建 Release 版本

```bash
mingw32-make distclean
qmake CONFIG+=release
mingw32-make

# 创建发布目录
mkdir CetRemind-Release
cd CetRemind-Release
copy ..\CetRemind\release\CetRemind.exe .
copy ..\CetRemind\libs\CetProductWizard.dll .
windeployqt --release --no-translations CetRemind.exe
```

### 5.4 测试发布版本

- [ ] 在干净的虚拟机上安装测试
- [ ] 验证所有核心功能
- [ ] 检查内存占用
- [ ] 长时间运行测试(24 小时)

### 5.5 打包安装包

```bash
"C:\Program Files (x86)\Inno Setup 6\ISCC.exe" CetRemind-Setup\CetRemind.iss
```

### 5.6 提交代码并打标签

```bash
git add CetRemind/version.h CHANGELOG.md
git commit -m "chore: 发布 V1.3.4 版本"
git push origin develop

git checkout master
git merge --no-ff develop
git push origin master

git tag -a V1.3.4 -m "Release V1.3.4"
git push origin V1.3.4
```

### 5.7 发布到分发平台

#### GitHub Releases
```
1. 访问 https://github.com/<用户名>/CetRemind/releases
2. 点击 "Draft a new release"
3. 选择标签: V1.3.4
4. 上传安装包
5. 点击 "Publish release"
```

---

## 六、常见修改场景

### 场景1: 增加新的提醒类型(按月提醒)

**1. reminditem.h**:
```cpp
enum Kind {
    KIND_EVERY_DAY = 0,
    KIND_WEEK,
    KIND_DATE,
    KIND_MONTH  // 新增
};
```

**2. reminditem.cpp**:
```cpp
// 添加新构造函数
RemindItem::RemindItem(QListWidget *view, Kind kind, Type type,
        const QString &name, const QString &remind, int dayOfMonth,
        const QTime &time) : QListWidgetItem(view)
{
    m_kind = kind;
    m_type = type;
    m_name = name;
    m_remind = remind;
    m_time = m_tmpTime = time;
    m_dayOfMonth = dayOfMonth;  // 新增成员变量
}
```

**3. mainwindow.cpp**:
```cpp
case RemindItem::KIND_MONTH: {
    trigger = (ctime.hour() == ttime.hour()
               && ctime.minute() == ttime.minute()
               && ctime.second() == ttime.second()
               && cdate.day() == ritem->dayOfMonth());
    break;
}
```

**4. mainwindow.ui**: 添加 RadioButton 和 SpinBox

---

### 场景2: 增加新的动作类型(发送邮件)

**1. reminditem.h**:
```cpp
enum Type {
    TYPE_URLPATH = 0,
    TYPE_REMINDBOX,
    TYPE_SYSTEMCMD,
    TYPE_EMAIL  // 新增
};
```

**2. mainwindow.cpp - doEventTimeout()**:
```cpp
case RemindItem::TYPE_EMAIL: {
    // 解析邮件地址和内容
    QStringList parts = ritem->remind().split("(");
    QString emailTo = parts[0];
    QString subject = parts.size() > 1 ? parts[1] : "提醒";

    // 使用 QDesktopServices 打开默认邮件客户端
    QString mailtoUrl = QString("mailto:%1?subject=%2")
                        .arg(emailTo).arg(subject);
    QDesktopServices::openUrl(QUrl(mailtoUrl));
    break;
}
```

**3. mainwindow.ui**: 添加 EmailRadioButton 和邮件地址输入框

---

### 场景3: 修改提醒触发精度(改为整分钟触发)

**mainwindow.cpp - on_addButton_clicked()**:
```cpp
// 原代码(精确到秒):
time.setHMS(time.hour(), time.minute(), QTime::currentTime().second(), 0);

// 修改为整分钟触发:
time.setHMS(time.hour(), time.minute(), 0, 0);
```

---

### 场景4: 修改系统命令倒计时时长

**mainwindow.cpp - doEventTimeout()**:
```cpp
// 原代码(30秒):
m_seconds = 30;

// 修改为60秒:
m_seconds = 60;
```

---

**文档生成日期**: 2026-07-16
**文档版本**: 1.1
**适用项目版本**: CetRemind V1.3.3

📄 文档转换 · 笔名 CetXiyuan
