"""Offline worker regression tests."""
import importlib.util
import json
from pathlib import Path
from urllib.parse import parse_qs, urlsplit

spec = importlib.util.spec_from_file_location("mirrors_worker", Path(__file__).resolve().parents[1]/"worker.py")
w = importlib.util.module_from_spec(spec)
spec.loader.exec_module(w)
terms = []
def search(url):
    terms.append(parse_qs(urlsplit(url).query)["term"][0])
    return json.dumps({"items":[{"id":1,"name":"İzmir: Oyun 1"}, {"id":2,"name":"IZMIR-OYUN.1"},
                                {"id":3,"name":"Izmir Oyun 10"}, {"id":4,"name":"Izmir Oyun 1","type":"bundle"}]})
w.fetch = search
assert set(w.candidates("İzmir.  Oyun-1")) == {"1","2"} and terms == ["izmir oyun 1"]
assert w.normalize("Été") == w.normalize("ÉTÉ") and w.normalize("ゲーム")
for raw, wanted in {"ProjectZomboid64.exe": "Project Zomboid", "Hollow Knight v1.5.78": "Hollow Knight", "Third Crisis Neon Nights": "Third Crisis Neon Nights",
                    "Bills-Must-Be-Paid-AnkerGames": "Bills Must Be Paid", "Ooo PC Game 1-0": "Ooo", "Portal 2": "Portal 2", "Left4Dead2": "Left 4Dead 2",
                    "[GOG] Some_Game (x64)": "Some Game", "7 Days To Die": "7 Days To Die", "Moon.Sweepers": "Moon Sweepers", "DOOM64": "DOOM64"}.items():
    assert w.tidy(raw) == wanted, (raw, w.tidy(raw))
shop = {"Hollow Knight": 367520, "Hollow Knight: Silksong": 1030300, "Portal 2": 620, "Portal": 400}
w.fetch = lambda url: json.dumps({"items": [{"id": i, "name": n} for n, i in shop.items()]})
assert list(w.lookup("Hollow Knight v1.5")[0]) == ["367520"] and list(w.lookup("Portal 2")[0]) == ["620"]
assert list(w.lookup("Holow Knight")[0]) == ["367520"] and list(w.lookup("Game", "Portal 2 (GOG)")[0]) == ["620"]
assert w.lookup("Entirely Different")[0] == {} and w.lookup("setup") == ({}, {}) and w.lookup("Port 9")[0] == {}
print("PASS Unicode cover query, file name cleanup, closest title, folder name, collisions and non-app exclusion")

import tempfile
import hashlib
import io
import tarfile
from contextlib import redirect_stdout

def releases(names):
    return json.dumps([dict(draft=False, prerelease=False, assets=[dict(
        name=name+".tar.gz", digest="sha256:"+"a"*64, size=123,
        browser_download_url="https://github.com/example/example/"+name+".tar.gz")]) for name in names])
names=["UMU-Proton-10.0-2", "UMU-Proton-10.0-1", "GE-Proton10-4"]
w.fetch=lambda url: releases(names)
assert [x['key'] for x in w.community("fixture/repo")]==names

with tempfile.TemporaryDirectory() as temp, redirect_stdout(io.StringIO()):
    w.cache=Path(temp)/"cache"
    w.runners=Path(temp)/"runners"
    w.cache.mkdir()
    w.runners.mkdir()
    key="GE-Proton10-4"
    def archive(version):
        data=io.BytesIO()
        with tarfile.open(fileobj=data,mode="w:gz") as bundle:
            for name in ("proton","version","toolmanifest.vdf","files/bin/wineserver"):
                info=tarfile.TarInfo(key+'/'+name)
                info.mode=0o755
                info.size=len(version)
                bundle.addfile(info,io.BytesIO(version))
        return data.getvalue()
    def item(raw):
        return w.revision(dict(key=key,url='https://example.org/build.tar.gz',
                               digest=hashlib.sha256(raw).hexdigest(),size=len(raw)))
    old,new=archive(b"old"),archive(b"new")
    (w.cache/"build.tar.gz").write_bytes(old)
    w.install(item(old))
    assert item(old)["key"]==key
    revised=item(new)
    assert revised["state"]=="update" and revised["key"]!=key
    def abort(*args):
        raise InterruptedError
    w.download=abort
    try:w.install(revised)
    except InterruptedError:pass
    else:raise AssertionError("stale archive")
    assert not (w.runners/revised["key"]).exists()
    w.download=lambda url,path,size:path.write_bytes(new)
    w.install(revised)
    assert (w.runners/key/'version').read_bytes()==b'old'
    assert (w.runners/item(new)['key']/'version').read_bytes()==b'new'
    (w.runners/key/'.mirrors-build').unlink()
    assert item(old)['state']=='unknown'
    # Unrecorded copies with identical files count as installed, changed ones do not.
    local=dict(key=key,source='local',digest=w.valve_revision(w.runners/key))
    assert w.revision(local)==local
    (w.runners/key/'proton').write_bytes(b'edited')
    assert w.revision(local)['state']=='unknown'
    w.CACHY=w.runners/key
    packaged=dict(key=key,digest='b'*64,system=True)
    assert w.revision(packaged)==packaged and w.revision(dict(packaged,system=False))['state']=='unknown'
print("PASS upstream releases, same-name update, stale cache, interrupted install and side-by-side rollback")
