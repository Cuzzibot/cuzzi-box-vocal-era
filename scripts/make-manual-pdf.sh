#!/usr/bin/env bash
# docs/MANUAL.md -> docs/CuzziBox-VocalEra-Manual.pdf (needs python3-markdown and headless Chrome/Chromium)
set -euo pipefail
cd "$(dirname "$0")/../docs"
TMP="$(mktemp -d)"
cp ./*.png "$TMP/"
python3 - "$TMP/manual.html" <<'PY'
import sys, pathlib, markdown
body = markdown.markdown(pathlib.Path('MANUAL.md').read_text(), extensions=['tables', 'fenced_code'])
css = ("body{font-family:'DejaVu Sans',Arial,sans-serif;font-size:10.5pt;line-height:1.45;margin:28px 40px;color:#111}"
       "h1{font-size:22pt;border-bottom:3px solid #c8102e;padding-bottom:6px}h2{font-size:14pt;margin-top:22px;border-bottom:1px solid #ccc}"
       "table{border-collapse:collapse;margin:8px 0;width:100%}td,th{border:1px solid #bbb;padding:4px 6px;font-size:9.5pt;vertical-align:top}"
       "th{background:#eee}code,pre{background:#f3f3f3;font-size:9pt}pre{padding:8px;white-space:pre-wrap}img{max-width:100%;border:1px solid #999}")
pathlib.Path(sys.argv[1]).write_text(f"<html><head><meta charset='utf-8'><style>{css}</style></head><body>{body}</body></html>")
PY
CHROME="$(command -v google-chrome || command -v chromium || command -v chromium-browser)"
"$CHROME" --headless=new --no-sandbox --disable-gpu --no-pdf-header-footer --print-to-pdf="$PWD/CuzziBox-VocalEra-Manual.pdf" "file://$TMP/manual.html"
echo "wrote docs/CuzziBox-VocalEra-Manual.pdf"
