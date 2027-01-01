"""One explicit public IPv4 check"""
import http.client
import ipaddress
import socket
import ssl
import sys

HOST='api.ipify.org'


def receive(sock,count):
    data=b''
    while len(data)<count:
        chunk=sock.recv(count-len(data))
        if not chunk:
            raise ConnectionError()
        data+=chunk
    return data


def connect_proxy(sock):
    sock.sendall(b'\x05\x01\x00')
    if receive(sock,2)!=b'\x05\x00':
        raise ConnectionError()
    host=HOST.encode('ascii')
    sock.sendall(b'\x05\x01\x00\x03'+bytes([len(host)])+host+b'\x01\xbb')
    header=receive(sock,4)
    if header[:3]!=b'\x05\x00\x00':
        raise ConnectionError()
    length=receive(sock,1)[0] if header[3]==3 else {1:4,4:16}[header[3]]
    receive(sock,length+2)


def parse_address(body):
    address=ipaddress.IPv4Address(body.decode('ascii').strip())
    if not address.is_global or address.is_multicast or address.is_reserved:
        raise ValueError()
    return str(address)


def check(port):
    if port is not None and not 1024<=port<=65535:
        raise ValueError()
    peer=(HOST,443) if port is None else ('127.0.0.1',port)
    context=ssl.create_default_context()
    with socket.create_connection(peer,timeout=8) as sock:
        if port is not None:
            connect_proxy(sock)
        with context.wrap_socket(sock,server_hostname=HOST) as tls:
            tls.sendall(f'GET / HTTP/1.1\r\nHost: {HOST}\r\nConnection: close\r\n\r\n'.encode('ascii'))
            with http.client.HTTPResponse(tls) as response:
                response.begin()
                if response.status!=200:
                    raise ValueError()
                body=response.read(33)
                if len(body)>32:
                    raise ValueError()
                return parse_address(body)


if __name__=='__main__':
    try:
        if len(sys.argv)!=2:
            sys.exit(2)
        print(check(None if sys.argv[1]=='direct' else int(sys.argv[1])))
    except Exception:
        sys.exit(1)
