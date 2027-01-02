"""Subscription transport on isolated loopback HTTPS endpoints"""
import http.server
from pathlib import Path
import ssl
import subprocess
import sys
import tempfile
import threading
from contextlib import ExitStack


def check(binary):
    with ExitStack() as stack:
        tmp=Path(stack.enter_context(tempfile.TemporaryDirectory()))
        cert=tmp/'cert.pem'
        key=tmp/'key.pem'
        subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes',
                        '-keyout',key,'-out',cert,'-days','1','-subj','/CN=localhost',
                        '-addext','subjectAltName=IP:127.0.0.1'],check=True,capture_output=True)
        tls=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        tls.load_cert_chain(cert,key)
        observed=[]

        class Endpoint(http.server.BaseHTTPRequestHandler):
            def log_message(self,*args):
                pass

            def do_GET(self):
                observed.append((self.server.server_port,self.path,self.headers.get('Cookie'),
                                 self.headers.get('Authorization'),self.headers.get('Referer')))
                if self.path=='/cross':
                    self.send_response(302)
                    self.send_header('Location',f'https://127.0.0.1:{second.server_port}/target')
                    self.end_headers()
                elif self.path=='/long':
                    self.send_response(200)
                    self.send_header('Content-Length',str(4*1024*1024+1))
                    self.end_headers()
                elif self.path in ('/expired','/limited'):
                    self.send_response(403 if self.path=='/expired' else 429)
                    self.end_headers()
                elif self.path in ('/latency','/html'):
                    body=b'<html>Subscription page</html>'
                    if self.path=='/latency':
                        body='\n'.join(f'trojan://sample@127.0.0.1:{self.server.server_port}#Host{i}' for i in range(10)).encode()
                    self.send_response(200)
                    self.send_header('Content-Length',str(len(body)))
                    self.end_headers()
                    self.wfile.write(body)
                elif self.path=='/same':
                    self.send_response(302)
                    self.send_header('Location','/ok')
                    self.end_headers()
                else:
                    body=b'trojan://sample@example.org:443#Demo'
                    self.send_response(200)
                    self.send_header('Profile-Title','base64:VGVzdCBGZWVk')
                    self.send_header('Subscription-Userinfo','upload=100; download=300; total=1000; expire=1804377600')
                    self.send_header('Announce','base64:U2FmZSB0ZXh0')
                    self.send_header('Profile-Update-Interval','6')
                    self.send_header('Set-Cookie','session=test; Secure')
                    self.send_header('Content-Length',str(len(body)))
                    self.end_headers()
                    self.wfile.write(body)

        def server():
            httpd=stack.enter_context(http.server.ThreadingHTTPServer(('127.0.0.1',0),Endpoint))
            httpd.socket=tls.wrap_socket(httpd.socket,server_side=True)
            threading.Thread(target=httpd.serve_forever,args=(.05,),daemon=True).start()
            stack.callback(httpd.shutdown)
            return httpd

        first,second=server(),server()
        result=subprocess.run([binary,'--local-https',str(first.server_port),cert],
                              timeout=26,capture_output=True)
        if result.returncode:
            print(result.stderr.decode(errors='replace')[-600:],file=sys.stderr)
            raise RuntimeError('Subscription transport check failed')
        if observed!=[(first.server_port,path,None,None,None) for path in ('/ok','/same','/ok','/cross','/long','/expired','/limited','/html','/other','/latency')]:
            raise RuntimeError('Unexpected URL or request metadata')
        print('Local HTTPS trust, cookies, redirect and size checks passed')


if __name__=='__main__':
    check(Path(sys.argv[1]).resolve())
