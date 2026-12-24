"""Loopback only. Real bridge processes, a lobby, a TCP game, a UDP game, a fake router and hostile guests."""
import base64
import http.server
import json
import os
from pathlib import Path
import queue
import runpy
import select
import shutil
import socket
import ssl
import subprocess
import sys
import tempfile
import threading
from contextlib import ExitStack

api = runpy.run_path('friend.py')


def receive(child, timeout=12):
    return json.loads(child.lines.get(timeout=timeout))


def until(child, test, timeout=12):
    """Skip messages until one matches."""
    while True:
        row = receive(child, timeout)
        if test(row):
            return row


def lobby(child, *names):
    """Wait for a list with exactly these names, admins marked with *."""
    return until(child, lambda r: 'people' in r and
                 [p['name']+'*'*(p['role'] == 'admin') for p in r['people']] == list(names))


def tell(child, **message):
    child.stdin.write(json.dumps(message)+'\n')
    child.stdin.flush()


def start(stack, **config):
    child = stack.enter_context(subprocess.Popen([sys.executable, '-IB', 'friend.py'], text=True, bufsize=1,
                                                 stdin=subprocess.PIPE, stdout=subprocess.PIPE))
    stack.callback(child.kill)
    child.lines = queue.Queue()
    threading.Thread(target=lambda: [child.lines.put(row) for row in child.stdout], daemon=True).start()
    child.stdin.write(json.dumps(config)+'\n')
    child.stdin.flush()
    return child


def game_port():
    """A port free for both protocols."""
    while True:
        t, u = socket.socket(), socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        t.bind(('127.0.0.1', 0))
        try:
            u.bind(t.getsockname())
        except OSError:
            t.close()
            continue
        for s in (t, u):
            s.settimeout(5)
        t.listen(8)
        return t, u, t.getsockname()[1]


FACE = base64.b64encode(bytes(range(256))*48).decode()

