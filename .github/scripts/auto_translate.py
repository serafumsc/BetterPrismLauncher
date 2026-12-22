import glob, os, re, subprocess, urllib.request, urllib.parse, json

DICT_RU = {
    "Tools": "Утилиты",
    "Ready": "Готово",
    "Refresh": "Обновить",
    "Available Tools Catalog": "Каталог доступных утилит",
    "Download / Install": "Скачать / Установить",
    "Installed Tools (This Instance)": "Установленные утилиты (этот экземпляр)",
    "Auto-sync sensitivity to Ninjabrain Bot": "Автосинхронизация чувствительности с Ninjabrain Bot",
    "Launch": "Запустить",
    "Open Folder": "Открыть папку",
    "Remove": "Удалить",
    "Fetching tools catalog...": "Загрузка каталога утилит...",
    "Java 21 Required": "Требуется Java 21",
    "Auto-launch Tool": "Автозапуск утилиты",
    "Download Worlds...": "Скачать миры...",
    "Download World": "Скачать мир",
    "Search maps...": "Поиск карт...",
    "Download": "Скачать",
    "Close": "Закрыть",
    "Minecraft Sites": "Сайты Minecraft",
}

def translate(text, target):
    if target.startswith("ru") and text in DICT_RU:
        return DICT_RU[text]
    if target.startswith("en") or not text.strip():
        return text
    lang = target.split("_")[0]
    try:
        u = "https://googleapis.com" + lang + "&dt=t&q=" + urllib.parse.quote(text)
        res = json.loads(urllib.request.urlopen(u, timeout=5).read().decode("utf-8"))
        return "".join(part[0] for part in res[0] if part[0])
    except Exception:
        return DICT_RU.get(text, text)

by_class = {}
for src in glob.glob("**/*.cpp", recursive=True) + glob.glob("**/*.h", recursive=True):
    norm = src.replace("\\", "/")
    if not any(k in norm for k in ["ToolsPage", "WorldDownload", "MainWindow", "VanillaPage"]):
        continue
    cls = os.path.splitext(os.path.basename(src))[0]
    code = open(src, encoding="utf-8", errors="ignore").read()
    found = re.findall(r'\btr\("([^"\\]+)"\)', code)
    if found:
        by_class.setdefault(cls, set()).update(found)

for ts_file in glob.glob("**/*.ts", recursive=True):
    m = re.search(r'_([a-z]{2}(?:_[A-Z]{2})?)\.ts$', os.path.basename(ts_file))
    if not m or m.group(1).startswith("en"):
        continue
    lang = m.group(1)
    content = open(ts_file, encoding="utf-8", errors="ignore").read()
    if "<context>" not in content:
        continue
    blocks = []
    for cls, strings in by_class.items():
        added = []
        for s in sorted(strings):
            if f"<source>{s}</source>" not in content:
                tr_text = translate(s, lang)
                added.append(f"    <message><source>{s}</source><translation>{tr_text}</translation></message>")
        if added:
            blocks.append(f"<context>\n    <name>{cls}</name>\n" + "\n".join(added) + "\n</context>")
    if blocks:
        content = content.replace("</TS>", "\n".join(blocks) + "\n</TS>")
        open(ts_file, "w", encoding="utf-8").write(content)

