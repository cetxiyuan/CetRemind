#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""CetRemind 文档确定性检查（doc_check）。

配合 CLAUDE.md「🔍 全量审核协议」使用：
    把"能机器查的"从人眼抽样里拿出来，机器永久堵死，避免"每轮复核都能找到新问题"。

用法：
    python docs/doc_check.py          # 从仓库根运行
    python doc_check.py               # 从 docs/ 运行

退出码：0 = 全部通过；1 = 存在机器可查的问题。
输出：✅ 通过 / ❌ 问题清单（文件:行号 + 现状 + 应为）。
"""

import sys
import io
import os
import re
import subprocess

try:
    sys.stdout.reconfigure(encoding='utf-8')
except Exception:
    sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding='utf-8')

# ---------------------------------------------------------------------------
# 路径定位
# ---------------------------------------------------------------------------
DOCS_DIR = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.dirname(DOCS_DIR)
SRC_DIR = os.path.join(REPO_ROOT, "CetRemind")
HTML_DIR = os.path.join(DOCS_DIR, "html")

# 4 份核心技术文档（与 generate_4docs_html.py 的 DOC_FILES 保持一致）
DOC_FILES = [
    "CetRemind_API参考.md",
    "CetRemind_架构设计.md",
    "CetRemind_构建与运行指南.md",
    "CetRemind_维护者指南.md",
]

problems = []   # (severity, dimension, location, message)
notes = []      # 参考项（需人判断，不计失败）

# 已接受例外：历史/说明性，明确不报（避免"每轮复审又冒新项"）
ACK_TAGS = {"v1.1.4"}                       # 旧 tag 已发布到 gitee/github，不改写共享引用
ACK_ECHO = {                                # (文件名, 版本) 说明性回显，非残留
    ("CetRemind_架构设计.md", "1.3.0"),      # CRMD130 内部编号说明
}


def add(dim, loc, msg, sev="🔴"):
    problems.append((sev, dim, loc, msg))


def note(dim, loc, msg):
    notes.append((dim, loc, msg))


def rel(path):
    try:
        return os.path.relpath(path, REPO_ROOT).replace("\\", "/")
    except Exception:
        return path


def read_text(path):
    """读文本：utf-8 → gbk 兜底（.iss 为 GBK/ANSI）。"""
    for enc in ("utf-8", "gbk", "latin-1"):
        try:
            with open(path, "r", encoding=enc) as f:
                return f.read()
        except (UnicodeDecodeError, LookupError):
            continue
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        return f.read()


def line_of(text, index):
    return text.count("\n", 0, index) + 1


# ---------------------------------------------------------------------------
# 基准版本：从 version.h 解析
# ---------------------------------------------------------------------------
def parse_version():
    vh = os.path.join(SRC_DIR, "version.h")
    if not os.path.isfile(vh):
        add("①版本一致", rel(vh), "找不到 version.h，无法确定基准版本")
        return None
    text = read_text(vh)

    def g(name):
        m = re.search(r"#define\s+%s\s+\(?\s*(\d+)" % name, text)
        return m.group(1) if m else None

    major, minor, micro = g("VER_MAJOR"), g("VER_MINOR"), g("VER_MICRO")
    if None in (major, minor, micro):
        add("①版本一致", rel(vh), "VER_MAJOR/MINOR/MICRO 宏解析失败")
        return None
    return "%s.%s.%s" % (major, minor, micro)


# ---------------------------------------------------------------------------
# ① 版本一致
# ---------------------------------------------------------------------------
def check_version(ver):
    if not ver:
        return
    major_minor = ".".join(ver.split(".")[:2])

    # .iss MyAppVersion
    iss = os.path.join(REPO_ROOT, "CetRemind-Setup", "CetRemind.iss")
    if os.path.isfile(iss):
        m = re.search(r'#define\s+MyAppVersion\s+"([^"]+)"', read_text(iss))
        if not m:
            add("①版本一致", rel(iss), '未找到 #define MyAppVersion "..."')
        elif m.group(1) != ver:
            add("①版本一致", rel(iss),
                "MyAppVersion=%s，应为 %s（version.h）" % (m.group(1), ver))
    else:
        add("①版本一致", rel(iss), "找不到安装脚本 CetRemind.iss")

    # docs/*.md 头部 + 页脚
    for name in DOC_FILES:
        p = os.path.join(DOCS_DIR, name)
        if not os.path.isfile(p):
            add("①版本一致", rel(p), "文档缺失")
            continue
        text = read_text(p)
        m = re.search(r"^>\s*版本：V(\d+\.\d+\.\d+)", text, re.MULTILINE)
        if not m:
            add("①版本一致", rel(p), '未找到头部 "> 版本：Vx.y.z"')
        elif m.group(1) != ver:
            add("①版本一致", "%s:%d" % (rel(p), line_of(text, m.start())),
                "头部版本 V%s，应为 V%s" % (m.group(1), ver))
        fm = re.search(r"\*\*适用项目版本\*\*:\s*CetRemind\s*V(\d+\.\d+\.\d+)", text)
        if fm and fm.group(1) != ver:
            add("①版本一致", "%s:%d" % (rel(p), line_of(text, fm.start())),
                "页脚适用版本 V%s，应为 V%s" % (fm.group(1), ver))

    # docs/README.md
    readme = os.path.join(DOCS_DIR, "README.md")
    if os.path.isfile(readme):
        text = read_text(readme)
        m = re.search(r"^>\s*版本：V(\d+\.\d+\.\d+)", text, re.MULTILINE)
        if m and m.group(1) != ver:
            add("①版本一致", "%s:%d" % (rel(readme), line_of(text, m.start())),
                "README 版本 V%s，应为 V%s" % (m.group(1), ver))

    # CHANGELOG.md 最新条目
    chg = os.path.join(REPO_ROOT, "CHANGELOG.md")
    if os.path.isfile(chg):
        text = read_text(chg)
        m = re.search(r"^##\s*\[V?(\d+\.\d+\.\d+)\]", text, re.MULTILINE)
        if not m:
            add("①版本一致", rel(chg), "未找到形如 ## [Vx.y.z] 的版本条目")
        elif m.group(1) != ver:
            add("①版本一致", "%s:%d" % (rel(chg), line_of(text, m.start())),
                "CHANGELOG 最新版本 V%s，应为 V%s" % (m.group(1), ver))

    # docs/html/index.html 头部
    idx = os.path.join(HTML_DIR, "index.html")
    if os.path.isfile(idx):
        text = read_text(idx)
        m = re.search(r"版本：V(\d+\.\d+\.\d+)", text)
        if m and m.group(1) != ver:
            add("①版本一致", rel(idx), "index.html 版本 V%s，应为 V%s" % (m.group(1), ver))

    # CMakeLists.txt project VERSION 主.次 对齐
    cm = os.path.join(SRC_DIR, "CMakeLists.txt")
    if os.path.isfile(cm):
        text = read_text(cm)
        m = re.search(r"project\s*\(\s*\S+\s+VERSION\s+(\d+\.\d+)", text)
        if m and m.group(1) != major_minor:
            add("①版本一致", "%s:%d" % (rel(cm), line_of(text, m.start())),
                "CMake project VERSION %s，应为主.次 %s" % (m.group(1), major_minor),
                sev="🟡")


# ---------------------------------------------------------------------------
# ③ 文档双版本配对
# ---------------------------------------------------------------------------
def check_pairing():
    for name in DOC_FILES:
        md = os.path.join(DOCS_DIR, name)
        html = os.path.join(HTML_DIR, name.replace(".md", ".html"))
        if not os.path.isfile(md):
            add("③配对", rel(md), "源 md 缺失")
        if not os.path.isfile(html):
            add("③配对", rel(html), "缺对应 html（改 md 后须跑 generate_4docs_html.py）")
    # README.md ↔ html/index.html
    if os.path.isfile(os.path.join(DOCS_DIR, "README.md")) and \
       not os.path.isfile(os.path.join(HTML_DIR, "index.html")):
        add("③配对", "docs/html/index.html", "缺 README.md 对应的 index.html")
    # 孤儿 html
    if os.path.isdir(HTML_DIR):
        expected = {n.replace(".md", ".html") for n in DOC_FILES} | {"index.html"}
        for fn in os.listdir(HTML_DIR):
            if fn.endswith(".html") and fn not in expected:
                add("③配对", rel(os.path.join(HTML_DIR, fn)), "孤立 html，无对应 md",
                    sev="🟡")


# ---------------------------------------------------------------------------
# ⑤ md 内链有效 + 格式
# ---------------------------------------------------------------------------
def strip_code_fences(text):
    """把代码块内容替换为等长空白（保留换行），避免把示例里的链接/符号当真，
    同时保持字符偏移与行号与原文一致（供 line_of 使用）。"""
    return re.sub(r"```.*?```",
                  lambda m: re.sub(r"[^\n]", " ", m.group(0)),
                  text, flags=re.DOTALL)


def check_links_and_format():
    md_targets = [os.path.join(DOCS_DIR, n) for n in DOC_FILES] + \
                 [os.path.join(DOCS_DIR, "README.md")]
    for p in md_targets:
        if not os.path.isfile(p):
            continue
        raw = read_text(p)
        body = strip_code_fences(raw)
        # 内链
        for m in re.finditer(r"\]\(([^)\s]+)\)", body):
            target = m.group(1)
            if target.startswith(("http://", "https://", "#", "mailto:")):
                continue
            clean = target.split("#", 1)[0]
            if not clean:
                continue
            resolved = os.path.normpath(os.path.join(DOCS_DIR, clean))
            if not os.path.exists(resolved):
                add("⑤死链/格式", "%s:%d" % (rel(p), line_of(raw, m.start())),
                    "内链目标不存在：%s" % target)
        # 标题后缺空格
        for m in re.finditer(r"^(#{1,6})([^\s#])", body, re.MULTILINE):
            add("⑤死链/格式", "%s:%d" % (rel(p), line_of(raw, m.start())),
                "标题 # 后缺空格：%s" % body[m.start():m.end()+8].strip())
        # 列表项缺空格
        for m in re.finditer(r"^\s*-([^\s-])", body, re.MULTILINE):
            add("⑤死链/格式", "%s:%d" % (rel(p), line_of(raw, m.start())),
                "列表 - 后缺空格：%s" % body[m.start():m.end()+8].strip(),
                sev="🟡")


# ---------------------------------------------------------------------------
# ④ 构建配置一致（.pro 文件清单）
# ---------------------------------------------------------------------------
def check_build_config():
    pro = os.path.join(SRC_DIR, "CetRemind.pro")
    if not os.path.isfile(pro):
        add("④构建配置", rel(pro), "找不到 CetRemind.pro")
        return
    text = read_text(pro)

    def listed(section):
        m = re.search(r"%s\s*\+=\s*((?:.*\\\n)*.*)" % re.escape(section), text)
        if not m:
            return set()
        block = m.group(1).replace("\\", " ")
        return {t for t in re.split(r"\s+", block) if t}

    listed_files = set()
    for sec in ("SOURCES", "HEADERS", "FORMS"):
        listed_files |= listed(sec)

    actual = set()
    for fn in os.listdir(SRC_DIR):
        if fn.lower().endswith((".cpp", ".h", ".ui")):
            actual.add(fn)

    for fn in sorted(actual - listed_files):
        add("④构建配置", rel(pro), "新增源文件未加入 .pro：%s" % fn, sev="🟡")
    for fn in sorted(listed_files - actual):
        add("④构建配置", rel(pro), ".pro 列出但文件不存在：%s" % fn)


# ---------------------------------------------------------------------------
# ② 代码实体 ↔ 文档：类 / 枚举 / 枚举值 必须出现在 API 参考
#    （范围限于文档自称"完整"的"核心类 API / 枚举定义"；版本宏为已知部分覆盖，
#      归入判断层，不在本检查内，避免制造噪音）
# ---------------------------------------------------------------------------
def collect_code_entities():
    entities = []  # (name, kind, filename)
    if not os.path.isdir(SRC_DIR):
        return entities
    for fn in sorted(os.listdir(SRC_DIR)):
        if not fn.endswith(".h"):
            continue
        text = read_text(os.path.join(SRC_DIR, fn))
        for m in re.finditer(r"\bclass\s+(\w+)\s*:\s*public\s+\w+", text):
            entities.append((m.group(1), "类", fn))
        for em in re.finditer(r"\benum\s+(\w+)\s*\{([^}]*)\}", text):
            entities.append((em.group(1), "枚举", fn))
            body = re.sub(r"/\*.*?\*/", " ", em.group(2), flags=re.DOTALL)
            body = re.sub(r"//.*", " ", body)
            for item in body.split(","):
                tok = item.split("=")[0].strip()
                if re.match(r"^[A-Z][A-Z0-9_]*$", tok):
                    entities.append((tok, "枚举值", fn))
    return entities


def check_code_entities():
    api = os.path.join(DOCS_DIR, "CetRemind_API参考.md")
    if not os.path.isfile(api):
        add("②代码实体", rel(api), "缺少 API 参考文档")
        return
    api_text = read_text(api)
    for name, kind, fn in collect_code_entities():
        if name not in api_text:
            add("②代码实体", "%s (源码 %s)" % (rel(api), fn),
                "源码%s `%s` 未出现在 API 参考" % (kind, name))


# ---------------------------------------------------------------------------
# ⑦ 发版纪律：最新 git tag == 当前版本
# ---------------------------------------------------------------------------
def check_release_discipline(ver):
    if not ver:
        return
    try:
        out = subprocess.check_output(["git", "tag"], cwd=REPO_ROOT,
                                      stderr=subprocess.DEVNULL, text=True)
    except Exception:
        note("⑦发版纪律", "git tag", "无法读取 git tag（跳过）")
        return
    ver_tags = []
    for t in (x.strip() for x in out.splitlines()):
        if not t:
            continue
        m = re.match(r"^([Vv])(\d+\.\d+\.\d+)$", t)
        if m:
            ver_tags.append((m.group(2), t))
            if m.group(1) == "v" and t not in ACK_TAGS:
                note("⑦发版纪律", t, "tag 小写 v 开头（规范为 V）")
        else:
            note("⑦发版纪律", t, "tag 命名不符合 V主.次.修")
    if not ver_tags:
        add("⑦发版纪律", "git tag", "仓库无 Vx.y.z 形式的 tag")
        return
    latest_v, latest_tag = max(ver_tags, key=lambda kv: tuple(int(x) for x in kv[0].split(".")))
    if latest_v != ver:
        add("⑦发版纪律", "git tag",
            "最新 tag %s (v%s) ≠ 当前版本 v%s" % (latest_tag, latest_v, ver))


# ---------------------------------------------------------------------------
# ⑥ 运行时依赖一致：文档/构建脚本引用的 DLL 是否真实存在
#    判定：文档里出现的每个 *.dll 文件名，必须在 CetRemind-Release/ 或 CetRemind/
#          下有实物。跳过"斜杠简写"（如 Qt5Core/Gui/Widgets/Network.dll 里的
#          Network.dll 属省略写法，非真实文件名）。
# ---------------------------------------------------------------------------
def _available_dlls():
    names = set()
    roots = [os.path.join(REPO_ROOT, "CetRemind-Release"),
             os.path.join(REPO_ROOT, "CetRemind")]
    for root in roots:
        if not os.path.isdir(root):
            continue
        for dirpath, dirnames, filenames in os.walk(root):
            if "build" in dirpath.replace("\\", "/").split("/"):
                continue
            for fn in filenames:
                if fn.lower().endswith(".dll"):
                    names.add(fn.lower())
    return names


def check_runtime_deps():
    ref_files = [
        os.path.join(REPO_ROOT, "CLAUDE.md"),
        os.path.join(REPO_ROOT, "README.md"),
    ] + [os.path.join(DOCS_DIR, n) for n in DOC_FILES] + [
        os.path.join(SRC_DIR, "CMakeLists.txt"),
    ]
    available = _available_dlls()
    # 不以 / . - 或字母数字开头的位置匹配完整 *_dll 名（排除路径简写）
    dll_re = re.compile(r"(?<![/\w.\-])([A-Za-z0-9_][A-Za-z0-9_.\-]*\.dll)")
    for p in ref_files:
        if not os.path.isfile(p):
            continue
        text = read_text(p)
        for m in dll_re.finditer(text):
            name = m.group(1)
            if name.lower() not in available:
                add("⑥运行时依赖", "%s:%d" % (rel(p), line_of(text, m.start())),
                    "引用了 %s，但仓库中（CetRemind/、CetRemind-Release/）找不到该 DLL" % name)


# ---------------------------------------------------------------------------
# 参考：docs 中出现的非当前版本号（示例/历史，需人判断）
# ---------------------------------------------------------------------------
def scan_version_echoes(ver):
    if not ver:
        return
    for name in DOC_FILES + ["README.md"]:
        p = os.path.join(DOCS_DIR, name)
        if not os.path.isfile(p):
            continue
        raw = read_text(p)
        body = strip_code_fences(raw)
        for m in re.finditer(r"V(\d+\.\d+\.\d+)", body):
            if m.group(1) != ver and (name, m.group(1)) not in ACK_ECHO:
                note("参考·版本回显", "%s:%d" % (rel(p), line_of(raw, m.start())),
                     "非当前版本 V%s（示例/历史？需人判断）" % m.group(1))


# ---------------------------------------------------------------------------
# 主流程
# ---------------------------------------------------------------------------
def main():
    print("=" * 60)
    print("CetRemind doc_check —— 全量审核协议·机器可查项")
    print("=" * 60)

    ver = parse_version()
    print("基准版本（version.h）：%s" % (ver or "解析失败"))
    print("-" * 60)

    check_pairing()
    check_version(ver)
    check_code_entities()
    check_links_and_format()
    check_build_config()
    check_runtime_deps()
    check_release_discipline(ver)
    scan_version_echoes(ver)

    if problems:
        print("❌ 发现问题 %d 处：" % len(problems))
        for sev, dim, loc, msg in problems:
            print("  %s [%s] %s —— %s" % (sev, dim, loc, msg))
    else:
        print("✅ 通过（机器可查项 0 问题）")

    if notes:
        print("-" * 60)
        print("ℹ️ 参考项（需人判断，不计失败）%d 处：" % len(notes))
        for dim, loc, msg in notes:
            print("  · [%s] %s —— %s" % (dim, loc, msg))

    print("=" * 60)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