with ExitStack() as stack:
    tcp, udp, number = game_port()
    stack.enter_context(tcp)
    stack.enter_context(udp)
    host = start(stack, role='host', port=number, local=True, name='Deniz', picture=FACE)
    ready = receive(host)
    code = ready['invite']
    assert len(code) < 160 and api['decode'](code)[0] == number
    lobby(host, 'Deniz')
    guests = [start(stack, role='guest', code=c, id=i, name=n, picture=p) for c, i, n, p in (
        (code, 'a', '  Ali\u202e\n ', FACE), ('  '+code[:40]+'\n'+code[40:]+' ', 'b', 'deniz', ''))]
    where = []
    for i, g in enumerate(guests):
        where.append(('127.0.0.1', int(receive(g)['connect'].split(':')[1])))
    full = until(host, lambda r: len(r.get('people', [])) == 3)
    assert {p['name'] for p in full['people']} == {'Deniz', 'Ali', 'deniz 2'} and full['me'] == 0
    assert {p['name']: p['picture'] for p in full['people']} == {'Deniz': FACE, 'Ali': FACE, 'deniz 2': ''}
    seen = until(guests[0], lambda r: len(r.get('people', [])) == 3)
    assert next(p['name'] for p in seen['people'] if p['n'] == seen['me']) == 'Ali' and seen['banned'] == []
    assert 'key' not in json.dumps(seen) and 'id' not in seen['people'][1]
    assert len(set(where)) == 2
    for place in where:  # several connections per guest, both directions, large transfer
        for text in (b'one', b'two'):
            with socket.create_connection(place, 5) as player:
                player.settimeout(5)
                player.sendall(text)
                peer, _ = tcp.accept()
                with peer:
                    peer.settimeout(5)
                    assert peer.recv(10) == text
                    blob = bytes(range(256))*4096
                    threading.Thread(target=peer.sendall, args=(blob,)).start()
                    got = b''
                    while len(got) < len(blob):
                        got += player.recv(65536)
                    assert got == blob
    print('PASS one invitation, two named guests with pictures, reconnects and a 1 MiB transfer')
    players = [stack.enter_context(socket.socket(socket.AF_INET, socket.SOCK_DGRAM)) for _ in range(2)]
    for i, player in enumerate(players):
        player.settimeout(5)
        for data in (b'', b'hi%d' % i, b'x'*9000):
            player.sendto(data, where[0])
            seen, addr = udp.recvfrom(65535)
            assert seen == data
            udp.sendto(data+b'!', addr)
            assert player.recv(65535) == data+b'!'
    print('PASS UDP boundaries, sizes and separate players')
    game, ticket, pin, places = api['decode'](code)
    before = select.select([tcp, udp], [], [], 0)[0]
    raw = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    raw.check_hostname = False
    raw.verify_mode = ssl.CERT_NONE
    for hello in (b'MB3T'+ticket, b'MB3U'+ticket, b'MB3C'+b'\0'*16, b'MB2C'+ticket, b'GET / HTTP/1.1\r\n\r\n..', b'MB3X'+ticket):
        with socket.create_connection(places[0], 5) as s, raw.wrap_socket(s) as t:
            t.settimeout(5)
            t.sendall(hello)
            assert t.recv(1) == b''
    with socket.create_connection(places[0], 5) as s:
        s.sendall(b'plain text')
    fake = api['encode'](game, ticket, bytes(32), places)
    for bad, reason in ((fake, 'local'), ('mirrors3.AAAA', 'code'), ('hello', 'code'), (code[:-3], 'code')):
        g = start(stack, role='guest', code=bad)
        assert receive(g) == {'error': reason} and g.wait(5) == 1
    assert not before and not select.select([tcp, udp], [], [], 0.2)[0]
    print('PASS wrong ticket, wrong certificate, broken codes and plain traffic never reach the game')
    ids = {p['name']: p['n'] for p in full['people']}
    # Guests have no power. Promoted guests can remove guests, but not the host or another admin.
    tell(guests[0], do='kick', n=ids['deniz 2'])
    tell(guests[0], do='admin', n=ids['Ali'])
    carol = start(stack, role='guest', code=code, id='c', name='Carol')
    receive(carol)
    crowd = until(host, lambda r: len(r.get('people', [])) == 4)
    assert all(p['role'] != 'admin' for p in crowd['people'])
    ids['Carol'] = crowd['people'][-1]['n']
    tell(host, do='admin', n=ids['Ali'])
    until(guests[0], lambda r: any(p['role'] == 'admin' for p in r.get('people', [])))
    tell(host, do='admin', n=ids['deniz 2'])
    until(guests[0], lambda r: sum(p['role'] == 'admin' for p in r.get('people', [])) == 2)
    tell(guests[0], do='kick', n=0)
    tell(guests[0], do='ban', n=ids['deniz 2'])
    tell(guests[0], do='guest', n=ids['deniz 2'])
    with socket.create_connection(('127.0.0.1', where[1][1]), 5) as player:  # a running game connection
        player.settimeout(5)
        player.sendall(b'x')
        peer, _ = tcp.accept()
        assert peer.recv(1) == b'x'
        tell(host, do='guest', n=ids['deniz 2'])
        until(guests[0], lambda r: sum(p['role'] == 'admin' for p in r.get('people', [])) == 1)
        tell(guests[0], do='ban', n=ids['deniz 2'])
        assert until(guests[1], lambda r: 'out' in r) == {'out': 'banned'} and guests[1].wait(5) == 0
        assert peer.recv(1) == b'' and player.recv(1) == b''
        peer.close()
    after = until(host, lambda r: r.get('banned'))
    assert [b['name'] for b in after['banned']] == ['deniz 2'] and len(after['people']) == 3
    again = start(stack, role='guest', code=code, id='b', name='Someone else')
    assert receive(again) == {'out': 'banned'}
    tell(host, do='unban', n=after['banned'][0]['n'])
    until(host, lambda r: r.get('banned') == [])
    again = start(stack, role='guest', code=code, id='b', name='Back')
    assert 'connect' in receive(again)
    tell(host, do='kick', n=ids['Carol'])
    assert until(carol, lambda r: 'out' in r) == {'out': 'kicked'}
    carol = start(stack, role='guest', code=code, id='c', name='Carol')
    assert 'connect' in receive(carol)
    print('PASS lobby roles, kick, ban, rejoin refused, unban, live game cut')
    again.terminate()
    assert again.wait(5) == 0
    lobby(host, 'Deniz', 'Ali*', 'Carol')
    host.terminate()
    assert host.wait(5) == 0
    for g in (guests[0], carol):
        assert until(g, lambda r: 'out' in r) == {'out': 'closed'} and g.wait(5) == 0
    with socket.socket() as s:
        assert s.connect_ex(places[0]) != 0
    print('PASS leaving, closing the bridge and notice to the guests')


