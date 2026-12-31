"""Mirrors bridge. One invitation links friends' computers to one game port on the host.

The host keeps the lobby: who is in, who may moderate, who is banned until the bridge closes.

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
import threading
import time
import unicodedata
import urllib.parse
import urllib.request

PORT = 47820
PREFIX, PLAY = 'mirrors3.', 'mirrorsplay3.'  # a game port, or a game to watch and play with Remote Play
HELLO = b'MB3'
MAX_STREAMS = 96
MEMBERS = 15
VIEWERS = 3
DATAGRAM = 65507
IDLE = 180
PICTURE = 64*64*3  # raw RGB, so nobody has to decode an image file from a stranger
HELLO_LIMIT = 32*1024
LOBBY_LIMIT = 1024*1024


def require(ok):
    if not ok:
        raise ValueError('Invalid session')


def emit(**fields):
    print(json.dumps(fields), flush=True)


class Unreachable(Exception):
    """The invitation holds only home network addresses."""


def nickname(value):
    require(isinstance(value, str))
    text = ''.join(c if unicodedata.category(c)[0] != 'C' else ' ' for c in value[:200])
    return ' '.join(text.split())[:24].strip() or 'Player'


def picture(value):
    require(isinstance(value, str))
    if not value:
        return ''
    require(len(base64.b64decode(value, validate=True)) == PICTURE)
    return value


def put(writer, **message):
    data = json.dumps(message).encode()
    writer.write(len(data).to_bytes(4, 'big')+data)


async def get(reader, limit):
    size = int.from_bytes(await reader.readexactly(4), 'big')
    require(0 < size <= limit)
    message = json.loads(await reader.readexactly(size))
    require(isinstance(message, dict))
    return message


def port(number):
    require(type(number) is int and 1024 <= number <= 65535)
    return number


# Invitation: version, game port, ticket, certificate fingerprint, then the host's addresses.

def encode(game, ticket, pin, places, play=False):
    data = bytes([3]) + game.to_bytes(2, 'big') + ticket + pin
    for ip, number in places:
        raw = ipaddress.ip_address(ip).packed
        data += bytes([len(raw)]) + raw + number.to_bytes(2, 'big')
    return (PLAY if play else PREFIX) + base64.urlsafe_b64encode(data).decode().rstrip('=')


def decode(code):
    code = re.sub(r'\s', '', code)
    require(len(code) <= 1024 and code.startswith((PREFIX, PLAY)))
    body = code.partition('.')[2]
    data = base64.b64decode(body + '='*(-len(body) % 4), altchars=b'-_', validate=True)
    require(len(data) > 51 and data[0] == 3)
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
        self.lock = threading.Lock()
        self.closed = False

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
        with self.lock:
            return None if self.closed else self.request(number)

    def request(self, number):
        try:
            if not self.url and not self.discover():
                return None
            match = re.search(r'<NewExternalIPAddress>\s*([\d.]+)\s*<', self.call('GetExternalIPAddress'))
            if not match or not ipaddress.ip_address(match[1]).is_global:
                return None  # carrier-grade NAT or a second router
            with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
                s.connect((self.peer, 1900))
                local = s.getsockname()[0]
            for lease in (1200, 0):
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
        with self.lock:  # a request in flight finishes first, so it cannot reopen the port
            self.closed = True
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


def listening(number):
    """Whether any program holds this port. Reads the kernel's table, so the game sees no connection."""
    for table, state in (('tcp', '0A'), ('tcp6', '0A'), ('udp', '07'), ('udp6', '07')):
        with contextlib.suppress(OSError):
            for row in Path('/proc/net', table).read_text().splitlines()[1:]:
                f = row.split()
                if f[3] == state and int(f[1].rsplit(':', 1)[1], 16) == number:
                    return True
    return False


def origin(writer):
    ip = ipaddress.ip_address(writer.get_extra_info('peername')[0].split('%')[0])
    if ip.version == 6 and ip.ipv4_mapped:
        ip = ip.ipv4_mapped
    # One IPv6 household owns a whole /64.
    return str(ip) if ip.version == 4 else str(ipaddress.ip_network((ip, 64), strict=False))


class Member:
    def __init__(self, number, key, name, image, writer):
        self.number, self.key, self.name, self.picture, self.writer = number, key, name, image, writer
        self.origin = origin(writer)
        self.token = secrets.token_bytes(16)
        self.tasks = set()


