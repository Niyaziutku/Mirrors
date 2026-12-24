"""Mirrors bridge. One invitation links a friend's computer to one game port on the host.

Traffic goes directly between both computers over TLS 1.3. There is no relay server.
JSON lines over the launcher's pipes, never game data or invitations in argv.
"""
import asyncio
import base64
import contextlib
import hashlib
import ipaddress
import json
import os
from pathlib import Path
import re
import secrets
import signal
import socket
import ssl
import subprocess
import sys
import urllib.parse
import urllib.request

PORT = 47820
PREFIX = 'mirrors2.'
HELLO = b'MB2'
MAX_STREAMS = 96
DATAGRAM = 65507
IDLE = 180


def require(ok):
    if not ok:
        raise ValueError('Invalid session')


def emit(**fields):
    print(json.dumps(fields), flush=True)


def port(number):
    require(type(number) is int and 1024 <= number <= 65535)
    return number


# Invitation: version, game port, ticket, certificate fingerprint, then the host's addresses.

def encode(game, ticket, pin, places):
    data = bytes([2]) + game.to_bytes(2, 'big') + ticket + pin
    for ip, number in places:
        raw = ipaddress.ip_address(ip).packed
        data += bytes([len(raw)]) + raw + number.to_bytes(2, 'big')
    return PREFIX + base64.urlsafe_b64encode(data).decode().rstrip('=')


def decode(code):
    code = re.sub(r'\s', '', code)
    require(len(code) <= 1024 and code.startswith(PREFIX))
    body = code[len(PREFIX):]
    data = base64.b64decode(body + '='*(-len(body) % 4), altchars=b'-_', validate=True)
    require(len(data) > 51 and data[0] == 2)
    game, ticket, pin, rest = port(int.from_bytes(data[1:3], 'big')), data[3:19], data[19:51], data[51:]
    places = []
    while rest:
        size = rest[0]
        require(size in (4, 16) and len(rest) >= size+3)
        ip = ipaddress.ip_address(rest[1:1+size])
        require(not ip.is_multicast and not ip.is_unspecified)
        places.append((str(ip), int.from_bytes(rest[1+size:3+size], 'big')))
        rest = rest[3+size:]
    require(0 < len(places) <= 12)
    return game, ticket, pin, places


def server_identity():
    """A fresh key per session. It never touches the disk."""
    made = subprocess.run(['openssl', 'req', '-x509', '-newkey', 'ec', '-pkeyopt', 'ec_paramgen_curve:P-256',
                           '-noenc', '-days', '2', '-subj', '/CN=Mirrors', '-keyout', '-', '-out', '-'],
                          capture_output=True, check=True, timeout=15).stdout
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.minimum_version = ssl.TLSVersion.TLSv1_3
    fd = os.memfd_create('mirrors-session')
    try:
        os.write(fd, made)
        ctx.load_cert_chain(f'/proc/self/fd/{fd}')
    finally:
        os.close(fd)
    pem = made[made.index(b'-----BEGIN CERTIFICATE'):].decode()
    return ctx, hashlib.sha256(ssl.PEM_cert_to_DER_cert(pem)).digest()


# Reachable addresses

def addresses():
    try:
        out = subprocess.run(['ip', '-j', 'address', 'show', 'up'], capture_output=True, check=True, timeout=5).stdout
        links = json.loads(out)
    except (OSError, ValueError, subprocess.SubprocessError):
        return []
    found = []
    for link in links:
        if re.match(r'lo$|docker|br-|virbr|veth|podman', link.get('ifname', '')):
            continue
        for entry in link.get('addr_info', []):
            if entry.get('scope') == 'global' and not entry.get('deprecated') and entry.get('local'):
                found.append(ipaddress.ip_address(entry['local']))
    four = [str(ip) for ip in found if ip.version == 4][:4]
    six = sorted((ip for ip in found if ip.version == 6), key=lambda ip: not ip.is_global)[:2]
    return four + [str(ip) for ip in six]


def gateway():
    try:
        for row in Path('/proc/net/route').read_text().splitlines()[1:]:
            f = row.split()
            if f[1] == '00000000' and int(f[3], 16) & 2:
                return socket.inet_ntoa(bytes.fromhex(f[2])[::-1])
    except (OSError, ValueError, IndexError):
        pass
    return None


