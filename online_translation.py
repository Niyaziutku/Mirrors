"""Scene-aware game translation through Crow Translate, or DeepL with the user's own key."""
from collections import Counter
import json
import os
from pathlib import Path
import re
import subprocess
import textwrap
import time
import urllib.error
import urllib.request

CROW = '/usr/bin/crow'
LANG = {'en': 'English', 'tr': 'Turkish', 'de': 'German', 'fr': 'French', 'es': 'Spanish',
        'it': 'Italian', 'pt': 'Portuguese', 'nl': 'Dutch', 'pl': 'Polish', 'ru': 'Russian',
        'uk': 'Ukrainian', 'ja': 'Japanese', 'ko': 'Korean', 'zh': 'Chinese'}
# Separator that survives translation and the largest request, in percent-encoded bytes.
# Bing also stops at 1000 characters and drops line breaks.
ENGINES = {'bing': (' ### ', 900, 3500), 'google': ('\n', 2500, 3500),
           'yandex': ('\n', 2500, 3500), 'reverso': ('\n', 1500, 3500), 'deepl': ('', 20000, 60000)}
# The user's own Crow setting comes first. The others answered during development.
INSTANCES = ('', 'https://mozhi.aryak.me', 'https://mozhi.adminforge.de',
             'https://mozhi.pussthecat.org', 'https://mozhi.catsarch.com')
WAITS = (0, 2, 4, 8, 20)

# Game markup and variables. An escaped line break is separate from commands such as \n[1].
TOKEN = re.compile(
    r"""(\\n(?![A-Za-z]*[\[<])|\\(?:[A-Za-z]+(?:\[[^\]\n]*\])?|.)|<[^<>\n]+>|\{[^{}]*\}|%%|%\d+\$[a-zA-Z]"""
    r"""|%[-+0-9.]*[sdif]\b|\d+(?:[.,]\d+)?%|%\d+|[\r\n\t]+|\$[\w]+|\[[^\]\n]+\])""")
BREAK = re.compile(r'(\r?\n|\\n(?![A-Za-z]*[\[<]))')
VARIABLE = re.compile(r'\\[NVPnvp]\[[^\]]*\]|\[|%|\$|\d')
STYLE = re.compile(r'\{/?(?:b|i|u|s|k|w|p|a|nw|fast|size|color|font|cps|alpha|plain|outlinecolor|space|vspace|image|rt|rb|sc)(?:=[^{}]*)?\}')
MARK = re.compile(r'[XxХх]\s?(\d+)\s?[XxХх]')


class ProviderError(ValueError):
    pass


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args):
        raise ProviderError('redirect')


def request(url, payload, headers):
    data = json.dumps(payload, ensure_ascii=False).encode()
    req = urllib.request.Request(url, data, {'Content-Type': 'application/json', **headers})
    try:
        with urllib.request.build_opener(NoRedirect()).open(req, timeout=30) as response:
            data = response.read(1024*1024+1)
        if len(data) > 1024*1024:
            raise ProviderError('response')
        return json.loads(data)
    except urllib.error.HTTPError as e:
        raise ProviderError({400: 'request', 401: 'key', 403: 'key', 456: 'quota'}.get(e.code, 'network')) from None
    except (OSError, ValueError) as e:
        if isinstance(e, ProviderError):
            raise
        raise ProviderError('network') from None


def crow(text, src, dst, engine, instance=''):
    # No shell and no game text in the command line. Crow itself sends it to the instance.
    if not Path(CROW).is_file():
        raise ProviderError('crow')
    command = [CROW, '--tp', 'mozhi', '-e', engine, '-s', src, '-t', dst, '-b', '-i']
    if instance:
        command += ['-u', instance]
    try:
        result = subprocess.run(command, input=text.encode(), stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                                timeout=30, check=True, cwd='/', env=dict(os.environ, QT_QPA_PLATFORM='offscreen'))
        return result.stdout.decode().strip()
    except (OSError, UnicodeError, subprocess.SubprocessError):
        raise ProviderError('network') from None


