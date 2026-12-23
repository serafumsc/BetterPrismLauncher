import glob, os, re, shutil, subprocess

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

lrelease = shutil.which("lrelease") or shutil.which("lrelease-qt6")

for ts_file in glob.glob("**/*.ts", recursive=True):
    m = re.search(r'_([a-z]{2}(?:_[A-Z]{2})?)\.ts$', os.path.basename(ts_file))
    if not m or not m.group(1).startswith("ru"):
        continue
    content = open(ts_file, encoding="utf-8", errors="ignore").read()
    if "<context>" not in content:
        continue
    blocks = []
    for cls, strings in by_class.items():
        added = []
        for s in sorted(strings):
            if s in DICT_RU and f"<source>{s}</source>" not in content:
                added.append(f"    <message><source>{s}</source><translation>{DICT_RU[s]}</translation></message>")
        if added:
            blocks.append(f"<context>\n    <name>{cls}</name>\n" + "\n".join(added) + "\n</context>")
    if blocks:
        content = content.replace("</TS>", "\n".join(blocks) + "\n</TS>")
        open(ts_file, "w", encoding="utf-8").write(content)
        if lrelease:
            subprocess.run([lrelease, ts_file], check=False)

