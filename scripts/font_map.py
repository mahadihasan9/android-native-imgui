# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

from pathlib import Path

FONT_DIR = "assets/fonts"
FONT_EXTENSIONS = (".ttf", ".otf", ".ttc")
FONT_LIST_FILE = "FontList.txt"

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


def load_font_list(root):
    root = Path(root)
    path = root / FONT_LIST_FILE
    entries = {}
    if not path.is_file():
        return entries
    try:
        text = path.read_text(errors="replace")
    except OSError:
        return entries
    for raw_line in text.splitlines():
        line = raw_line.strip()
        if not line or line.startswith("#") or line.startswith(";"):
            continue
        if "=" not in line:
            continue
        raw_name, raw_path = line.split("=", 1)
        name = normalize(raw_name)
        value = raw_path.strip()
        if len(value) >= 2 and value[0] == value[-1] and value[0] in ("'", '"'):
            value = value[1:-1].strip()
        if not name or not value:
            continue
        entries[name] = value
    return entries


def resolve_manifest_path(root, raw_path):
    root = Path(root)
    raw = Path(raw_path)
    candidates = []
    if raw.is_absolute():
        candidates.append(raw)
        try:
            candidates.append(root / raw.relative_to("/"))
        except ValueError:
            pass
    else:
        candidates.append(root / raw)
    try:
        rel = raw_path.lstrip("/")
        if rel.startswith("assets/font/"):
            candidates.append(root / ("assets/fonts/" + rel[len("assets/font/"):]))
        elif rel.startswith("assets/fonts/"):
            candidates.append(root / ("assets/font/" + rel[len("assets/fonts/"):]))
    except (AttributeError, TypeError):
        pass
    basename = Path(raw_path).name
    if basename:
        candidates.append(root / FONT_DIR / basename)
        candidates.append(root / "assets/font" / basename)
    for candidate in candidates:
        try:
            if candidate.is_file():
                return candidate
        except OSError:
            continue
    return None


def face_for(name, path):
    entry = ALIASES.get(normalize(name))
    if entry and entry[0].lower() == Path(path).name.lower():
        return entry[1]
    return 0


def resolve(root, name):
    root = Path(root)
    raw = name.strip()
    if not raw:
        return None
    norm = normalize(raw)
    manifest = load_font_list(root)
    if norm in manifest:
        path = resolve_manifest_path(root, manifest[norm])
        if path is None:
            return None
        return FontSpec(norm, path.name, face_for(norm, path), path)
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
