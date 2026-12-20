"""Exercise all provider adapters without external calls or real credentials."""
import io
import json
import re
import runpy
import subprocess
from unittest.mock import patch

api=runpy.run_path('online_translation.py')
Online=api['Online']
Error=api['ProviderError']
token=re.compile(r'(\[[^\]]*\]|\{[^}]*\}|%s|\n)')
settings=dict(consent=True,limit=1000,key='fixture-only')
def denied(call):
    try:
        call()
    except Error as e:
        assert settings['key'] not in str(e)
    else:
        raise AssertionError('expected rejection')
for bad in [dict(consent=False),dict(limit=-1),dict(limit=True),dict(key='header\nvalue'),dict(provider='other')]:
    denied(lambda:Online('en_tr',settings|dict(provider='google')|bad,token))
denied(lambda:api['NoRedirect']().redirect_request())
with patch('urllib.request.build_opener') as network,patch('subprocess.run') as command:
    for name in api['PROVIDERS']:
        t=Online('en_tr',settings|dict(provider=name),token)
        def send(text):
            return t.block('scene',[('0','actor',text)])[0]
        if name.startswith('crow'):
            with patch('pathlib.Path.is_file',return_value=False):
                denied(lambda:send('Hi'))
            with patch('pathlib.Path.is_file',return_value=True):
                command.return_value=subprocess.CompletedProcess([],0,b'Merhaba\n')
                assert send('--Hi [name]!')=='Merhaba [name]!'
                args,kw=command.call_args
                assert args[0][0]=='/usr/bin/crow' and kw['input']==b'--Hi'
                assert '--Hi' not in args[0] and not kw.get('shell') and 'fixture-only' not in str(kw)
            continue
        def response(text):
            result={'translations':[{'text':text}]}
            if name=='google':
                result={'data':{'translations':[{'translatedText':text}]}}
            network.return_value.open.return_value=io.BytesIO(json.dumps(result).encode())
        response('Merhaba')
        assert send('{b}Hello{/b} [name]')=='{b}Merhaba{/b} [name]'
        response('Nasılsın?')
        assert send('How are you?')=='Nasılsın?'
        req=network.return_value.open.call_args[0][0]
        data=json.loads(req.data)
        assert 'fixture-only' not in req.full_url+str(data) and 'fixture-only' in str(req.headers)
        assert '[name]' not in str(data) and '{b}' not in str(data)
        if name=='google':
            assert req.host=='translation.googleapis.com' and data['q']==['How are you?']
        else:
            assert data['context']=='Hello' and data['target_lang']=='TR'
            assert req.host==('api-free.deepl.com' if name.endswith('free') else 'api.deepl.com')
        for bad in ['{bad}', 'bad\nline', '[code]', '', '\\script', 'bad%s']:
            response(bad)
            denied(lambda:send('test'))
        t.remaining=1
        network.reset_mock()
        denied(lambda:send('test'))
        network.assert_not_called()
print('PASS Google, DeepL Free/Pro, Crow adapters with local doubles, consent, private keys, tags and budget')
