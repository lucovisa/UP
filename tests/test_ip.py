import io
import sys
import unittest
from pathlib import Path
from unittest.mock import patch,MagicMock

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'runtime'))
import ip_check as ip


class IpTest(unittest.TestCase):
    def test_only_public_ipv4(self):
        self.assertEqual(ip.parse_address(b'8.8.8.8\n'),'8.8.8.8')
        for raw in [b'127.0.0.1',b'192.168.9.9',b'::1',b'224.1.1.1',b'8.8.8.8\ntoken',b'']:
            with self.assertRaises(ValueError):
                ip.parse_address(raw)

    def test_no_direct_retry(self):
        with patch.object(ip.socket,'create_connection',side_effect=ConnectionRefusedError) as dial:
            with self.assertRaises(ConnectionRefusedError):
                ip.check(10808)
            dial.assert_called_once_with(('127.0.0.1',10808),timeout=8)
        with patch.object(ip.socket,'create_connection') as dial:
            for port in [-1,0,65536]:
                with self.assertRaises(ValueError):
                    ip.check(port)
            dial.assert_not_called()

    def test_proxy_resolves_hostname(self):
        reply=io.BytesIO(b'\x05\x00\x05\x00\x00\x01'+bytes(6))
        with patch.object(ip.socket,'create_connection') as dial,patch.object(ip.ssl,'create_default_context') as context:
            sock=dial.return_value.__enter__.return_value
            sock.recv.side_effect=lambda n:reply.read(1)
            wrap=context.return_value.wrap_socket
            tls=wrap.return_value.__enter__.return_value
            tls.makefile.return_value=io.BytesIO(b'HTTP/1.1 200 OK\r\nContent-Length: 7\r\n\r\n8.8.8.8')
            self.assertEqual(ip.check(10808),'8.8.8.8')
            dial.assert_called_once_with(('127.0.0.1',10808),timeout=8)
            sock.sendall.assert_called_with(b'\x05\x01\x00\x03\x0dapi.ipify.org\x01\xbb')
            wrap.assert_called_once_with(sock,server_hostname='api.ipify.org')

    def test_reject_proxy_denial(self):
        sock=MagicMock()
        sock.recv.side_effect=[b'\x05\x00',b'\x05\x02\x00\x01']
        with self.assertRaises(ConnectionError):
            ip.connect_proxy(sock)

    def test_no_redirect(self):
        with patch.object(ip.socket,'create_connection') as dial,patch.object(ip.ssl,'create_default_context') as context:
            tls=context.return_value.wrap_socket.return_value.__enter__.return_value
            tls.makefile.return_value=io.BytesIO(b'HTTP/1.1 302 Found\r\nLocation: https://example.org/\r\n\r\n')
            with self.assertRaises(ValueError):
                ip.check(None)
            dial.assert_called_once_with(('api.ipify.org',443),timeout=8)


if __name__=='__main__':
    unittest.main()