def bridge(stack, **extra):
    t, u, n = game_port()
    u.close()
    h = start(stack, role='host', port=n, local=True, name='H', **extra)
    c = receive(h)['invite']
    g = start(stack, role='guest', code=c, id='z', name='G')
    receive(g)
    return t, h, g, api['decode'](c)[3][0]


with ExitStack() as stack:
    t, h, g, place = bridge(stack, patience=2)
    until(h, lambda r: r.get('game') is True)
    t.close()
    until(h, lambda r: r.get('game') is False)
    assert until(h, lambda r: 'out' in r) == {'out': 'game'} and h.wait(5) == 0
    assert until(g, lambda r: 'out' in r) == {'out': 'closed'}
    t, h, g, place = bridge(stack)
    h.stdin.close()  # what a crashed launcher leaves behind
    assert h.wait(6) == 0 and until(g, lambda r: 'out' in r) == {'out': 'closed'}
    with socket.socket() as s:
        assert s.connect_ex(place) != 0
    t.close()
    t, h, g, place = bridge(stack)
    g.stdin.close()
    assert g.wait(6) == 0
    t.close()
print('PASS closed game and crashed launcher end the bridge')

for config in (dict(role='host', port=80), dict(role='host', port='22'), dict(role='other'), dict()):
    with ExitStack() as stack:
        bad = start(stack, **config)
        assert receive(bad) == {'error': 'code'} and bad.wait(5) == 1


class Fake(http.server.BaseHTTPRequestHandler):
    calls, address, leases = [], '8.8.8.8', True

    def reply(self, text, status=200):
        self.send_response(status)
        self.send_header('Content-Length', str(len(text)))
        self.end_headers()
        self.wfile.write(text.encode())

    def do_GET(self):
        self.reply('<root><service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType>'
                   '<controlURL>/ctl</controlURL></service></root>')

    def do_POST(self):
        body = self.rfile.read(int(self.headers['Content-Length'])).decode()
        action = self.headers['SOAPAction'].split('#')[1].strip('"')
        Fake.calls.append((action, body))
        if action == 'AddPortMapping' and '<NewLeaseDuration>0<' not in body and not Fake.leases:
            return self.reply('error 725', 500)
        self.reply(f'<NewExternalIPAddress>{Fake.address}</NewExternalIPAddress>')

    def log_message(self, *_):
        pass


web = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Fake)
threading.Thread(target=web.serve_forever, daemon=True).start()
url = f'http://127.0.0.1:{web.server_port}/desc.xml'
for leases in (True, False):
    Fake.leases, Fake.calls = leases, []
    router = api['Router']()
    assert not router.describe(url, '192.168.1.1') and not router.describe('http://example.org/x', '127.0.0.1')
    assert router.describe(url, '127.0.0.1')
    assert router.open(47820) == '8.8.8.8'
    router.close()
    assert router.open(47820) is None  # a late renewal cannot reopen it
    names = [c[0] for c in Fake.calls]
    assert names == ['GetExternalIPAddress']+['AddPortMapping']*(1 if leases else 2)+['DeletePortMapping']
    assert 'NewExternalPort>47820<' in Fake.calls[-1][1]
for address in ('100.64.3.4', '192.168.0.2'):
    Fake.address, Fake.calls = address, []
    router = api['Router']()
    router.describe(url, '127.0.0.1')
    assert router.open(47820) is None and len(Fake.calls) == 1
web.shutdown()
with socket.socket() as s, tempfile.TemporaryDirectory() as tmp:
    folder = Path(tmp)/'steamapps/common/Odd'
    folder.mkdir(parents=True)
    shutil.copy(os.path.realpath('/usr/bin/python3'), folder/'OddName')
    s.bind(('127.0.0.1', 0))
    free = s.getsockname()[1]
    s.close()
    script = f"import socket,time; s=socket.socket(); s.bind(('127.0.0.1',{free})); s.listen(); print(1,flush=True); time.sleep(20)"
    with subprocess.Popen([folder/'OddName', '-c', script], stdout=subprocess.PIPE, env=dict(os.environ, PYTHONHOME='/usr')) as game:
        game.stdout.readline()
        assert dict(name='OddName', port=free) in api['ports']()
        game.kill()
print('PASS temporary router port, removal on close, carrier NAT detection, Steam games in the port list')
