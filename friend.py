"""One explicitly paired Minecraft Java session. JSON lines over the launcher's pipes."""
import asyncio
import base64
import datetime as dt
import hashlib
import ipaddress
import json
import os
import select
import ssl
import sys
import time

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.x509.oid import NameOID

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


def verify(writer, pin, end):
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


async def run(config):
    host = config['role']=='host'
    require(host or config['role']=='guest')
    ctx, own = identity(host)
    own64 = base64.b64encode(own).decode()
    end = int(time.time())+PAIR_SECONDS
    if host:
        peer = decode(config['peer'],'guest')
        bind = address(config['ip'])
        game = port(config['game'])
    else:
        emit(pair=encode(dict(kind='guest',cert=own64,end=end)))
        require(select.select([sys.stdin],[],[],PAIR_SECONDS)[0])
        peer = decode(read(),'host')
        require(peer['recipient']==fingerprint(own))
        bind = '127.0.0.1'
        remote = address(peer['ip']),port(peer['port'])
    pin = trust(ctx,peer)
    end = min(peer['end'],end)
    started, done = asyncio.Event(), asyncio.Event()

    async def accept(reader,writer):
        owner = False
        other = None
        try:
            async with asyncio.timeout(8):
                if host:
                    verify(writer,pin,end)
                packet = await handshake(reader)
                require(not started.is_set() and time.time()<end)
                owner = True
                started.set()
                server.close()
                if host:
                    source,other = await asyncio.open_connection('127.0.0.1',game)
                else:
                    source,other = await asyncio.open_connection(*remote,ssl=ctx,server_hostname='mirrors')
                    verify(other,pin,end)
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
    server = await asyncio.start_server(accept,bind,0,backlog=4,start_serving=False,**opts)
    async with server:
        await server.start_serving()
        local = server.sockets[0].getsockname()[1]
        if host:
            emit(invite=encode(dict(kind='host',ip=bind,port=local,cert=own64,recipient=pin,end=end)))
        else:
            emit(connect='127.0.0.1:'+str(local))
        await asyncio.wait_for(started.wait(),max(0,end-time.time()))
        await asyncio.wait_for(done.wait(),PLAY_SECONDS+10)


if __name__=='__main__':
    try:
        asyncio.run(run(read()))
    except Exception:
        emit(error=True)
        sys.exit(1)
