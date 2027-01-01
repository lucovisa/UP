"""Local HTTPS check through the release core"""
from contextlib import ExitStack
from pathlib import Path
import socket
import ssl
import subprocess
import sys
import tempfile
import threading
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'runtime'))
import engine
import ip_check
import transport


def main(binary):
    with ExitStack() as stack:
        tmp=Path(stack.enter_context(tempfile.TemporaryDirectory()))
        cert=tmp/'cert.pem'
        key=tmp/'key.pem'
        subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes',
                        '-keyout',key,'-out',cert,'-days','1','-subj','/CN=localhost',
                        '-addext','subjectAltName=DNS:localhost'],check=True,stderr=subprocess.DEVNULL)
        server=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        server.load_cert_chain(cert,key)
        client=ssl.create_default_context(cafile=str(cert))
        listener=stack.enter_context(socket.socket())
        listener.bind(('127.0.0.1',0))
        listener.listen()
        listener.settimeout(6)
        with socket.socket() as reserve:
            reserve.bind(('127.0.0.1',0))
            port=reserve.getsockname()[1]
        destination='127.0.0.1:'+str(listener.getsockname()[1])
        config=dict(log=dict(loglevel='none'),
                    inbounds=[dict(listen='127.0.0.1',port=port,protocol='socks',settings=dict(auth='noauth'))],
                    outbounds=[dict(protocol='freedom',settings=dict(redirect=destination))])
        path,fd=stack.enter_context(engine.config_file(config,tmp))
        proc=transport.spawn(stack,[binary,'run','-c',path],(fd,))
        if not transport.handshake(proc,('127.0.0.1',port)):
            raise RuntimeError('No local listener')

        def respond():
            with listener.accept()[0] as raw:
                raw.settimeout(5)
                with server.wrap_socket(raw,server_side=True) as tls:
                    query=b''
                    while b'\r\n\r\n' not in query:
                        chunk=tls.recv(1024)
                        if not chunk or len(query)>2048:
                            raise ValueError()
                        query+=chunk
                    if query!=b'GET / HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n':
                        raise ValueError()
                    tls.sendall(b'HTTP/1.1 200 OK\r\nContent-Length: 7\r\n\r\n8.8.8.8')

        worker=threading.Thread(target=respond,daemon=True)
        worker.start()
        with patch.object(ip_check,'HOST','localhost'),patch.object(ssl,'create_default_context',return_value=client):
            if ip_check.check(port)!='8.8.8.8':
                raise ValueError()
        worker.join(timeout=5)
        if worker.is_alive():
            raise TimeoutError()
    print('Local TLS address check via Xray passed')


if __name__=='__main__':
    main(Path(sys.argv[1]).resolve())
