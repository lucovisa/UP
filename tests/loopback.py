"""Exercise the release binary without contacting an external proxy"""
import secrets
import socket
import struct
import sys
import tempfile
import time
from pathlib import Path
from contextlib import ExitStack

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'runtime'))
import engine
import transport


def listen():
    sock=socket.socket()
    sock.bind(('127.0.0.1',0))
    sock.listen()
    sock.settimeout(6)
    return sock


def receive(sock,n):
    data=b''
    while len(data)<n:
        chunk=sock.recv(n-len(data))
        if not chunk:
            raise ConnectionError()
        data+=chunk
    return data


def connect(port,proc):
    for _ in range(100):
        if proc.poll() is not None:
            raise RuntimeError('Test core exited')
        try:
            return socket.create_connection(('127.0.0.1',port),5)
        except ConnectionRefusedError:
            time.sleep(.05)
    raise TimeoutError()


def main(binary):
    with ExitStack() as stack:
        tmp=stack.enter_context(tempfile.TemporaryDirectory())
        endpoint=stack.enter_context(listen())
        target_port=endpoint.getsockname()[1]
        with listen() as a,listen() as b:
            front=a.getsockname()[1]
            relay=b.getsockname()[1]
        password=secrets.token_hex(18)
        # Allow only the local test endpoint
        firewall=[
            dict(action='allow',network='tcp',ip=['127.0.0.1/32'],port=target_port),
            dict(action='block'),
        ]
        server=dict(log=dict(loglevel='none'),
                    inbounds=[dict(listen='127.0.0.1',port=relay,protocol='shadowsocks',
                                   settings=dict(method='aes-128-gcm',password=password,network='tcp'))],
                    outbounds=[dict(protocol='freedom',settings=dict(firewall=firewall))])
        client=engine.profile(f'ss://aes-128-gcm:{password}@127.0.0.1:{relay}',front)
        def run(cfg):
            path,fd=stack.enter_context(engine.config_file(cfg,tmp))
            return transport.spawn(stack,[binary,'run','-c',path],(fd,))
        backend=run(server)
        connect(relay,backend).close()
        proxy=run(engine.checked_config(binary,client,diagnose=True))
        sock=stack.enter_context(connect(front,proxy))
        sock.sendall(b'\x05\x01\x00')
        assert receive(sock,2)==b'\x05\x00'
        sock.sendall(b'\x05\x01\x00\x01\x7f\x00\x00\x01'+struct.pack('!H',target_port))
        header=receive(sock,4)
        assert header[:2]==b'\x05\x00'
        receive(sock, {1:4,4:16}[header[3]]+2)
        marker=secrets.token_bytes(48)
        sock.sendall(marker)
        peer=stack.enter_context(endpoint.accept()[0])
        peer.settimeout(5)
        assert receive(peer,len(marker))==marker
        peer.sendall(marker[::-1])
        assert receive(sock,len(marker))==marker[::-1]
    print('Local round trip through two Xray instances passed')


if __name__=='__main__':
    main(Path(sys.argv[1]).resolve())
