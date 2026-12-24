"""Loopback only. Two real bridge processes, a TCP game, a UDP game, a fake router and hostile guests."""
import http.server
import json
import queue
import runpy
import select
import socket
import ssl
import subprocess
import sys
import threading
from contextlib import ExitStack

api = runpy.run_path('friend.py')


def receive(child, timeout=12):
    return json.loads(child.lines.get(timeout=timeout))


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


with ExitStack() as stack:
    tcp, udp, number = game_port()
    stack.enter_context(tcp)
    stack.enter_context(udp)
    host = start(stack, role='host', port=number, local=True)
    ready = receive(host)
    code = ready['invite']
    assert len(code) < 160 and api['decode'](code)[0] == number
    guests = [start(stack, role='guest', code=c) for c in (code, '  '+code[:40]+'\n'+code[40:]+' ')]
    where = [('127.0.0.1', int(receive(g)['connect'].split(':')[1])) for g in guests]
    assert receive(host) == {'players': 1} and receive(host) == {'players': 2}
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
    print('PASS one invitation, two guests, reconnects and a 1 MiB transfer')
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
    for hello in (b'MB2T'+b'\0'*16, b'MB2C'+b'\0'*16, b'GET / HTTP/1.1\r\n\r\n..', b'MB2X'+ticket):
        with socket.create_connection(places[0], 5) as s, raw.wrap_socket(s) as t:
            t.settimeout(5)
            t.sendall(hello)
            assert t.recv(1) == b''
    with socket.create_connection(places[0], 5) as s:
        s.sendall(b'plain text')
    fake = api['encode'](game, ticket, bytes(32), places)
    for bad, reason in ((fake, 'connection'), ('mirrors2.AAAA', 'code'), ('hello', 'code'), (code[:-3], 'code')):
        g = start(stack, role='guest', code=bad)
        assert receive(g) == {'error': reason} and g.wait(5) == 1
    assert not before and not select.select([tcp, udp], [], [], 0.2)[0]
    print('PASS wrong ticket, wrong certificate, broken codes and plain traffic never reach the game')
    guests[1].terminate()
    assert guests[1].wait(5) == 0 and receive(host) == {'players': 1}
    host.terminate()
    assert host.wait(5) == 0
    assert receive(guests[0], 25) == {'lost': True}
    with socket.socket() as s:
        assert s.connect_ex(places[0]) != 0
    print('PASS leaving, closing the bridge and notice to the guest')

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
    names = [c[0] for c in Fake.calls]
    assert names == ['GetExternalIPAddress']+['AddPortMapping']*(1 if leases else 2)+['DeletePortMapping']
    assert 'NewExternalPort>47820<' in Fake.calls[-1][1]
for address in ('100.64.3.4', '192.168.0.2'):
    Fake.address, Fake.calls = address, []
    router = api['Router']()
    router.describe(url, '127.0.0.1')
    assert router.open(47820) is None and len(Fake.calls) == 1
web.shutdown()
assert isinstance(api['ports'](), list)
print('PASS temporary router port, removal on close, carrier NAT detection')
