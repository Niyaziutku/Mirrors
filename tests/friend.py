"""Loopback only. Two real peers, a fake Java endpoint and negative invitation tests."""
import base64
import json
import select
import socket
import subprocess
import sys
import time
from contextlib import ExitStack

def send(child,data):
    child.stdin.write(json.dumps(data)+'\n')
    child.stdin.flush()


def receive(child):
    assert select.select([child.stdout],[],[],5)[0]
    return json.loads(child.stdout.readline())


def start(role,**options):
    child=stack.enter_context(subprocess.Popen([sys.executable,'-IB','friend.py'],
                                text=True,stdin=subprocess.PIPE,stdout=subprocess.PIPE))
    stack.callback(child.kill)
    send(child,dict(role=role,**options))
    return child


def details(code):
    return json.loads(base64.urlsafe_b64decode(code[9:]))


def encode(info):
    return 'mirrors1.'+base64.urlsafe_b64encode(json.dumps(info).encode()).decode()


with ExitStack() as stack:
    game=stack.enter_context(socket.socket())
    game.bind(('127.0.0.1',0))
    game.listen(1)
    game.settimeout(4)
    port=game.getsockname()[1]
    guest=start('guest')
    pair=receive(guest)['pair']
    for bad in ('invalid',encode(details(pair)|dict(end=int(time.time())-1))):
        host=start('host',ip='127.0.0.1',game=port,peer=bad)
        assert receive(host)=={'error':True} and host.wait(3)==1
    host=start('host',ip='127.0.0.1',game=port,peer=pair)
    invite=receive(host)['invite']
    intruder=start('guest')
    receive(intruder)
    send(intruder,invite)
    assert receive(intruder)=={'error':True} and intruder.wait(3)==1
    remote=('127.0.0.1',details(invite)['port'])
    with socket.create_connection(remote,timeout=2) as plain:
        plain.sendall(b'untrusted')
    assert not select.select([game],[],[],0.2)[0]
    send(guest,invite)
    local=('127.0.0.1',int(receive(guest)['connect'].split(':')[1]))
    with socket.create_connection(local,timeout=3) as sock:
        packet=bytes([7,0,47,1,65,99,221,2])
        sock.sendall(packet+b'hello')
        client,_=game.accept()
        with client,client.makefile('rb') as stream:
            client.settimeout(3)
            assert stream.read(13)==packet+b'hello'
            client.sendall(b'world')
            assert sock.recv(5)==b'world'
            assert receive(guest)==receive(host)=={'active':True}
    assert guest.wait(4)==host.wait(4)==0
    for addr in (local,remote):
        with socket.socket() as s:assert s.connect_ex(addr)!=0
print("PASS two TLS peers, Java handshake, duplex, expiry, wrong guest, unauthenticated peer and cleanup")
