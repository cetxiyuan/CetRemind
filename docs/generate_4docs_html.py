#!/usr/bin/env python3
"""Regenerate all 4 HTML documentation files from their Markdown sources."""

import sys, io, os, re
sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding='utf-8')

import markdown

HTML_TEMPLATE = '''<!DOCTYPE html>
<html lang="zh-CN">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>{title}</title>
    <link rel="stylesheet" href="https://cdnjs.cloudflare.com/ajax/libs/highlight.js/11.9.0/styles/atom-one-dark.min.css">
    <script src="https://cdnjs.cloudflare.com/ajax/libs/highlight.js/11.9.0/highlight.min.js"></script>
    <script src="https://cdnjs.cloudflare.com/ajax/libs/highlight.js/11.9.0/languages/cpp.min.js"></script>
    <script src="https://cdnjs.cloudflare.com/ajax/libs/highlight.js/11.9.0/languages/bash.min.js"></script>
    <script src="https://cdnjs.cloudflare.com/ajax/libs/highlight.js/11.9.0/languages/ini.min.js"></script>
    <style>
        * {{ margin: 0; padding: 0; box-sizing: border-box; }}
        body {{
            font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', 'Microsoft YaHei', sans-serif;
            line-height: 1.8;
            color: #1e2a3e;
            background: #fafafa;
        }}
        #doc-content {{
            max-width: 1000px;
            margin: 0 auto;
            padding: 40px 20px;
            background: #ffffff;
            box-shadow: 0 2px 8px rgba(0,0,0,0.1);
        }}
        h1 {{ font-size: 2.5em; margin: 30px 0 20px; color: #1e2a3e; border-bottom: 3px solid #3b82f6; padding-bottom: 10px; }}
        h2 {{ font-size: 2em; margin: 25px 0 15px; color: #1e2a3e; border-bottom: 2px solid #e2e8f0; padding-bottom: 8px; }}
        h3 {{ font-size: 1.5em; margin: 20px 0 10px; color: #3b3f46; }}
        h4 {{ font-size: 1.2em; margin: 15px 0 8px; color: #3b3f46; }}
        h5 {{ font-size: 1em; margin: 12px 0 6px; color: #3b3f46; font-weight: 600; }}
        p {{ margin: 10px 0; }}
        blockquote {{ background: #f6f8fa; border-left: 4px solid #3b82f6; padding: 10px 15px; margin: 15px 0; color: #64748b; }}
        code:not(pre code) {{ background: #f0f4f8 !important; color: #c7254e !important; padding: 2px 6px; border-radius: 3px; font-family: Consolas, monospace; font-size: 0.9em; }}
        pre {{ background: #282c34; border-radius: 6px; padding: 15px; overflow-x: auto; margin: 15px 0; position: relative; }}
        pre code {{ color: #abb2bf; font-family: Consolas, monospace; font-size: 0.9em; line-height: 1.5; }}
        table {{ width: 100%; border-collapse: collapse; margin: 15px 0; font-size: 0.95em; }}
        table th {{ background: #f6f8fa; font-weight: 600; }}
        table td, table th {{ border: 1px solid #e2e8f0; padding: 10px; text-align: left; }}
        table tr:nth-child(even) {{ background: #f9fafb; }}
        ul, ol {{ margin: 10px 0; }}
        li {{ margin: 5px 0 5px 30px; }}
        hr {{ border: none; border-top: 1px solid #e2e8f0; margin: 20px 0; }}
        .copy-btn {{ position: fixed; top: 20px; right: 20px; background: #3b82f6; color: white; border: none; padding: 12px 24px; border-radius: 6px; cursor: pointer; z-index: 1000; }}
        .copy-btn:hover {{ background: #2563eb; }}
        .toast {{ position: fixed; bottom: 30px; left: 50%; transform: translateX(-50%); background: #10b981; color: white; padding: 12px 24px; border-radius: 6px; display: none; z-index: 1001; }}
        footer {{ text-align: center; margin-top: 40px; padding: 20px 0; color: #64748b; border-top: 1px solid #e2e8f0; }}
    </style>
</head>
<body>
    <button class="copy-btn" onclick="copyAll()">📋 Copy</button>
    <div id="doc-content">
        {body}
    </div>
    <div class="toast" id="toast">✅ 已复制全文</div>
    <script>
        hljs.highlightAll();
        function copyAll() {{
            navigator.clipboard.writeText(document.getElementById('doc-content').innerText).then(() => {{
                const toast = document.getElementById('toast');
                toast.style.display = 'block';
                setTimeout(() => toast.style.display = 'none', 2000);
            }});
        }}
    </script>
</body>
</html>'''

# (源 md, 输出 html)。README.md 生成文档中心首页 index.html。
DOC_FILES = [
    ("CetRemind_API参考.md", "CetRemind_API参考.html"),
    ("CetRemind_架构设计.md", "CetRemind_架构设计.html"),
    ("CetRemind_构建与运行指南.md", "CetRemind_构建与运行指南.html"),
    ("CetRemind_维护者指南.md", "CetRemind_维护者指南.html"),
    ("README.md", "index.html"),
]

DOCS_DIR = os.path.dirname(os.path.abspath(__file__))
HTML_DIR = os.path.join(DOCS_DIR, "html")
os.makedirs(HTML_DIR, exist_ok=True)

for md_file, html_name in DOC_FILES:
    md_path = os.path.join(DOCS_DIR, md_file)
    html_path = os.path.join(HTML_DIR, html_name)

    with open(md_path, 'r', encoding='utf-8') as f:
        md_content = f.read()

    # Extract title from first H1
    title_match = re.search(r'^#\s+(.+)$', md_content, re.MULTILINE)
    title = title_match.group(1) if title_match else md_file.replace(".md", "")

    # Strip YAML frontmatter if present
    md_content = re.sub(r'^---\n.*?\n---\n', '', md_content, flags=re.DOTALL)

    # Fix common markdown: add space after # in headers
    md_content = re.sub(r'^(#{1,6})([^\s#])', r'\1 \2', md_content, flags=re.MULTILINE)

    # Fix list items missing space
    md_content = re.sub(r'^(\s*)-([^\s-])', r'\1- \2', md_content, flags=re.MULTILINE)

    # Convert to HTML
    html_body = markdown.markdown(
        md_content,
        extensions=['fenced_code', 'tables', 'codehilite', 'nl2br']
    )

    # Fix code blocks: markdown may wrap code in <code> without <pre>, or with class="language-*"
    # highlight.js needs <pre><code class="language-xxx">
    html_body = re.sub(
        r'<pre><code>(.*?)</code></pre>',
        r'<pre><code class="language-plaintext">\1</code></pre>',
        html_body,
        flags=re.DOTALL
    )

    # Add language class from codehilite if present
    html_body = re.sub(
        r'<div class="highlight"><pre>(.*?)</pre></div>',
        r'<pre>\1</pre>',
        html_body,
        flags=re.DOTALL
    )

    html_output = HTML_TEMPLATE.format(title=title, body=html_body)

    with open(html_path, 'w', encoding='utf-8') as f:
        f.write(html_output)

    print(f"Generated: {html_path}")

print("\nAll HTML docs regenerated successfully.")