class Router:
    """Ask a home router for one temporary TCP port forwarding with UPnP. Removed when the bridge closes."""
    def __init__(self):
        self.url = self.service = self.mapped = None

    def discover(self):
        query = ('M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: "ssdp:discover"\r\nMX: 1\r\n'
                 'ST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\n\r\n').encode()
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            s.settimeout(1.5)
            # Firewalls such as ufw drop answers to multicast. A direct question gets through.
            for target in filter(None, (gateway(), '239.255.255.250', '239.255.255.250')):
                s.sendto(query, (target, 1900))
            for _ in range(8):
                try:
                    data, peer = s.recvfrom(4096)
                except OSError:
                    return False
                match = re.search(rb'(?im)^location:\s*(http://\S+)', data)
                if match and self.describe(match[1].decode('ascii', 'replace'), peer[0]):
                    return True
        return False

    def describe(self, url, peer):
        # Only talk to the private device that answered.
        link = urllib.parse.urlsplit(url)
        if link.hostname != peer or not ipaddress.ip_address(peer).is_private:
            return False
        try:
            with OPENER.open(url, timeout=3) as r:
                text = r.read(256*1024).decode('utf-8', 'replace')
        except (OSError, ValueError):
            return False
        for block in re.findall(r'<service>(.*?)</service>', text, re.S):
            kind = re.search(r'<serviceType>\s*(urn:schemas-upnp-org:service:WAN(?:IP|PPP)Connection:[12])\s*<', block)
            path = re.search(r'<controlURL>\s*([^<\s]+)\s*<', block)
            if kind and path:
                target = urllib.parse.urljoin(url, path[1])
                if urllib.parse.urlsplit(target).hostname == peer:
                    self.url, self.service, self.peer = target, kind[1], peer
                    return True
        return False

    def call(self, action, **args):
        body = ''.join(f'<{k}>{v}</{k}>' for k, v in args.items())
        data = ('<?xml version="1.0"?><s:Envelope xmlns:s="http://schemas.xmlsoap.org/soap/envelope/" '
                's:encodingStyle="http://schemas.xmlsoap.org/soap/encoding/"><s:Body>'
                f'<u:{action} xmlns:u="{self.service}">{body}</u:{action}></s:Body></s:Envelope>').encode()
        req = urllib.request.Request(self.url, data, {'Content-Type': 'text/xml; charset="utf-8"',
                                                      'SOAPAction': f'"{self.service}#{action}"'})
        with OPENER.open(req, timeout=4) as r:
            return r.read(64*1024).decode('utf-8', 'replace')

    def open(self, number):
        """Returns the public address, or None if the router cannot provide one."""
        try:
            if not self.url and not self.discover():
                return None
            match = re.search(r'<NewExternalIPAddress>\s*([\d.]+)\s*<', self.call('GetExternalIPAddress'))
            if not match or not ipaddress.ip_address(match[1]).is_global:
                return None  # carrier-grade NAT or a second router
            with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
                s.connect((self.peer, 1900))
                local = s.getsockname()[0]
            for lease in (3600, 0):
                try:
                    self.call('AddPortMapping', NewRemoteHost='', NewExternalPort=number, NewProtocol='TCP',
                              NewInternalPort=number, NewInternalClient=local, NewEnabled=1,
                              NewPortMappingDescription='Mirrors', NewLeaseDuration=lease)
                    self.mapped = number
                    return match[1]
                except (OSError, ValueError):
                    continue
        except (OSError, ValueError):
            pass
        return None

    def close(self):
        if self.mapped:
            with contextlib.suppress(OSError, ValueError):
                self.call('DeletePortMapping', NewRemoteHost='', NewExternalPort=self.mapped, NewProtocol='TCP')
            self.mapped = None


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args):
        return None


OPENER = urllib.request.build_opener(urllib.request.ProxyHandler({}), NoRedirect())


def firewall():
    try:
        if re.search(r'(?m)^ENABLED=yes', Path('/etc/ufw/ufw.conf').read_text()):
            return 'ufw'
    except OSError:
        pass
    active = subprocess.run(['systemctl', 'is-active', '--quiet', 'firewalld'], stderr=subprocess.DEVNULL)
    return 'firewalld' if active.returncode == 0 else ''


# Forwarding