def styling(token):
    """Markup that may sit outside a sentence. Variables stay, their position carries meaning."""
    if token[0] == '{':
        return bool(STYLE.fullmatch(token))
    return token[0] in '<\\\r\n\t' and not VARIABLE.match(token)


def spread(text, count):
    """Wrap a translation into the number of lines the game had."""
    if count == 1:
        return [text]
    if ' ' not in text:
        size = max(1, -(-len(text)//count))
        rows = [text[i:i+size] for i in range(0, len(text), size)]
    else:
        width = max(1, len(text)//count)
        while len(rows := textwrap.wrap(text, width, break_long_words=False, break_on_hyphens=False)) > count:
            width += 1
    return rows + ['']*(count-len(rows))


class Piece:
    """One sentence group with its surrounding markup removed and variables protected."""
    def __init__(self, text, count=1):
        self.count = count
        self.lead = self.trail = ''
        self.source = text
        while m := re.match(r'\s+', text) or TOKEN.match(text):
            if m[0].strip() and not styling(m[0]):
                break
            self.lead += m[0]
            text = text[m.end():]
        while True:
            m = re.search(r'\s+$', text)
            if not m:
                found = list(TOKEN.finditer(text))
                m = found[-1] if found and found[-1].end() == len(text) and styling(found[-1][0]) else None
            if not m:
                break
            self.trail = m[0]+self.trail
            text = text[:m.start()]
        self.core = text
        self.tokens = TOKEN.findall(text)
        plain = TOKEN.sub('', text)
        self.skip = not any(c.isalpha() for c in plain) or any(c in plain for c in '{}<>\\') or '##' in plain
        # A literal mark or an unusual control character cannot be protected safely.
        self.skip = self.skip or bool(MARK.search(text) or re.search(r'[\x00-\x1f\x7f]', plain))
        # Some engines treat a colour code stuck to a word as part of it. Remember the added spaces.
        self.left, self.right = set(), set()
        numbers = iter(range(len(self.tokens)))

        def mark(m):
            n = next(numbers)
            left = styling(m[0]) and text[:m.start()][-1:].isalnum()
            right = styling(m[0]) and text[m.end():][:1].isalnum()
            if left:
                self.left.add(n)
            if right:
                self.right.add(n)
            return ' '*left+f'X{n}X'+' '*right
        self.request = re.sub(r'\s+', ' ', TOKEN.sub(mark, text))

    def accept(self, reply, language=''):
        reply = reply.strip()
        # Remove those spaces again, also where an engine added them itself.
        for n, token in enumerate(self.tokens):
            if n in self.left or token.startswith(('{/', '</')) and f' X{n}X' not in self.request:
                reply = re.sub(rf'\s+(?=X{n}X)', '', reply)
            if n in self.right:
                reply = re.sub(rf'(?<=X{n}X)\s+', '', reply)
        # Engines may lower the case of short replies.
        if self.request[0].isupper() and not MARK.match(self.request) and reply[:1].islower() and not MARK.match(reply):
            reply = ('İ' if language == 'tr' and reply[0] == 'i' else reply[0].upper())+reply[1:]
        if not reply or len(reply) > max(80, 4*len(self.request)):
            return None
        if [int(n) for n in MARK.findall(reply)] != list(range(len(self.tokens))):
            return None
        rows = spread(reply, self.count)
        text = '\n'.join(MARK.sub(lambda m: self.tokens[int(m[1])], row) for row in rows)
        plain = TOKEN.sub('', text)
        if any(c in plain for c in '{}<>[]\\') or '##' in plain or re.search(r'[\x00-\x09\x0b-\x1f\x7f]', plain):
            return None
        if TOKEN.findall(text.replace('\n', ' ')) != self.tokens:
            return None
        return text


def pieces(line):
    """Join lines that a game wrapped mid-sentence, so the engine sees complete sentences."""
    parts = BREAK.split(line)
    groups = [[parts[0]]]
    for text in parts[2::2]:
        before = TOKEN.sub('', groups[-1][-1]).strip()
        if len(before) >= 18 and TOKEN.sub('', text).strip() and before[-1] not in '.!?…:;"”»。！？':
            groups[-1].append(text)
        else:
            groups.append([text])
    return [Piece(' '.join(p.strip() for p in g) if len(g) > 1 else g[0], len(g)) for g in groups], parts[1::2]


class Online:
    def __init__(self, pair, options, progress=lambda _: None):
        self.src, self.dst = pair.split('_')
        self.name = options.get('engine')
        self.key = options.get('key', '')
        self.progress = progress
        self.skipped = 0
        self.memory = None
        self.phrases = {}
        self.scene = None
        self.history = []
        self.instance = 0
        self.repeated = Counter()
        self.failures = 0
        self.known = {}
        if options.get('consent') is not True or self.name not in ENGINES:
            raise ProviderError('settings')
        if self.name == 'deepl' and not re.fullmatch(r'[a-zA-Z0-9_:.\-]{8,256}', self.key):
            raise ProviderError('key')

    def code(self, language):
        return 'zh-CN' if language == 'zh' and self.name != 'deepl' else language

    def send(self, texts):
        """One request. Returns a reply per text, or None when the answer cannot be split."""
        if self.name == 'deepl':
            payload = dict(text=texts, source_lang=self.src.upper(), split_sentences='nonewlines',
                           target_lang={'en': 'EN-US', 'pt': 'PT-BR'}.get(self.dst, self.dst.upper()),
                           preserve_formatting=True)
            if self.history:
                payload['context'] = '\n'.join(self.history)[-900:]
            host = 'api-free' if self.key.endswith(':fx') else 'api'
            reply = request(f'https://{host}.deepl.com/v2/translate', payload,
                            {'Authorization': 'DeepL-Auth-Key '+self.key})
            try:
                rows = [row['text'] for row in reply['translations']]
            except (KeyError, TypeError):
                raise ProviderError('response') from None
            return rows if len(rows) == len(texts) and all(isinstance(r, str) for r in rows) else None
        separator = ENGINES[self.name][0]
        reply = crow(separator.join(texts), self.code(self.src), self.code(self.dst), self.name,
                     INSTANCES[self.instance])
        if self.name == 'reverso':
            reply = re.split(r'\nexamples:\s*\n', reply)[0]
        if not reply:
            raise ProviderError('network')
        rows = [r.strip() for r in (re.split(r'\s*###\s*', reply) if '###' in separator else reply.split('\n'))]
        if self.name == 'yandex' and len(rows) == 2*len(texts) and all(re.fullmatch('/.*/', r) for r in rows[len(texts):]):
            rows = rows[:len(texts)]  # romanization follows the translation
        if len(rows) != len(texts):
            return None
        # A server may answer everything with the same notice instead of a translation.
        for row, text in zip(rows, texts):
            if len(row) > 40 and len(row) > 2*len(text):
                self.repeated[row] += 1
                if self.repeated[row] > 2:
                    raise ProviderError('network')
        if len(set(texts)) > 2 and (len(set(rows)) == 1 or
                sum(a == b for a, b in zip(rows, texts)) > 0.8*len(texts) and any(' ' in t for t in texts)):
            raise ProviderError('network')
        return rows

    def attempt(self, texts):
        for wait in WAITS:
            if wait:
                self.progress('retry')
                time.sleep(wait)
            try:
                reply = self.send(texts)
                time.sleep(0.15 if self.name != 'deepl' else 0)
                return reply
            except ProviderError as e:
                if str(e) in ('crow', 'key', 'quota', 'request', 'redirect'):
                    raise
                self.instance = (self.instance+1) % len(INSTANCES)
        raise ProviderError('network')

    def replies(self, texts):
        """Translate in order. Split a batch only when its answer does not line up."""
        reply = self.attempt(texts)
        if reply is not None:
            return reply
        if len(texts) == 1:
            return [None]
        middle = len(texts)//2
        return self.replies(texts[:middle])+self.replies(texts[middle:])

    def batches(self, texts):
        _, characters, encoded = ENGINES[self.name]
        batch, size, cost = [], 0, 0
        for text in texts:
            a, b = len(text)+5, len(urllib.request.quote(text))+15
            if batch and (size+a > characters or cost+b > encoded or len(batch) == 50):
                yield batch
                batch, size, cost = [], 0, 0
            batch.append(text)
            size, cost = size+a, cost+b
        if batch:
            yield batch

    def translate(self, items):
        """Fill every piece, retrying odd ones alone and finally in fragments between variables."""
        done = {}
        for batch in self.batches([p.request for p in items]):
            def compute():
                return json.dumps(self.replies(batch), ensure_ascii=False)
            if self.memory:
                saved = self.memory.lookup(['scene-1', self.name, self.pair(), self.history if self.name == 'deepl' else [], batch], compute)
                self.memory.commit()
            else:
                saved = compute()
            for text, reply in zip(batch, json.loads(saved), strict=True):
                done.setdefault(text, reply)
        return [done[p.request] for p in items]

    def pair(self):
        return self.src+'_'+self.dst

    def fragments(self, piece):
        """The engine moved or changed a variable. Translate the text around it instead."""
        parts = TOKEN.split(piece.core)
        wanted = [Piece(p) for p in parts[::2]]
        for w in wanted:  # punctuation after a variable stays with it
            m = re.match(r'[\s,.;:!?…-]+', w.request)
            if m and not w.skip:
                w.lead, w.request = w.lead+m[0], w.request[m.end():]
        usable = [w for w in wanted if not w.skip]
        for w, reply in zip(usable, self.translate(usable) if usable else []):
            text = w.accept(reply, self.dst) if reply else None
            if text is None:
                return None
            w.result = w.lead+text+w.trail
        parts[::2] = [w.source if w.skip else w.result for w in wanted]
        rows = spread(''.join(parts), piece.count)
        return '\n'.join(rows)

    def block(self, scene, rows):
        if scene.rsplit('/', 1)[0] != self.scene:
            self.scene = scene.rsplit('/', 1)[0]
            self.history = []
        lines = [pieces(line) for _, _, line in rows]
        wanted, seen = [], set()
        for (_, _, line), (parts, _) in zip(rows, lines):
            if line.strip() in self.phrases:
                continue
            for p in parts:
                if not p.skip and p.request not in self.known and p.request not in seen:
                    seen.add(p.request)
                    wanted.append(p)
        if wanted:
            for p, reply in zip(wanted, self.translate(wanted)):
                text = p.accept(reply, self.dst) if reply else None
                if text is None and p.tokens:
                    text = self.fragments(p)
                if text is None:
                    self.failures += 1
                    if self.failures > 40 and self.failures > len(self.known):
                        raise ProviderError('response')
                self.known[p.request] = None if text is None else self.neutral(text)
        out = []
        for (_, _, line), (parts, breaks) in zip(rows, lines):
            if line.strip() in self.phrases:
                out.append(line.replace(line.strip(), self.phrases[line.strip()]))
                continue
            result = []
            for p in parts:
                reply = None if p.skip else self.known[p.request]
                text = p.accept(reply, self.dst) if reply else None
                if text is None:
                    self.skipped += not p.skip
                    result += p.source.split('\n') if p.count == 1 else [None]*p.count
                else:
                    result += (p.lead+text+p.trail).split('\n')
            if None in result or len(result) != len(breaks)+1:
                out.append(line)
                continue
            text = result[0]+''.join(b+r for b, r in zip(breaks, result[1:]))
            out.append(text if TOKEN.findall(text) == TOKEN.findall(line) else line)
        self.history = (self.history+[line for _, _, line in rows])[-4:]
        return out

    @staticmethod
    def neutral(text):
        """Store a reply with marks so equal sentences may carry different variables."""
        parts = TOKEN.split(text.replace('\n', ' '))
        return ''.join(p if i % 2 == 0 else f'X{i//2}X' for i, p in enumerate(parts))
