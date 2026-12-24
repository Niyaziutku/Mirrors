"""Exercise the scene translator and every engine without external calls or real credentials."""
import io
import json
import re
import runpy
import subprocess
from unittest.mock import patch

api = runpy.run_path('online_translation.py')
Online, Error, pieces, Piece = (api[n] for n in ('Online', 'ProviderError', 'pieces', 'Piece'))
world = Online.block.__globals__
KEY = 'fixture-only:fx'


def denied(call, reason=None):
    try:
        call()
    except Error as e:
        assert KEY not in str(e) and (reason is None or str(e) == reason), e
    else:
        raise AssertionError('expected rejection')


def make(engine='bing', pair='en_tr', **options):
    return Online(pair, dict(engine=engine, consent=True, key=KEY) | options)


for bad in [dict(consent=False), dict(consent=1), dict(engine='offline'), dict(engine='deepl', key=''),
            dict(engine='deepl', key='header\nvalue')]:
    denied(lambda: make(**bad))
denied(lambda: api['NoRedirect']().redirect_request())

# Lines wrapped by the game become one sentence and come back with the same number of lines.
parts, breaks = pieces('I have been waiting here since the\nend of the war, old friend.\nSit down.')
assert [p.request for p in parts] == ['I have been waiting here since the end of the war, old friend.', 'Sit down.']
assert len(breaks) == 2 and parts[0].count == 2
assert [p.count for p in pieces('HP\nMP')[0]] == [1, 1]
p = Piece(r'\C[2]Hello, \N[1]!\C[0] ')
assert (p.lead, p.core, p.trail) == ('\\C[2]', r'Hello, \N[1]!', '\\C[0] ') and p.request == 'Hello, X0X!'
assert p.accept('merhaba, X0X!', 'tr') == r'Merhaba, \N[1]!'
for bad in ['', 'Merhaba', 'X1X merhaba', 'X0X X0X', 'Merhaba X0X {b}', 'Merhaba X0X \\n', 'Merhaba X0X\x07', 'X0X '+'x'*200]:
    assert p.accept(bad, 'tr') is None, bad
assert Piece('%d%').skip and Piece('...').skip and not Piece('100% ready').skip

calls = []


def fake(change=lambda s: 'tr '+s, drop=False):
    def crow(text, src, dst, engine, instance=''):
        calls.append(text)
        rows = text.split(' ### ') if engine == 'bing' else text.split('\n')
        rows = [change(r) for r in rows]
        if drop and len(rows) > 3:
            rows.pop()
        if engine == 'yandex' and dst == 'ru':
            rows += ['/'+r+'/' for r in rows]
        text = (' ### ' if engine == 'bing' else ' \n').join(rows)
        return text+('\nexamples:\n    \n    <em>noise</em>' if engine == 'reverso' else '')
    return crow


lines = ['Good evening, [name].', '{b}Run!{/b}', 'You got %d gold and {item}.', '...', 'Good evening, [other].',
         'This is a rather long line that\\ncontinues on the next one.', 'New Game', '100% complete']
rows = [(str(i), '', s) for i, s in enumerate(lines)]
want = ['Tr Good evening, [name].', '{b}Tr Run!{/b}', 'Tr You got %d gold and {item}.', '...', 'Tr Good evening, [other].',
        None, 'Tr New Game', 'tr 100% complete']
with patch.dict(world, {}), patch('time.sleep'):
    for engine in ('bing', 'google', 'yandex', 'reverso'):
        for drop in (False, True):  # a reply that cannot be split is retried in halves
            calls.clear()
            world['crow'] = fake(drop=drop)
            t = make(engine, 'en_ru')
            got = t.block('1/scene/a', rows)
            for a, b in zip(got, want):
                assert b is None or a == b, (engine, a, b)
            assert got[5].count('\\n') == 1 and not t.skipped
            assert (len(calls) == 1) == (not drop)
            t.block('1/scene/b', rows)
            assert len(calls) == 1 or drop
    # An engine that loses variables falls back to the text around them, never to broken markup.
    world['crow'] = fake(lambda s: re.sub(r'X\d+X', 'isim', 'tr '+s))
    assert make().block('s/1', [('0', '', 'Hello [name], welcome back!')])[0] == 'Tr Hello [name], tr welcome back!'
    for notice in ('Please update your application to the latest version. '*2, ''):
        world['crow'] = lambda *_: notice
        denied(lambda: make().block('s/1', [(str(i), '', 'Line '+w) for i, w in enumerate('abcdef')]), 'network')
    world['crow'] = fake(lambda s: s)
    denied(lambda: make().block('s/1', rows), 'network')
    tried = []

    def flaky(text, src, dst, engine, instance=''):
        tried.append(instance)
        if len(tried) < 3:
            raise Error('network')
        return 'Merhaba'
    world['crow'] = flaky
    assert make().block('s/1', [('0', '', 'Hello')]) == ['Merhaba'] and len(set(tried)) == 3
    world['crow'] = fake()
    t = make()
    t.phrases = {'New Game': 'Yeni macera'}
    assert t.block('s/1', rows)[6] == 'Yeni macera'
    big = [(str(i), '', f'Sentence number {i} is here to fill the request with words.') for i in range(60)]
    calls.clear()
    assert len(set(make().block('s/1', big))) == 60
    assert len(calls) > 3 and all(len(c) <= 1000 for c in calls)
print('PASS scenes, wrapped lines, variables, engine formats, notices, retries, phrases and request limits')

api = runpy.run_path('online_translation.py')
Online = api['Online']
with patch('subprocess.run') as command, patch('time.sleep'), patch('pathlib.Path.is_file', return_value=True):
    command.return_value = subprocess.CompletedProcess([], 0, b'Merhaba\n')
    assert Online('en_zh', dict(engine='google', consent=True)).block('s/1', [('0', '', '--Hi')]) == ['Merhaba']
    args, kw = command.call_args
    assert args[0][0] == '/usr/bin/crow' and kw['input'] == b'--Hi' and 'zh-CN' in args[0]
    assert '--Hi' not in args[0] and not kw.get('shell')
with patch('urllib.request.build_opener') as network:
    for key, host in ((KEY, 'api-free.deepl.com'), ('fixture-paid', 'api.deepl.com')):
        t = Online('en_tr', dict(engine='deepl', consent=True, key=key))
        for text in ('Merhaba X0X', 'Nasılsın?'):
            network.return_value.open.return_value = io.BytesIO(json.dumps({'translations': [{'text': text}]}).encode())
            t.block('s/1', [('0', '', 'Hello [name]' if 'X' in text else 'How are you?')])
        req = network.return_value.open.call_args[0][0]
        data = json.loads(req.data)
        assert req.host == host and key not in req.full_url+str(data) and key in str(req.headers)
        assert data['text'] == ['How are you?'] and data['context'] == 'Hello [name]' and data['target_lang'] == 'TR'
print('PASS Crow arguments, DeepL hosts, context and private key')