class Host:
    def __init__(self, game, ticket, name='Host', image='', places=MEMBERS):
        self.game, self.ticket, self.name, self.picture = game, ticket, name, image
        self.streams, self.count, self.places = 0, 0, places
        self.members, self.admins, self.bans = {}, set(), {}

    async def accept(self, reader, writer):
        self.streams += 1
        try:
            require(self.streams <= MAX_STREAMS)
            async with asyncio.timeout(8):
                hello = await reader.readexactly(20)
            require(hello[:3] == HELLO)
            kind, secret = hello[3:4], hello[4:]
            if kind == b'C':
                require(secrets.compare_digest(secret, self.ticket))
                await self.control(reader, writer)
                return
            # Game traffic needs the personal token of someone who is in the lobby right now.
            owner = [m for m in self.members.values() if secrets.compare_digest(secret, m.token)]
            require(owner)
            task = asyncio.current_task()
            owner[0].tasks.add(task)
            try:
                await {b'T': self.stream, b'U': self.datagrams}[kind](reader, writer)
            finally:
                owner[0].tasks.discard(task)
        except (OSError, ValueError, KeyError, TypeError, asyncio.IncompleteReadError, TimeoutError):
            pass
        finally:
            self.streams -= 1
            await close(writer)

    async def control(self, reader, writer):
        writer.write(b'\1')
        async with asyncio.timeout(8):
            hello = await get(reader, HELLO_LIMIT)
        key, name, image = hello['id'], nickname(hello['name']), picture(hello.get('picture', ''))
        require(isinstance(key, str) and re.fullmatch('[0-9a-f]{64}', key))
        if any(key == b['key'] or origin(writer) == b['origin'] for b in self.bans.values()):
            put(writer, out='banned')
            return
        if key in self.members:  # the same person again after a lost connection
            self.drop(self.members[key])
        if len(self.members) >= self.places:
            put(writer, out='full')
            return
        taken = {self.name.casefold()} | {m.name.casefold() for m in self.members.values()}
        base, extra = name, 2
        while name.casefold() in taken:
            name, extra = f'{base[:20]} {extra}', extra+1
        self.count += 1
        member = self.members[key] = Member(self.count, key, name, image, writer)
        put(writer, token=member.token.hex(), me=member.number)
        self.share()
        try:
            while True:
                async with asyncio.timeout(45):
                    message = await get(reader, 1024)
                if 'do' in message:
                    self.act(message, member)
                else:
                    put(writer, pong=1)
        finally:
            if self.members.get(key) is member:
                self.drop(member)
                self.share()

    def drop(self, member, reason=None):
        """Remove someone and cut their game connections at once."""
        if self.members.get(member.key) is member:
            del self.members[member.key]
        if reason:
            with contextlib.suppress(OSError, RuntimeError):
                put(member.writer, out=reason)
        member.writer.close()
        for task in list(member.tasks):
            task.cancel()

    def act(self, message, actor=None):
        """Host: everything. Admin: remove or ban guests. Everyone else: nothing."""
        action, number = message.get('do'), message.get('n')
        if action == 'unban' and actor is None:
            if self.bans.pop(number, None):
                self.share()
            return
        target = next((m for m in self.members.values() if m.number == number), None)
        if not target:
            return
        if actor and (actor.key not in self.admins or target.key in self.admins or
                      self.members.get(actor.key) is not actor):
            return
        if action in ('admin', 'guest') and actor is None:
            (self.admins.add if action == 'admin' else self.admins.discard)(target.key)
        elif action in ('kick', 'ban'):
            if action == 'ban':
                # Do not lock out friends who share the same internet connection.
                shared = any(m.origin == target.origin for m in self.members.values() if m is not target)
                self.bans[number] = dict(key=target.key, name=target.name,
                                         origin='' if shared or target.origin.startswith('127.') else target.origin)
                self.admins.discard(target.key)
            self.drop(target, 'banned' if action == 'ban' else 'kicked')
        else:
            return
        self.share()

    def share(self):
        people = [dict(n=0, name=self.name, role='host', picture=self.picture)]
        people += [dict(n=m.number, name=m.name, role='admin' if m.key in self.admins else 'guest', picture=m.picture)
                   for m in self.members.values()]
        for m in list(self.members.values()):
            if m.writer.transport.get_write_buffer_size() > 4*LOBBY_LIMIT:
                m.writer.close()  # stopped reading
            else:
                with contextlib.suppress(OSError, RuntimeError):
                    put(m.writer, people=people)
        emit(people=people, me=0, banned=[dict(n=n, name=b['name']) for n, b in self.bans.items()])

    async def watch(self, limit, patience=0):
        """Return when the game stays closed, so a forgotten bridge does not stay open."""
        seen, since, told = False, time.monotonic(), None
        while True:
            alive = listening(self.game)
            if alive:
                seen, since = True, time.monotonic()
            if alive != told:
                told = alive
                emit(game=alive)
            if time.monotonic()-since > (limit if seen else max(5*limit, patience)):
                return
            await asyncio.sleep(min(3, limit/4))

    async def stream(self, reader, writer):
        game = await local_game(self.game)
        if not game:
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


