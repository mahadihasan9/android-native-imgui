# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

from pathlib import Path

FONT_DIR = "assets/fonts"
FONT_EXTENSIONS = (".ttf", ".otf", ".ttc")

ALIASES = {
    "latin": ("NotoSans-Regular.ttf", 0),
    "cyrillic": ("NotoSans-Regular.ttf", 0),
    "russian": ("NotoSans-Regular.ttf", 0),
    "turkish": ("NotoSans-Regular.ttf", 0),
    "bangla": ("NotoSansBengali-Regular.ttf", 0),
    "bengali": ("NotoSansBengali-Regular.ttf", 0),
    "hindi": ("NotoSansDevanagari-Regular.ttf", 0),
    "devanagari": ("NotoSansDevanagari-Regular.ttf", 0),
    "arabic": ("NotoSansArabic-Regular.ttf", 0),
    "urdu": ("NotoNastaliqUrdu-Regular.ttf", 0),
    "cjk": ("NotoSansCJK-Regular.ttc", 0),
    "japanese": ("NotoSansCJK-Regular.ttc", 0),
    "korean": ("NotoSansCJK-Regular.ttc", 1),
    "chinese": ("NotoSansCJK-Regular.ttc", 2),
}


class FontSpec:
    def __init__(self, name, filename, face, path):
        self.name = name
        self.filename = filename
        self.face = face
        self.path = path


def normalize(name):
    return name.strip().lower()


def resolve(root, name):
    root = Path(root)
    raw = name.strip()
    if not raw:
        return None
    norm = normalize(raw)
    fonts_dir = root / FONT_DIR
    if norm in ALIASES:
        filename, face = ALIASES[norm]
        path = fonts_dir / filename
        if path.is_file():
            return FontSpec(norm, filename, face, path)
        return None
    if not fonts_dir.is_dir():
        return None
    for path in sorted(fonts_dir.iterdir()):
        if not path.is_file() or path.suffix.lower() not in FONT_EXTENSIONS:
            continue
        if path.stem.lower() == norm or path.name.lower() == norm:
            return FontSpec(path.stem.lower(), path.name, 0, path)
    return None
