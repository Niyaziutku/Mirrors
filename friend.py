"""One selected game and one paired guest. JSON lines over the launcher's pipes."""
import asyncio
import base64
import datetime as dt
import hashlib
import ipaddress
import json
import os
import select
import secrets
import socket
import ssl
import sys
import time

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.x509.oid import NameOID

PROFILES = {"java": "mirrors-java-1", "luanti": "mirrors-mtp-1"}
PAIR_SECONDS = 600
PLAY_SECONDS = 7200
NETWORKS = tuple(map(ipaddress.ip_network, ("10.0.0.0/8","172.16.0.0/12","192.168.0.0/16","127.0.0.1/32")))


def require(ok):
    if not ok:
        raise ValueError("Invalid session")


def address(value):
    ip = ipaddress.IPv4Address(value)
    require(any(ip in net for net in NETWORKS))
    return str(ip)


def port(number):
    require(type(number) is int and 1024 <= number <= 65535)
    return number


def emit(**fields):
    print(json.dumps(fields), flush=True)


def read():
    line = sys.stdin.buffer.readline(8193)
    require(len(line) <= 8192 and line.endswith(b'\n'))
    return json.loads(line)


def encode(fields):
    return 'mirrors1.' + base64.urlsafe_b64encode(json.dumps(fields).encode()).decode()


def decode(code, kind):
    require(len(code) <= 4096 and code.startswith('mirrors1.'))
    info = json.loads(base64.b64decode(code[9:], altchars=b'-_', validate=True))
    require(info['kind'] == kind and time.time() < info['end'] <= time.time()+PAIR_SECONDS+15)
    return info


def fingerprint(cert):
    return hashlib.sha256(cert).hexdigest()


def identity(host):
    # Ephemeral keys stay in memory. No trust store or persistent certificate.
    key = ec.generate_private_key(ec.SECP256R1())
    name = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, 'Mirrors-'+os.urandom(12).hex())])
    now = dt.datetime.now(dt.timezone.utc)
    cert = (x509.CertificateBuilder().subject_name(name).issuer_name(name).public_key(key.public_key())
            .serial_number(x509.random_serial_number()).not_valid_before(now-dt.timedelta(seconds=30))
            .not_valid_after(now+dt.timedelta(seconds=PAIR_SECONDS)).sign(key, hashes.SHA256()))
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER if host else ssl.PROTOCOL_TLS_CLIENT)
    ctx.minimum_version = ssl.TLSVersion.TLSv1_3
    if not host:
        ctx.check_hostname = False  # exact certificate pin below
    ctx.verify_mode = ssl.CERT_REQUIRED
    fd = os.memfd_create('mirrors-session')
    try:
        pem = cert.public_bytes(serialization.Encoding.PEM)
        pem += key.private_bytes(serialization.Encoding.PEM,serialization.PrivateFormat.PKCS8,
                                 serialization.NoEncryption())
        os.write(fd,pem)
        ctx.load_cert_chain(f'/proc/self/fd/{fd}')
    finally:
        os.close(fd)
    return ctx,cert.public_bytes(serialization.Encoding.DER)


def trust(ctx, peer):
    der = base64.b64decode(peer['cert'],validate=True)
    ctx.load_verify_locations(cadata=der)
    return fingerprint(der)


def verify(writer, pin, end, profile):
    require(writer.get_extra_info('ssl_object').selected_alpn_protocol() == PROFILES[profile])
    actual = writer.get_extra_info('ssl_object').getpeercert(binary_form=True)
    require(time.time() < end and fingerprint(actual) == pin)


async def copy(reader, writer):
    while data := await reader.read(65536):
        writer.write(data)
        await writer.drain()


async def bridge(r1,w1,r2,w2):
    tasks = {asyncio.create_task(copy(r1,w2)),asyncio.create_task(copy(r2,w1))}
    try:
        await asyncio.wait(tasks, return_when=asyncio.FIRST_COMPLETED, timeout=PLAY_SECONDS)
    finally:
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
        w1.close()
        w2.close()


async def handshake(reader):
    # Accept only a Java login handshake (packet 0, next state 2), not a generic TCP request.
    packet = bytearray()
    async def varint():
        value = 0
        for shift in range(0,35,7):
            byte = (await reader.readexactly(1))[0]
            packet.append(byte)
            value |= (byte & 127) << shift
            if byte < 128:
                return value
        raise ValueError
    size = await varint()
    require(6 <= size <= 1024)
    start = len(packet)
    require(await varint() == 0 and await varint() > 0)
    length = await varint()
    require(0 < length <= 255)
    packet.extend(await reader.readexactly(length+2))
    require(await varint() == 2 and len(packet)-start == size)
    return packet


# Luanti MTP: src/network/mtp/internal.h. A two-byte length inside TLS
# preserves datagram boundaries. Neither peer supplies a forwarding address.
MAX_MTP = 1500