async def host(config, commands):
    game = port(config['port'])
    alone = config.get('local') is True
    play = config.get('play') is True
    limit = config.get('patience', 120) if alone else 10 if play else 120
    name, image = nickname(config.get('name', '')), picture(config.get('picture', ''))
    ctx, pin = await asyncio.to_thread(server_identity)
    ticket = secrets.token_bytes(16)
    router = Router()
    session = Host(game, ticket, name, image, VIEWERS if play else MEMBERS)
    sock = listener()
    number = sock.getsockname()[1]
    server = await asyncio.start_server(session.accept, sock=sock, ssl=ctx, ssl_handshake_timeout=6, backlog=16)

    async def renew():
        while True:
            await asyncio.sleep(500)
            await asyncio.to_thread(router.open, number)

    async def listen():
        while message := await command(commands):
            session.act(message)
    try:
        if alone:
            places, public = ['127.0.0.1'], None
        else:
            places, public = await asyncio.gather(asyncio.to_thread(addresses), asyncio.to_thread(router.open, number))
        if public:
            places.append(public)
        require(places)
        wide = bool(public) or any(ip.version == 6 and ip.is_global for ip in map(ipaddress.ip_address, places))
        emit(invite=encode(game, ticket, pin, [(ip, number) for ip in places], play), internet=wide,
             firewall='' if alone else firewall(), port=number)
        session.share()
        watch = asyncio.create_task(session.watch(limit, 180 if play and not alone else 0))
        await first(watch, listen(), *([renew()] if public else []))
        if watch.done() and not watch.cancelled():
            emit(out='game')
    finally:
        server.close()
        for member in list(session.members.values()):
            session.drop(member, 'closed')
        await asyncio.shield(asyncio.to_thread(router.close))
        await asyncio.sleep(0.2)


class Guest:
    def __init__(self, config, commands):
        self.game, self.ticket, self.pin, self.places = decode(config['code'])
        secret = config.get('id', '')
        require(isinstance(secret, str) and len(secret) <= 128)
        # A different identity for every session, so hosts cannot compare notes.
        self.hello = dict(id=hashlib.sha256((secret or secrets.token_hex(16)).encode()+self.pin).hexdigest(),
                          name=nickname(config.get('name', '')), picture=picture(config.get('picture', '')))
        self.commands = commands
        self.token = self.out = self.link = None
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
                writer.write(HELLO+kind+(self.ticket if kind == b'C' else self.token))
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

    async def enter(self):
        """Join the lobby. False when the host refuses."""
        self.link = reader, writer = await self.find()
        put(writer, **self.hello)
        async with asyncio.timeout(9):
            reply = await get(reader, LOBBY_LIMIT)
        if 'out' in reply:
            self.out = str(reply['out'])
            return False
        self.token, self.me = bytes.fromhex(reply['token']), reply['me']
        require(len(self.token) == 16 and type(self.me) is int)
        return True

    async def lobby(self):
        reader, writer = self.link

        async def beat():
            while True:
                put(writer, ping=1)
                await writer.drain()
                await asyncio.sleep(10)

        async def listen():
            while True:
                async with asyncio.timeout(25):
                    message = await get(reader, LOBBY_LIMIT)
                if 'out' in message:
                    self.out = str(message['out'])
                    return
                if 'people' in message:
                    rows = message['people']
                    require(isinstance(rows, list) and len(rows) <= MEMBERS+1)
                    emit(me=self.me, banned=[], people=[
                        dict(n=int(r['n']), name=nickname(r['name']), picture=picture(r['picture']),
                             role=r['role'] if r['role'] in ('host', 'admin') else 'guest') for r in rows])
        await first(beat(), listen())
        writer.close()

    async def ask(self):
        while message := await command(self.commands):
            with contextlib.suppress(OSError, RuntimeError):
                put(self.link[1], do=message['do'], n=message['n'])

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
        try:
            inside = await self.enter()
        except (OSError, TimeoutError):
            if not any(ipaddress.ip_address(ip).is_global for ip, _ in self.places):
                raise Unreachable from None
            raise
        if not inside:
            emit(out=self.out)
            return
        stream, packets = self.bind()
        server = await asyncio.start_server(self.accept, sock=stream)
        udp = asyncio.create_task(self.receive(packets))
        ask = asyncio.create_task(self.ask())
        emit(connect='127.0.0.1:'+str(packets.getsockname()[1]))
        try:
            while True:
                await self.lobby()
                if self.out:
                    break
                emit(lost=True)
                for wait in (1, 3, 6, 10):
                    await asyncio.sleep(wait)
                    with contextlib.suppress(OSError, ValueError, KeyError, TypeError,
                                             asyncio.IncompleteReadError, TimeoutError):
                        await self.enter()
                        break
                else:
                    self.out = 'lost'
                if self.out:
                    break
                emit(back=True)
            emit(out=self.out)
        finally:
            ask.cancel()
            udp.cancel()
            server.close()
            packets.close()
            self.link[1].close()


