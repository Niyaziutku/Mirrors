"""All two-language calls in the Qt UI should have matching locale catalog entries."""
import ast
from pathlib import Path
import re

def strings(match):
    return tuple(ast.literal_eval('('+s+')') for s in match.groups())

literal = r'("(?:[^"\\]|\\.)*"(?:\s*"(?:[^"\\]|\\.)*")*)'
catalog = {}
for m in re.finditer(r'\{'+literal+r', \{'+literal+r',\s*'+literal+r'\}\}',Path('languages.inc').read_text()):
    en,ja,ru = strings(m)
    assert en not in catalog, en
    catalog[en] = (ja,ru)
for path in [Path('main.cpp'),*Path('.').glob('*.inc')]:
    for m in re.finditer(r'\bt\(\s*'+literal+r'\s*,\s*'+literal+r'\s*\)',path.read_text()):
        tr, en = strings(m)
        assert en in catalog, (path, en)
        for value in (tr,*catalog[en]):
            assert value and sorted(re.findall(r'%\d+',value))==sorted(re.findall(r'%\d+',en)), en
assert len(catalog)>330
print('PASS four UI languages, placeholders and',len(catalog),'catalog entries')