def mtp(data, server, initial=False):
    if not 8 <= len(data) <= MAX_MTP or data[:4] != bytes.fromhex("4f457403"):
        return False
    peer = int.from_bytes(data[4:6], 'big')
    if initial and peer != 0:
        return False
    if (peer == 1) != server or data[6] >= 3 or data[7] >= 4:
        return False
    return len(data) >= (9, 8, 15, 11)[data[7]]


async def receive_mtp(reader, server, initial=False):
    size = int.from_bytes(await reader.readexactly(2), 'big')
    require(8 <= size <= MAX_MTP)
    data = await reader.readexactly(size)
    require(mtp(data, server, initial))
    return data


async def send_mtp(writer, data):
    writer.write(len(data).to_bytes(2, 'big') + data)
    await writer.drain()


async def datagrams(sock, reader, writer, host):
    loop = asyncio.get_running_loop()

    async def upstream():
        while True:
            data = await asyncio.wait_for(loop.sock_recv(sock, MAX_MTP+1), 90)
            if mtp(data, host):
                await send_mtp(writer, data)

    async def downstream():
        while True:
            data = await asyncio.wait_for(receive_mtp(reader, not host), 90)
            await loop.sock_sendall(sock, data)

    emit(active=True)
    tasks = [asyncio.create_task(f()) for f in (upstream, downstream)]
    try:
        await asyncio.wait(tasks, timeout=PLAY_SECONDS, return_when=asyncio.FIRST_COMPLETED)
    finally:
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)


def local_udp():
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setblocking(False)
    sock.bind(('127.0.0.1', 0))
    return sock


async def join_luanti(remote, ctx, pin, end):
    loop = asyncio.get_running_loop()
    with local_udp() as sock:
        emit(connect='127.0.0.1:'+str(sock.getsockname()[1]))
        async with asyncio.timeout(max(0,end-time.time())):
            while True:
                data, addr = await loop.sock_recvfrom(sock, MAX_MTP+1)
                if addr[0]=='127.0.0.1' and mtp(data, False, initial=True):
                    break
        sock.connect(addr)  # Only this local game's source port may send more packets.
        async with asyncio.timeout(8):
            reader, writer = await asyncio.open_connection(*remote, ssl=ctx, server_hostname='mirrors')
        try:
            verify(writer, pin, end, 'luanti')
            await send_mtp(writer, data)
            await datagrams(sock, reader, writer, False)
        finally:
            writer.close()


async def approval(digits):
    loop = asyncio.get_running_loop()
    result = loop.create_future()

    def ready():
        loop.remove_reader(sys.stdin)
        if not result.done():
            result.set_result(True)

    loop.add_reader(sys.stdin, ready)
    try:
        await result
        require(read() == {"approve": digits})
    finally:
        loop.remove_reader(sys.stdin)


async def host_invite(bind, profile, end):
    # This first TLS connection exchanges public certificates only. It never
    # connects to a game. The existing game handshake still requires mutual TLS.
    ctx, cert = identity(True)
    ctx.verify_mode = ssl.CERT_NONE  # guest has no pre-shared certificate yet
    protocol = PROFILES[profile] + "-invite"
    ctx.set_alpn_protocols([protocol])
    ticket = secrets.token_bytes(32)
    pending = asyncio.get_running_loop().create_future()

    async def accept(reader, writer):
        try:
            async with asyncio.timeout(6):
                require(writer.get_extra_info("ssl_object").selected_alpn_protocol() == protocol)
                require(secrets.compare_digest(await reader.readexactly(32), ticket))
                size = int.from_bytes(await reader.readexactly(2), "big")
                require(0 < size <= 1024)
                guest = await reader.readexactly(size)
                x509.load_der_x509_certificate(guest)
                require(not pending.done() and time.time() < end)
                pending.set_result((writer, guest))
                return
        except (ValueError, OSError, asyncio.IncompleteReadError):
            writer.close()

    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
        listener.bind((bind, 0))
        listener.setblocking(False)
        listener.listen(4)
        number = listener.getsockname()[1]
        server = await asyncio.start_server(accept, sock=listener.dup(), ssl=ctx, ssl_handshake_timeout=5)
        emit(invite=encode(dict(kind="single", profile=profile, ip=bind, port=number, end=end,
                                cert=base64.b64encode(cert).decode(), ticket=ticket.hex())))
        try:
            writer, guest = await asyncio.wait_for(pending, max(0,end-time.time()))
        finally:
            server.close()
        try:
            digits = f"{secrets.randbelow(1000000):06d}"
            writer.write(digits.encode("ascii"))
            await writer.drain()
            emit(check=digits)
            await asyncio.wait_for(approval(digits), max(0,end-time.time()))
            require(time.time() < end and not writer.is_closing())
            peer = dict(profile=profile, end=end, cert=base64.b64encode(guest).decode())
            return peer, writer, listener.dup()
        except BaseException:
            writer.close()
            raise


