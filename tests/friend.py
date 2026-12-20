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


def start(role,profile='java',**options):
    child=stack.enter_context(subprocess.Popen([sys.executable,'-IB','friend.py'],
                                text=True,stdin=subprocess.PIPE,stdout=subprocess.PIPE))
    stack.callback(child.kill)
    send(child,dict(role=role,profile=profile,**options))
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
    for bad in (0, -1, 121, True, '15'):
        peer=start('guest',minutes=bad)
        assert receive(peer)=={'error':True} and peer.wait(3)==1
    guest=start('guest',minutes=15)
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

with ExitStack() as stack:
    def udp():
        sock=stack.enter_context(socket.socket(socket.AF_INET,socket.SOCK_DGRAM))
        sock.bind(('127.0.0.1',0))
        sock.settimeout(3)
        return sock

    server,player,other=udp(),udp(),udp()
    guest=start('guest','luanti')
    pair=receive(guest)['pair']
    host_options=dict(ip='127.0.0.1',game=server.getsockname()[1],peer=pair)
    for profile in ('java','generic'):
        wrong=start('host',profile,**host_options)
        assert receive(wrong)=={'error':True} and wrong.wait(3)==1
    host=start('host','luanti',**host_options)
    invite=receive(host)['invite']
    send(guest,invite)
    local=('127.0.0.1',int(receive(guest)['connect'].split(':')[1]))
    first=bytes.fromhex('4f457403 0000 00 03 ffde 01')
    reply=bytes.fromhex('4f457403 0001 00 00 01 0002')
    later=bytes.fromhex('4f457403 0002 01 01 1020')
    for data in (b'other game',first+b'x'*1500,reply,later,first[:7]):
        player.sendto(data,local)
    assert not select.select([server],[],[],0.2)[0]
    player.sendto(first,local)
    data,addr=server.recvfrom(2048)
    assert data==first and addr[0]=='127.0.0.1'
    assert receive(guest)==receive(host)=={'active':True}
    other.sendto(reply,addr)
    server.sendto(later,addr)
    other.sendto(later,local)
    player.sendto(b'wrong game',local)
    assert not select.select([server,player],[],[],0.2)[0]
    server.sendto(reply,addr)
    assert player.recv(2048)==reply
    for data in (later,later+b'x'):
        player.sendto(data,local)
    assert [server.recv(2048),server.recv(2048)]==[later,later+b'x']
    guest.terminate()
    guest.wait(3)
    assert host.wait(4)==0
    for bound in (local,addr):
        with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as s:
            s.bind(bound)
print("PASS Luanti MTP fixture, UDP boundaries, profile mismatch, packet rejection, endpoint pinning and shutdown")

with ExitStack() as stack:
    game=stack.enter_context(socket.socket())
    game.bind(('127.0.0.1',0))
    game.listen(1)
    game.settimeout(4)
    cfg=dict(mode='single',ip='127.0.0.1',game=game.getsockname()[1])

    def single():
        host=start('host',**cfg)
        invite=receive(host)['invite']
        assert details(invite)['kind']=='single'
        return host,invite

    def request(host,invite):
        guest=start('guest',mode='single',peer=invite)
        digits=receive(host)['check']
        assert len(digits)==6 and receive(guest)=={'check':digits}
        assert not select.select([game,guest.stdout],[],[],0.1)[0]
        return guest,digits

    host,invite=single()
    for change in (dict(ticket='00'*32),dict(end=int(time.time())-2),dict(profile='luanti')):
        bad=start('guest',mode='single',peer=encode(details(invite)|change))
        assert receive(bad)=={'error':True} and bad.wait(3)==1
    guest,digits=request(host,invite)
    send(host,{'approve':'wrong'})
    assert host.wait(4)==1 and guest.wait(4)==1
    assert not select.select([game],[],[],0.1)[0]

    host,invite=single()
    guest,digits=request(host,invite)
    send(host,{'approve':digits})
    assert receive(host)=={'approved':True}
    local=('127.0.0.1',int(receive(guest)['connect'].split(':')[1]))
    replay=start('guest',mode='single',peer=invite)
    assert receive(replay)=={'error':True} and replay.wait(3)==1
    with socket.create_connection(local,timeout=3) as sock:
        sock.sendall(packet)
        client,_=game.accept()
        with client:
            client.settimeout(3)
            assert client.recv(8)==packet
            client.sendall(b'ok')
            assert sock.recv(2)==b'ok'
    assert guest.wait(4)==host.wait(4)==0

    server,player=udp(),udp()
    host=start('host','luanti',mode='single',ip='127.0.0.1',game=server.getsockname()[1])
    guest=start('guest','luanti',mode='single',peer=receive(host)['invite'])
    check=receive(host)['check']
    assert receive(guest)['check']==check
    send(host,{'approve':check})
    assert receive(host)['approved']
    player.sendto(first,('127.0.0.1',int(receive(guest)['connect'].split(':')[1])))
    data,addr=server.recvfrom(1024)
    assert data==first
    server.sendto(reply,addr)
    assert player.recv(1024)==reply
    host.terminate()
    host.wait(4)
    assert guest.wait(4)==0
print("PASS single invite TCP + UDP, explicit approval, no pre-approval forwarding, wrong/expired/replayed code")
