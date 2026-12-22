import glob, os, re, urllib.request, urllib.parse, json

LANG_MAP = {
    "ru": "ru", "uk": "uk", "be": "be", "kk": "kk", "de": "de", "fr": "fr",
    "es": "es", "pt": "pt", "it": "it", "pl": "pl", "tr": "tr", "zh": "zh-CN", "ja": "ja", "ko": "ko"
}

def translate(text, target):
    if target.startswith("en") or not text.strip():
        return text
    lang = LANG_MAP.get(target.split("_")[0], target.split("_")[0])
    try:
        u = "https://googleapis.com" + lang + "&dt=t&q=" + urllib.parse.quote(text)
        res = json.loads(urllib.request.urlopen(u, timeout=5).read().decode("utf-8"))
        return "".join(part[0] for part in res[0] if part[0])
    except Exception:
        return text

strings = set()
for pattern in ["**/ToolsPage.cpp", "**/ToolsPage.h", "**/WorldDownloadDialog.cpp", "**/MainWindow.cpp", "**/NewInstanceDialog.cpp"]:
    for src in glob.glob(pattern, recursive=True):
        code = open(src, encoding="utf-8", errors="ignore").read()
        strings.update(re.findall(r'\btr\("([^"\\]+)"\)', code))

for ts_file in glob.glob("**/*.ts", recursive=True):
    m = re.search(r'_([a-z]{2}(?:_[A-Z]{2})?)\.ts$', os.path.basename(ts_file))
    if not m or m.group(1).startswith("en"):
        continue
    lang = m.group(1)
    content = open(ts_file, encoding="utf-8", errors="ignore").read()
    if "<context>" not in content:
        continue
    added = []
    for s in sorted(strings):
        if f"<source>{s}</source>" not in content:
            tr_text = translate(s, lang)
            added.append(f"    <message><source>{s}</source><translation>{tr_text}</translation></message>")
    if added:
        block = "<context>\n    <name>PineconeCustom</name>\n" + "\n".join(added) + "\n</context>\n</TS>"
        content = content.replace("</TS>", block)
        open(ts_file, "w", encoding="utf-8").write(content)