async def close(writer):
    writer.close()
    with contextlib.suppress(OSError, asyncio.TimeoutError):
        await asyncio.wait_for(writer.wait_closed(), 2)


async def pump(reader, writer):
    while data := await reader.read(65536):
        writer.write(data)
        await writer.drain()
    if writer.can_write_eof():
        writer.write_eof()


async def first(*jobs):
    """Run jobs together until one ends."""
    tasks = [asyncio.ensure_future(j) for j in jobs]
    try:
        await asyncio.wait(tasks, return_when=asyncio.FIRST_COMPLETED)
    finally:
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)


async def tcp(r1, w1, r2, w2):
    # TLS has no half-close, so a finished side ends the pair after the other drains.
    tasks = [asyncio.ensure_future(pump(r1, w2)), asyncio.ensure_future(pump(r2, w1))]
    try:
        await asyncio.wait(tasks, return_when=asyncio.FIRST_COMPLETED)
        await asyncio.wait(tasks, timeout=1)
    finally:
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)


def pack(data):
    return len(data).to_bytes(2, 'big') + data


async def unpack(reader):
    return await reader.readexactly(int.from_bytes(await reader.readexactly(2), 'big'))


def forward(writer, data):
    # Late datagrams are worthless to a game. Drop them instead of building a queue.
    if len(data) <= DATAGRAM and writer.transport.get_write_buffer_size() < 256*1024:
        writer.write(pack(data))


async def local_game(number):
    for ip in ('127.0.0.1', '::1'):
        with contextlib.suppress(OSError):
            return await asyncio.wait_for(asyncio.open_connection(ip, number), 5)
    return None


class Host:
    def __init__(self, game, ticket):
        self.game, self.ticket = game, ticket
        self.players = self.streams = 0

    async def accept(self, reader, writer):
        self.streams += 1
        try:
            require(self.streams <= MAX_STREAMS)
            async with asyncio.timeout(8):
                hello = await reader.readexactly(20)
            require(hello[:3] == HELLO and secrets.compare_digest(hello[4:], self.ticket))
            await {b'C': self.control, b'T': self.stream, b'U': self.datagrams}[hello[3:4]](reader, writer)
        except (OSError, ValueError, KeyError, asyncio.IncompleteReadError, TimeoutError):
            pass
        finally:
            self.streams -= 1
            await close(writer)

    async def control(self, reader, writer):
        self.players += 1
        emit(players=self.players)
        try:
            writer.write(b'\1')
            while True:
                async with asyncio.timeout(45):
                    data = await reader.readexactly(1)
                writer.write(data)
        finally:
            self.players -= 1
            emit(players=self.players)

    async def stream(self, reader, writer):
        game = await local_game(self.game)
        if not game:
            emit(closed=True)
            return
        writer.write(b'\1')
        try:
            await tcp(reader, writer, *game)
        finally:
            await close(game[1])

    async def datagrams(self, reader, writer):
        loop = asyncio.get_running_loop()
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
            sock.setblocking(False)
            sock.connect(('127.0.0.1', self.game))
            writer.write(b'\1')

            async def outward():
                while True:
                    try:
                        forward(writer, await asyncio.wait_for(loop.sock_recv(sock, 65535), IDLE))
                    except ConnectionRefusedError:
                        continue

            async def inward():
                while True:
                    data = await asyncio.wait_for(unpack(reader), IDLE)
                    with contextlib.suppress(ConnectionRefusedError):
                        await loop.sock_sendall(sock, data)
            await first(outward(), inward())


def listener():
    for number in (PORT, 0):
        for family in (socket.AF_INET6, socket.AF_INET):
            sock = None
            try:
                sock = socket.socket(family, socket.SOCK_STREAM)
                sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
                if family == socket.AF_INET6:
                    sock.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_V6ONLY, 0)
                sock.bind(('::' if family == socket.AF_INET6 else '0.0.0.0', number))
                return sock
            except OSError:
                if sock:
                    sock.close()
    raise OSError('no port')


