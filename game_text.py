"""Discovery of loose, editable game text. Never load scripts or game libraries."""
import csv
import re

LANGUAGES = {'en': 'english', 'tr': 'turkish', 'ru': 'russian', 'ja': 'japanese'}
LOCATIONS = {'localization', 'localisation', 'locales', 'locale', 'lang', 'languages', 'translations', 'i18n'}


def identify(folder):
    entries = [p for p in folder.iterdir() if not p.is_symlink()]
    game = next((p for p in entries if p.is_dir() and p.name.casefold() == 'game'), None)
    if game and (any(p.name.casefold() == 'renpy' and p.is_dir() for p in entries)
                 or any(p.suffix.casefold() in {'.rpy', '.rpyc', '.rpa'} for p in game.iterdir())):
        return 'Ren’Py', game
    if any(p.name.casefold() in {'unityplayer.dll', 'unityplayer.so'} and p.is_file() for p in entries):
        return 'Unity', folder
    for p in entries:
        if p.is_dir() and p.name.casefold().endswith('_data'):
            markers = {'globalgamemanagers', 'resources.assets', 'data.unity3d', 'managed',
                       'streamingassets', 'il2cpp_data', 'boot.config'}
            if any(f.name.casefold() in markers for f in p.iterdir()):
                return 'Unity', folder
    return None, None


def language_file(p, src):
    return p.stem.casefold().replace('_', '-').split('-')[0] in {src, LANGUAGES[src]}


def unity_files(folder, src, dst, read):
    for p in sorted(folder.rglob('*')):
        if p.suffix.lower() not in {'.json', '.csv'} or not p.is_file():
            continue
        parents = {v.casefold() for v in p.relative_to(folder).parts[:-1]}
        named = p.stem.casefold() in LOCATIONS | {'strings', 'dialogue', 'text'}
        if not (parents & LOCATIONS or named or ('streamingassets' in parents and language_file(p, src))):
            continue
        if p.stat().st_size > 32 * 1024**2:
            continue
        try:
            if p.suffix.lower() == '.csv':
                with p.open(encoding='utf-8-sig', newline='') as stream:
                    header = next(csv.reader(stream), [])
                if ('Key' in header or 'Id' in header) and all(
                    any(col.strip().lower() == code or re.search(r'\(' + code + r'(?:-[\w]+)?\)$', col.lower())
                        for col in header) for code in (src, dst)
                ):
                    yield p
            else:
                obj = read(p)
                if isinstance(obj, dict) and obj and (
                    all(isinstance(obj.get(c), dict) for c in (src, dst))
                    or (language_file(p, src) and all(isinstance(v, str) for v in obj.values()))
                ):
                    yield p
        except (ValueError, csv.Error):
            continue


def renpy_files(game):
    for p in sorted(game.rglob('*')):
        if p.suffix.casefold() == '.rpy' and p.is_file() and not (
            {v.casefold() for v in p.relative_to(game).parts[:-1]} & {'tl', 'cache', 'saves', 'libs'}
        ):
            yield p


# Only simple say statements and menu captions in label blocks, never Python or screens.
LINE = re.compile(r'''^(?P<indent>[ \t]+)(?:(?P<speaker>[a-zA-Z_]\w*)[ \t]+)?(?P<q>["'])(?P<text>(?:\\.|(?!(?P=q))[^\\\r\n])+)(?P=q)(?P<tail>[ \t]*:?[ \t]*(?:#[^\r\n]*)?)\r?\n?$''')


def renpy_translate(p, emit, flush):
    raw = p.read_bytes()
    encoding = 'utf-8-sig' if raw.startswith(b'\xef\xbb\xbf') else 'utf-8'
    lines = raw.decode(encoding).splitlines(keepends=True)
    changes = {}
    active = False
    skip = None
    for i, line in enumerate(lines):
        content = line.lstrip()
        indent = len(line.expandtabs(8)) - len(line.expandtabs(8).lstrip())
        if not content or content.startswith('#'):
            continue
        if not indent:
            active = bool(re.fullmatch(r'label\s+[\w.]+(?:\(.*\))?\s*:\s*(?:#.*)?', content.strip()))
            skip = None
            continue
        if not active or (skip is not None and indent > skip):
            continue
        skip = None
        if re.match(r'(?:python\b|init\b|screen\b|style\b|transform\b|image\b|show\b|hide\b|scene\b|camera\b|layeredimage\b)', content):
            skip = indent
            continue
        match = LINE.match(line)
        if not match:
            continue
        speaker = match['speaker'] or ''
        if speaker in {'play', 'queue', 'voice', 'stop', 'call', 'jump', 'return', 'pause', 'with',
                       'old', 'new', 'extend_python', 'define', 'default', 'text', 'window', 'sound'}:
            continue
        text = match['text']
        if not text.strip() or '"""' in text or "'''" in text:
            continue
        changes[i] = [text]
        emit(p.name, changes[i], 0, speaker, str(i))
    flush()
    for i, (translation,) in changes.items():
        match = LINE.match(lines[i])
        quote = match['q']
        if any(c in translation for c in '\r\n\x00') or re.findall(r'\\.|[\[\]{}%]', translation) != re.findall(r'\\.|[\[\]{}%]', match['text']):
            raise ValueError('Ren’Py • güvenli olmayan dize')
        if translation != match['text']:
            translation = re.sub(r'\\.|' + quote, lambda m: '\\' + quote if m[0] == quote else m[0], translation)
            lines[i] = lines[i][:match.start('text')] + translation + lines[i][match.end('text'):]
    updated = ''.join(lines).encode(encoding)
    if updated != raw:
        p.write_bytes(updated)
        # Only called for the private staging copy. Force a fresh script compilation.
        p.with_suffix('.rpyc').unlink(missing_ok=True)
