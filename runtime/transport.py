"""Linux mode definitions and process lifetime"""
import os
import re
import select
import socket
import subprocess
import sys
import time
from contextlib import ExitStack
from pathlib import Path

MODES = ('proxy','xray','sing','tun2proxy')


def password_bytes(password):
    if not isinstance(password,str) or not re.fullmatch('[a-f0-9]{32}',password):
        raise ValueError()
    return password.encode('ascii')


def protect(config,password):
    password_bytes(password)
    inbound=config['inbounds'][0]
    inbound['settings']={'auth':'password','accounts':[{'user':'up','pass':password}],'udp':False}


def receive(sock,count):
    data=b''
    while len(data)<count:
        chunk=sock.recv(count-len(data))
        if not chunk:
            raise ConnectionError()
        data+=chunk
    return data


def authenticate(sock,password=None):
    if password is None:
        sock.sendall(b'\x05\x01\x00')
        if receive(sock,2)!=b'\x05\x00':
            raise ConnectionError()
        return
    value=password_bytes(password)
    sock.sendall(b'\x05\x01\x02')
    if receive(sock,2)!=b'\x05\x02':
        raise ConnectionError()
    sock.sendall(b'\x01\x02up'+bytes([len(value)])+value)
    if receive(sock,2)!=b'\x01\x00':
        raise ConnectionError()


def configure(config, request):
    mode = request.get('mode','proxy')
    if mode not in MODES:
        raise ValueError()
    outbound=config['outbounds'][0]
    if request.get('mux') is True and outbound['protocol']!='hysteria':
        outbound['mux']=dict(enabled=True,concurrency=8)
    ip=request.get('ip','auto')
    if ip in ('IPv4','IPv6'):
        outbound['streamSettings']['sockopt']=dict(domainStrategy='Use'+ip)
    local = request.get('localDns') is True
    inbound = config['inbounds'][0]
    inbound['settings']['udp'] = mode != 'proxy' or request.get('udp') is True
    if request.get('localAuth') is True:
        if mode!='proxy' or request.get('udp') is True:
            raise ValueError()
        protect(config,request.get('sessionPassword'))
    elif request.get('localAuth',False) is not False or 'sessionPassword' in request:
        raise ValueError()
    if mode == 'xray':
        config['inbounds'].append(dict(protocol='tun',tag='up-tun',
                                        settings=dict(name='up0',MTU=1500)))
        if local:
            config['dns'] = dict(servers=['localhost'])
            config['outbounds'].append(dict(tag='resolver',protocol='dns',settings={}))
            config['routing'] = dict(rules=[dict(type='field',inboundTag=['up-tun'],
                                                  port='53',outboundTag='resolver')])
    return config


def sing_config(port,local):
    config = dict(log=dict(disabled=True),
                  inbounds=[dict(type='tun',interface_name='up0',
                                 address=['172.30.0.1/30'],mtu=1500,auto_route=False)],
                  outbounds=[dict(type='socks',server='127.0.0.1',server_port=port,
                                  version='5',tag='up')])
    if local:
        config['dns'] = dict(servers=[dict(type='local',tag='local')])
        config['route'] = dict(rules=[dict(port=53,action='hijack-dns')])
    return config


def attached(pid):
    try:
        for fd in Path('/proc',str(pid),'fdinfo').iterdir():
            try:
                if any(line.split()==['iff:', 'up0'] for line in fd.read_text().splitlines()):
                    return True
            except OSError:
                continue
    except OSError:
        pass
    return False


def stop(child):
    if child.poll() is None:
        child.terminate()
        try:
            child.wait(2)
        except subprocess.TimeoutExpired:
            child.kill()
            child.wait()


def spawn(stack,argv,fds=()):
    child = subprocess.Popen(argv,stdin=subprocess.DEVNULL,stdout=subprocess.DEVNULL,
                             stderr=subprocess.DEVNULL,pass_fds=fds)
    stack.callback(stop,child)
    return child


def handshake(child,address,cancellable=False,password=None):
    deadline=time.monotonic()+6
    while time.monotonic()<deadline and child.poll() is None:
        if cancellable and select.select([sys.stdin],[],[],0)[0]:
            return False
        try:
            with socket.create_connection(address,.25) as client:
                authenticate(client,password)
                return child.poll() is None
        except OSError:
            pass
        time.sleep(.05)
    return False


def check_startup(candidate,config,config_file):
    with ExitStack() as stack:
        path,fd=stack.enter_context(config_file(config,candidate.parent))
        child=spawn(stack,[candidate,'run','-c',path],(fd,))
        if not handshake(child,('127.0.0.1',config['inbounds'][0]['port'])):
            raise ValueError('Core did not answer on loopback')


def run(request,core,config,config_file):
    mode = request.get('mode','proxy')
    address = ('127.0.0.1',request['port'])
    local = request.get('localDns') is True
    if mode != 'proxy':
        if not os.access('/dev/net/tun',os.R_OK|os.W_OK) or not Path('/sys/class/net/up0/tun_flags').exists():
            return 5
        if not int(Path('/sys/class/net/up0/flags').read_text(),16)&1:
            return 5
    with socket.socket() as test:
        test.bind(address)
    with ExitStack() as stack:
        path,fd = stack.enter_context(config_file(config,core.parent))
        primary = spawn(stack,[core,'run','-c',path],(fd,))
        if not handshake(primary,address,cancellable=True,password=request.get('sessionPassword')):
            return 4
        bridge = primary
        if mode in ('sing','tun2proxy'):
            name = 'sing-box' if mode=='sing' else 'tun2proxy-bin'
            binary = core.with_name(name)
            if not os.access(binary,os.X_OK):
                return 6
            if mode=='sing':
                path,fd = stack.enter_context(config_file(sing_config(address[1],local),core.parent))
                bridge = spawn(stack,[binary,'run','-c',path],(fd,))
            else:
                bridge = spawn(stack,[binary,'--tun','up0','--proxy','socks5://127.0.0.1:'+str(address[1]),
                                      '--dns','direct' if local else 'virtual'])
        if mode!='proxy':
            for _ in range(60):
                if select.select([sys.stdin],[],[],0)[0]:
                    return 0
                if bridge.poll() is not None:
                    return 5
                if attached(bridge.pid):
                    break
                time.sleep(.08)
            else:
                return 5
        if primary.poll() is not None:
            return 4
        print('ready',flush=True)
        while primary.poll() is None and bridge.poll() is None:
            if select.select([sys.stdin],[],[],.3)[0]:
                return 0
            if mode!='proxy' and not attached(bridge.pid):
                return 5
        return 4