async def host(config):
    game = port(config['port'])
    alone = config.get('local') is True
    ctx, pin = await asyncio.to_thread(server_identity)
    ticket = secrets.token_bytes(16)
    router = Router()
    session = Host(game, ticket)
    sock = listener()
    number = sock.getsockname()[1]
    server = await asyncio.start_server(session.accept, sock=sock, ssl=ctx, ssl_handshake_timeout=6, backlog=16)
    try:
        if alone:
            places, public = ['127.0.0.1'], None
        else:
            places, public = await asyncio.gather(asyncio.to_thread(addresses), asyncio.to_thread(router.open, number))
        if public:
            places.append(public)
        require(places)
        wide = bool(public) or any(ip.version == 6 and ip.is_global for ip in map(ipaddress.ip_address, places))
        emit(invite=encode(game, ticket, pin, [(ip, number) for ip in places]), internet=wide,
             firewall='' if alone else firewall(), port=number)
        while True:
            await asyncio.sleep(1500)
            if public:
                await asyncio.to_thread(router.open, number)
    finally:
        server.close()
        if router.mapped:
            await asyncio.shield(asyncio.to_thread(router.close))


class Guest:
    def __init__(self, code):
        self.game, self.ticket, self.pin, self.places = decode(code)
        self.place = None
        self.ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
        self.ctx.minimum_version = ssl.TLSVersion.TLSv1_3
        self.ctx.check_hostname = False
        self.ctx.verify_mode = ssl.CERT_NONE  # the invitation pins the exact certificate instead
        self.peers = {}

    async def dial(self, kind, place):
        async with asyncio.timeout(9):
            reader, writer = await asyncio.open_connection(*place, ssl=self.ctx, server_hostname='mirrors')
            try:
                cert = writer.get_extra_info('ssl_object').getpeercert(binary_form=True)
                require(secrets.compare_digest(hashlib.sha256(cert).digest(), self.pin))
                writer.write(HELLO+kind+self.ticket)
                require(await reader.readexactly(1) == b'\1')
                return reader, writer
            except BaseException:
                writer.close()
                raise

    async def find(self):
        """Try every address of the host together and keep the first that proves its identity."""
        tasks = {asyncio.create_task(self.dial(b'C', p)): p for p in ([self.place] if self.place else self.places)}
        try:
            for done in asyncio.as_completed(list(tasks)):
                with contextlib.suppress(OSError, ValueError, asyncio.IncompleteReadError, TimeoutError):
                    link = await done
                    self.place = tuple(link[1].get_extra_info('peername')[:2])
                    return link
        finally:
            for task in tasks:
                if not task.done():
                    task.cancel()
                elif not task.cancelled() and not task.exception() and (
                        tuple(task.result()[1].get_extra_info('peername')[:2]) != self.place):
                    task.result()[1].close()
            await asyncio.gather(*tasks, return_exceptions=True)
        self.place = None
        raise ConnectionError

    async def accept(self, reader, writer):
        remote = None
        try:
            remote = await self.dial(b'T', self.place)
            await tcp(reader, writer, *remote)
        except (OSError, ValueError, TypeError, asyncio.IncompleteReadError, TimeoutError):
            pass
        finally:
            if remote:
                await close(remote[1])
            await close(writer)

    async def datagrams(self, sock, addr, queue):
        writer = None
        loop = asyncio.get_running_loop()
        try:
            reader, writer = await self.dial(b'U', self.place)

            async def outward():
                while True:
                    forward(writer, await asyncio.wait_for(queue.get(), IDLE))

            async def inward():
                while True:
                    await loop.sock_sendto(sock, await asyncio.wait_for(unpack(reader), IDLE), addr)
            await first(outward(), inward())
        except (OSError, ValueError, TypeError, asyncio.IncompleteReadError, TimeoutError):
            pass
        finally:
            self.peers.pop(addr, None)
            if writer:
                await close(writer)

    async def receive(self, sock):
        loop = asyncio.get_running_loop()
        jobs = set()
        try:
            while True:
                data, addr = await loop.sock_recvfrom(sock, 65535)
                if addr not in self.peers:
                    if len(self.peers) >= 16:
                        continue
                    self.peers[addr] = asyncio.Queue(256)
                    job = asyncio.create_task(self.datagrams(sock, addr, self.peers[addr]))
                    jobs.add(job)
                    job.add_done_callback(jobs.discard)
                with contextlib.suppress(asyncio.QueueFull):
                    self.peers[addr].put_nowait(data)
        finally:
            for job in jobs:
                job.cancel()

    def bind(self):
        # The game's own port keeps "localhost" working. Use another when it is taken.
        for number in (self.game, 0, 0, 0):
            stream = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            packets = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            try:
                stream.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
                stream.bind(('127.0.0.1', number))
                packets.bind(('127.0.0.1', stream.getsockname()[1]))
                packets.setblocking(False)
                return stream, packets
            except OSError:
                stream.close()
                packets.close()
        raise OSError('no port')

    async def run(self):
        link = await self.find()
        stream, packets = self.bind()
        server = await asyncio.start_server(self.accept, sock=stream)
        udp = asyncio.create_task(self.receive(packets))
        emit(connect='127.0.0.1:'+str(packets.getsockname()[1]))
        try:
            while True:
                try:
                    while True:
                        link[1].write(b'.')
                        async with asyncio.timeout(20):
                            await link[0].readexactly(1)
                        await asyncio.sleep(10)
                except (OSError, asyncio.IncompleteReadError, TimeoutError):
                    link[1].close()
                emit(lost=True)
                for wait in (1, 3, 6, 10):
                    await asyncio.sleep(wait)
                    with contextlib.suppress(OSError):
                        link = await self.find()
                        break
                else:
                    return
                emit(back=True)
        finally:
            udp.cancel()
            server.close()
            packets.close()