# Running games, so nobody has to look up a port number.

HIDDEN = re.compile(r'(?i)^(?:services|explorer|winedevice|plugplay|svchost|rpcss|steam|steamwebhelper|wineserver|tabtip|conhost|start'
                    r'|reaper|srt-bwrap|pressure-vessel.*|pv-.*|gameoverlayui|fossilize.*)(?:\.exe)?$')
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
    found, sockets = {}, {}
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
            if HIDDEN.match(name):
                continue
            if not (java or wine or NATIVE.search(name) or '/steamapps/common/' in exe+args or
                    re.search(rb'(?:^|\0)SteamAppId=[1-9]', (proc/'environ').read_bytes())):
                continue
            for fd in (proc/'fd').iterdir():
                link = os.readlink(fd)
                if link.startswith('socket:[') and link[8:-1] in owners:
                    kind, number = owners[link[8:-1]]
                    # A random high UDP port is usually an outgoing socket. Offer it only without a better one.
                    (found if kind == 'tcp' or number < 32768 else sockets).setdefault((name[:40], number), kind)
        except (OSError, ValueError):
            continue
    named = {n for n, _ in found}
    found |= {k: v for k, v in sockets.items() if k[0] not in named}
    return [dict(name=n, port=p) for n, p in sorted(found, key=lambda x: (x[0].lower(), x[1]))][:20]


async def command(reader):
    """One JSON line from the launcher. None when the launcher is gone."""
    while line := await reader.readline():
        try:
            message = json.loads(line)
            if isinstance(message['do'], str) and type(message['n']) is int:
                return message
        except (ValueError, KeyError, TypeError):
            continue
    return None


async def main():
    commands = asyncio.StreamReader(limit=HELLO_LIMIT)
    loop = asyncio.get_running_loop()
    await loop.connect_read_pipe(lambda: asyncio.StreamReaderProtocol(commands), sys.stdin)
    line = await commands.readline()
    require(line.endswith(b'\n'))
    config = json.loads(line)
    task = asyncio.current_task()
    loop.add_signal_handler(signal.SIGTERM, task.cancel)
    if config['role'] == 'host':
        await host(config, commands)
        return
    require(config['role'] == 'guest')
    guest = asyncio.ensure_future(Guest(config, commands).run())
    # The pipe also closes when Mirrors crashes. Nothing keeps running without its window.
    while not guest.done() and not commands.at_eof():
        await asyncio.wait({guest}, timeout=1)
    if not guest.done():
        guest.cancel()
    await guest


if __name__ == '__main__':
    if sys.argv[1:] == ['ports']:
        print(json.dumps(ports()))
        sys.exit()
    try:
        asyncio.run(main())
    except (asyncio.CancelledError, KeyboardInterrupt, BrokenPipeError):
        sys.exit(0)
    except (ValueError, KeyError, TypeError):
        emit(error='code')
        sys.exit(1)
    except Unreachable:
        emit(error='local')
        sys.exit(1)
    except Exception:
        emit(error='connection')
        sys.exit(1)
