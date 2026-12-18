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
print("PASS Unicode cover query, collisions and non-app exclusion")