# Running games, so nobody has to look up a port number.

HIDDEN = re.compile(r'(?i)^(?:services|explorer|winedevice|plugplay|svchost|rpcss|steam|steamwebhelper|wineserver|tabtip|conhost|start)(?:\.exe)?$')
NATIVE = re.compile(r'(?i)minecraft|luanti|minetest|terraria|factorio|valheim|stardew|openttd|zomboid|bedrock|srcds|hlds|quake|xonotic|teeworlds|ddnet|0ad|openra|mindustry|veloren|satisfactory|palworld|server')


def ports():
    owners = {}
    for table, open_state in (('tcp', '0A'), ('tcp6', '0A'), ('udp', '07'), ('udp6', '07')):
        try:
            rows = Path('/proc/net', table).read_text().splitlines()[1:]
        except OSError:
            continue
        for row in rows:
            f = row.split()
            number = int(f[1].rsplit(':', 1)[1], 16)
            if f[3] == open_state and number >= 1024 and int(f[7]) == os.getuid():
                owners[f[9]] = (table[:3], number)
    found = {}
    for proc in Path('/proc').glob('[0-9]*'):
        try:
            name = (proc/'comm').read_text().strip()
            args = (proc/'cmdline').read_bytes().replace(b'\0', b' ').decode('utf-8', 'replace')
            exe = os.readlink(proc/'exe')
            java = os.path.basename(exe) == 'java'
            wine = 'wine' in os.path.basename(exe)
            if java:
                name = 'Minecraft' if re.search('(?i)minecraft|fabric|forge', args) else 'Java'
            elif wine:
                windows = re.search(r'([^\\/]+?)\.exe\b', args, re.I)
                name = windows[1] if windows else name
            if HIDDEN.match(name) or not (java or wine or NATIVE.search(name)):
                continue
            for fd in (proc/'fd').iterdir():
                link = os.readlink(fd)
                if link.startswith('socket:[') and link[8:-1] in owners:
                    kind, number = owners[link[8:-1]]
                    # A random high UDP port is an outgoing socket, not a server.
                    if kind == 'tcp' or number < 32768:
                        found.setdefault((name[:40], number), kind)
        except (OSError, ValueError):
            continue
    return [dict(name=n, port=p) for n, p in sorted(found, key=lambda x: (x[0].lower(), x[1]))][:20]


async def main():
    line = sys.stdin.buffer.readline(4097)
    require(len(line) <= 4096 and line.endswith(b'\n'))
    config = json.loads(line)
    task = asyncio.current_task()
    asyncio.get_running_loop().add_signal_handler(signal.SIGTERM, task.cancel)
    if config['role'] == 'host':
        await host(config)
    else:
        require(config['role'] == 'guest')
        await Guest(config['code']).run()


if __name__ == '__main__':
    if sys.argv[1:] == ['ports']:
        print(json.dumps(ports()))
        sys.exit()
    try:
        asyncio.run(main())
    except (asyncio.CancelledError, KeyboardInterrupt):
        sys.exit(0)
    except (ValueError, KeyError, TypeError):
        emit(error='code')
        sys.exit(1)
    except Exception:
        emit(error='connection')
        sys.exit(1)
