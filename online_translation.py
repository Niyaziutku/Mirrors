"""Opt-in providers. Configuration and keys live only for the worker's lifetime."""
import json
import re
import subprocess
import urllib.error
import urllib.request
from pathlib import Path

CROW = '/usr/bin/crow'
PROVIDERS = ('google','deepl-free','deepl-pro','crow-google','crow-deepl','crow-bing')


class ProviderError(ValueError):
    pass


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args):
        raise ProviderError('redirect')


def request(url, payload, headers):
    data = json.dumps(payload,ensure_ascii=False).encode()
    req = urllib.request.Request(url,data,{'Content-Type':'application/json',**headers})
    try:
        with urllib.request.build_opener(NoRedirect()).open(req,timeout=25) as response:
            data = response.read(256*1024+1)
        if len(data)>256*1024:
            raise ProviderError('response')
        return json.loads(data)
    except urllib.error.HTTPError as e:
        raise ProviderError({400:'request',401:'key',403:'key',429:'quota',456:'quota'}.get(e.code,'network')) from None
    except (OSError,ValueError) as e:
        if isinstance(e,ProviderError):
            raise
        raise ProviderError('network') from None


def crow(text,src,dst,engine):
    # No shell, file mode, API keys or dialogue in the command line.
    if not Path(CROW).is_file():
        raise ProviderError('crow')
    try:
        result = subprocess.run([CROW,'--tp','mozhi','-e',engine,'-s',src,'-t',dst,'-b','-i'],
                                input=text.encode(),stdout=subprocess.PIPE,stderr=subprocess.DEVNULL,
                                timeout=25,check=True,cwd='/')
        return result.stdout.decode().strip()
    except (OSError,UnicodeError,subprocess.SubprocessError):
        raise ProviderError('crow') from None


class Online:
    def __init__(self, pair, options, token):
        self.src,self.dst = pair.split('_')
        self.name = options['provider']
        self.remaining = options['limit']
        self.key = options.get('key','')
        self.token = token
        self.skipped = 0
        self.memory = None
        self.scene = None
        self.history = []
        if (options.get('consent') is not True or self.name not in PROVIDERS or
                type(self.remaining) is not int or not 1 <= self.remaining <= 10000000):
            raise ProviderError('settings')
        if not self.name.startswith('crow-') and not re.fullmatch(r'[a-zA-Z0-9_:.\-]{8,256}',self.key):
            raise ProviderError('key')

    def translate(self, text, context):
        cost = len(text)+len(context)
        if cost > self.remaining:
            raise ProviderError('limit')
        self.remaining -= cost
        try:
            if self.name == 'google':
                payload = dict(q=[text],source=self.src,target=self.dst,format='text')
                result = request('https://translation.googleapis.com/language/translate/v2',
                                 payload,{'X-Goog-Api-Key':self.key})
                translated = result['data']['translations'][0]['translatedText']
            elif self.name.startswith('deepl-'):
                domain = 'api-free' if self.name=='deepl-free' else 'api'
                payload = dict(text=[text],source_lang=self.src.upper(),
                               target_lang='EN-US' if self.dst=='en' else self.dst.upper(),
                               preserve_formatting=True)
                if context:
                    payload['context'] = context
                result = request(f'https://{domain}.deepl.com/v2/translate',payload,
                                 {'Authorization':'DeepL-Auth-Key '+self.key})
                translated = result['translations'][0]['text']
            else:
                translated = crow(text,self.src,self.dst,self.name.split('-')[1])
        except (KeyError,IndexError,TypeError):
            raise ProviderError('response') from None
        if (not isinstance(translated,str) or not translated.strip() or
                len(translated)>max(120,5*len(text)) or self.token.search(translated) or
                re.search(r'[\x00-\x1f\x7f{}<>\[\]\\]',translated)):
            raise ProviderError('response')
        return translated.strip()

    def block(self, scene, rows):
        if scene != self.scene:
            self.scene = scene
            self.history.clear()
        out = []
        for _,_,line in rows:
            context = ' '.join(self.history)[-480:] if self.name.startswith('deepl-') else ''
            parts = self.token.split(line)
            plain = []
            for i in range(0,len(parts),2):
                text = parts[i].strip()
                if not any(c.isalpha() for c in text):
                    continue
                plain.append(text)
                def compute():
                    return self.translate(text,context)
                if self.memory:
                    value = self.memory.lookup(['remote',self.name,text,context],compute)
                    self.memory.commit()
                else:
                    value = compute()
                parts[i] = parts[i].replace(text,value)
            result = ''.join(parts)
            if self.token.findall(result)!=self.token.findall(line):
                raise ProviderError('response')
            self.history = (self.history+[' '.join(plain)])[-3:]
            out.append(result)
        return out