async def guest_invite(code, profile, own):
    info = decode(code, "single")
    require(info['profile'] == profile)
    remote = address(info['ip']), port(info['port'])
    ticket = bytes.fromhex(info["ticket"])
    require(len(ticket)==32)
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    ctx.check_hostname = False
    pin = trust(ctx, info)
    ctx.minimum_version = ssl.TLSVersion.TLSv1_3
    protocol = PROFILES[profile] + "-invite"
    ctx.set_alpn_protocols([protocol])
    async with asyncio.timeout(8):
        reader, writer = await asyncio.open_connection(*remote, ssl=ctx, server_hostname='mirrors')
    try:
        tls = writer.get_extra_info('ssl_object')
        require(tls.selected_alpn_protocol()==protocol and fingerprint(tls.getpeercert(True))==pin)
        require(time.time() < info["end"])
        writer.write(ticket + len(own).to_bytes(2, 'big') + own)
        await writer.drain()
        async with asyncio.timeout(max(0,info["end"]-time.time())):
            digits = (await reader.readexactly(6)).decode('ascii')
            require(digits.isdigit())
            emit(check=digits)
            raw = await reader.readline()
            peer = decode(raw.decode('ascii').strip(), "host")
            require((peer['ip'],peer['port']) == remote and peer["end"] <= info["end"])
            return peer
    finally:
        writer.close()


def play_seconds(config):
    minutes = config.get("minutes",120)
    require(type(minutes) is int and minutes in (15,30,60,120))
    return minutes*60


async def run(config):
    host = config['role']=='host'
    require(host or config['role']=='guest')
    profile = config["profile"]
    require(profile in PROFILES)
    ctx, own = identity(host)
    ctx.set_alpn_protocols([PROFILES[profile]])
    own64 = base64.b64encode(own).decode()
    end = int(time.time())+PAIR_SECONDS
    mode = config.get("mode", "paired")
    require(mode in ("single", "paired"))
    channel = listener = None
    if host:
        bind = address(config['ip'])
        game = port(config['game'])
        if mode == "single":
            peer, channel, listener = await host_invite(bind, profile, end)
        else:
            peer = decode(config['peer'],'guest')
    else:
        if mode == "single":
            peer = await guest_invite(config['peer'], profile, own)
        else:
            emit(pair=encode(dict(kind='guest',profile=profile,cert=own64,end=end)))
            require(select.select([sys.stdin],[],[],PAIR_SECONDS)[0])
            peer = decode(read(),'host')
        require(peer['recipient']==fingerprint(own))
        bind = '127.0.0.1'
        remote = address(peer['ip']),port(peer['port'])
    require(peer['profile']==profile)
    pin = trust(ctx,peer)
    end = min(peer['end'],end)
    if not host and profile == "luanti":
        return await join_luanti(remote, ctx, pin, end)
    started, done = asyncio.Event(), asyncio.Event()

    async def accept(reader,writer):
        owner = False
        other = None
        try:
            async with asyncio.timeout(8) as limit:
                if host:
                    verify(writer,pin,end,profile)
                packet = (await receive_mtp(reader, False, initial=True)
                          if profile == 'luanti' else await handshake(reader))
                require(not started.is_set() and time.time()<end)
                owner = True
                started.set()
                server.close()
                if profile == 'luanti':
                    with local_udp() as sock:
                        sock.connect(('127.0.0.1',game))
                        await asyncio.get_running_loop().sock_sendall(sock,packet)
                        limit.reschedule(None)
                        await datagrams(sock,reader,writer,True)
                        return
                if host:
                    source,other = await asyncio.open_connection('127.0.0.1',game)
                else:
                    source,other = await asyncio.open_connection(*remote,ssl=ctx,server_hostname='mirrors')
                    verify(other,pin,end,profile)
                other.write(packet)
                await other.drain()
            emit(active=True)
            await bridge(reader,writer,source,other)
        except (OSError,ValueError,asyncio.IncompleteReadError):
            if owner:
                emit(error=True)
        finally:
            writer.close()
            if other:
                other.close()
            if owner:
                done.set()

    opts = dict(ssl=ctx,ssl_handshake_timeout=5) if host else {}
    endpoint = dict(sock=listener) if listener else dict(host=bind,port=0)
    server = await asyncio.start_server(accept,backlog=4,start_serving=False,**endpoint,**opts)
    async with server:
        await server.start_serving()
        local = server.sockets[0].getsockname()[1]
        if host:
            invite = encode(dict(kind='host',profile=profile,ip=bind,port=local,cert=own64,recipient=pin,end=end))
            if channel:
                channel.write(invite.encode('ascii')+b'\n')
                await channel.drain()
                channel.close()
                emit(approved=True)
            else:
                emit(invite=invite)
        else:
            emit(connect='127.0.0.1:'+str(local))
        await asyncio.wait_for(started.wait(),max(0,end-time.time()))
        await asyncio.wait_for(done.wait(),PLAY_SECONDS+10)


if __name__=='__main__':
    try:
        config = read()
        PLAY_SECONDS = play_seconds(config)
        asyncio.run(run(config))
    except Exception:
        emit(error=True)
        sys.exit(1)
