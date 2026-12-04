#!/usr/bin/env python3
"""Contract tests, exclusively against a loopback HTTP server. No real accounts."""
import base64
import importlib.util
import json
from pathlib import Path
import tempfile
import threading
import time
import unittest
import urllib.parse
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import padding, rsa

spec = importlib.util.spec_from_file_location('queryai', Path(__file__).resolve().parents[1] / 'src/queryai.py')
ai = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ai)


class Contract(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.events, self.requests = [], []
        self.mode = 'ok'
        self.nonce = ''
        self.private = rsa.generate_private_key(public_exponent=65537, key_size=2048)
        test = self
        class Server(BaseHTTPRequestHandler):
            def log_message(self, *args): pass
            def do_GET(self): self.respond()
            def do_POST(self): self.respond()
            def respond(self):
                body = self.rfile.read(int(self.headers.get('Content-Length', 0)))
                test.requests.append((self.path, dict(self.headers), body))
                path = self.path.split('?')[0]
                status, result, stream = 200, {}, None
                if path.endswith('openid-configuration'):
                    result = {'jwks_uri': ai.AUTH + '/jwks', 'revocation_endpoint': ai.AUTH + '/revoke'}
                elif path == '/jwks':
                    numbers = test.private.public_key().public_numbers()
                    enc = lambda n: ai.b64(n.to_bytes((n.bit_length() + 7) // 8, 'big'))
                    result = {'keys': [{'kty': 'RSA', 'kid': 'test', 'n': enc(numbers.n), 'e': enc(numbers.e)}]}
                elif path.endswith('/oauth/token'):
                    form = urllib.parse.parse_qs(body.decode())
                    test.assertEqual(form['client_id'], ['oaiapp_test'])
                    result = {'access_token': 'secret-access', 'refresh_token': 'secret-refresh', 'token_type': 'Bearer',
                              'scope': ai.SCOPE, 'expires_in': 3600,
                              'id_token': test.jwt(test.nonce)}
                elif path == '/v1/models':
                    result = {'models': [{'slug': 'test-model', 'display_name': 'Modelo de prueba', 'visibility': 'list'},
                                         {'slug': 'hidden', 'visibility': 'hidden'}]}
                elif path == '/v1beta/models':
                    result = {'models': [{'name': 'models/gemini-test', 'displayName': 'Gemini test', 'supportedGenerationMethods': ['generateContent']}]}
                elif path == '/v1/responses':
                    if test.mode == 'httpquota':
                        status, result = 429, {'error': {'code': 'subscription_sharing_usage_limit_exceeded', 'message': 'secret-access'}}
                    else:
                        events = [{'type': 'response.output_text.delta', 'delta': 'Hola '}, {'type': 'response.output_text.delta', 'delta': 'mundo'}]
                        if test.mode == 'quota':
                            events += [{'type': 'response.failed', 'response': {'error': {'code': 'subscription_sharing_usage_limit_exceeded'}}}]
                        elif test.mode != 'interrupted':
                            events += [{'type': 'response.completed'}]
                        stream = events
                elif ':streamGenerateContent' in path:
                    stream = [{'candidates': [{'content': {'parts': [{'text': 'Gemini '}]}}]},
                              {'candidates': [{'content': {'parts': [{'text': 'listo'}]}, 'finishReason': 'STOP'}]}]
                elif path != '/revoke':
                    status = 404
                self.send_response(status)
                self.send_header('Content-Type', 'text/event-stream' if stream else 'application/json')
                self.end_headers()
                if stream:
                    for event in stream:
                        self.wfile.write(('data: ' + json.dumps(event) + '\n\n').encode())
                        self.wfile.flush()
                else:
                    self.wfile.write(json.dumps(result).encode())
        self.server = ThreadingHTTPServer(('127.0.0.1', 0), Server)
        self.thread = threading.Thread(target=self.server.serve_forever, daemon=True)
        self.thread.start()
        class LocalOpener:
            def open(local, request, timeout):
                url = urllib.parse.urlsplit(request.full_url)
                test.assertIn(url.netloc, ('auth.openai.com', 'api.openai.com', 'generativelanguage.googleapis.com'))
                replacement = 'http://127.0.0.1:%s%s' % (test.server.server_port, url.path)
                if url.query: replacement += '?' + url.query
                return urllib.request.urlopen(urllib.request.Request(replacement, request.data, dict(request.header_items())), timeout=timeout)
        self.client = ai.Client(Path(self.temp.name) / 'ai', self.output, LocalOpener())

    def tearDown(self):
        self.client.lock.close()
        self.server.shutdown()
        self.server.server_close()
        self.temp.cleanup()

    def jwt(self, nonce, **overrides):
        claims = dict(iss=ai.AUTH, aud='oaiapp_test', sub='test-user', email='test@example.invalid', exp=time.time() + 3600, nonce=nonce)
        claims.update(overrides)
        header = ai.b64(json.dumps({'alg': 'RS256', 'kid': 'test'}).encode())
        body = ai.b64(json.dumps(claims).encode())
        signed = (header + '.' + body).encode()
        return header + '.' + body + '.' + ai.b64(self.private.sign(signed, padding.PKCS1v15(), hashes.SHA256()))

    def output(self, event, **values):
        self.events.append(dict(event=event, **values))
        if event == 'browser':
            url = urllib.parse.urlsplit(values['url'])
            self.assertEqual(url.netloc, 'auth.openai.com')
            params = urllib.parse.parse_qs(url.query)
            self.nonce = params['nonce'][0]
            self.assertEqual(params['code_challenge_method'], ['S256'])
            self.assertEqual(params['ext_agent_host_id'], [self.client.data['host']])
            callback = params['redirect_uri'][0] + '?' + urllib.parse.urlencode(dict(state=params['state'][0], code='test-code', client_id='oaiapp_test'))
            threading.Thread(target=lambda: urllib.request.urlopen(callback).read(), daemon=True).start()

    def connect(self):
        self.client.handle({'action': 'signin', 'provider': 'OpenAI'})
        self.assertFalse([e for e in self.events if e['event'] == 'error'])
        self.assertTrue(self.client.account().get('access_token'))
        self.events.clear()

    def send(self, provider='OpenAI'):
        self.client.handle(dict(action='send', provider=provider, model='test-model' if provider == 'OpenAI' else 'gemini-test',
                                noExtraCostConfirmed=True, messages=[{'authorIsUser': True, 'body': 'Primera pregunta',
                                'attachments': [{'page': 2, 'text': 'Cita', 'image': 'data:image/png;base64,' + base64.b64encode(b'\x89PNG\r\n\x1a\nfixture').decode()}]},
                                {'authorIsUser': False, 'body': 'Respuesta anterior'}, {'authorIsUser': True, 'body': 'Segunda pregunta'}]))

    def test_oauth_stream_history_credentials_refresh_disconnect(self):
        self.connect()
        self.assertEqual(self.client.path.stat().st_mode & 0o777, 0o600)
        self.assertEqual(self.client.root.stat().st_mode & 0o777, 0o700)
        self.assertEqual([m['model'] for m in self.client.models], ['test-model'])
        self.send()
        self.assertEqual([e['text'] for e in self.events if e['event'] == 'completed'], ['Hola mundo'])
        path, headers, raw = next(r for r in self.requests if r[0] == '/v1/responses')
        body = json.loads(raw)
        self.assertFalse(body['store']); self.assertTrue(body['stream'])
        self.assertEqual(len(body['input']), 3)
        self.assertEqual(body['input'][0]['content'][1]['type'], 'input_image')
        self.assertEqual(body['input'][1]['content'][0]['type'], 'output_text')
        self.client.account()['expires_at'] = 0
        self.client.access()
        self.assertGreater(self.client.account()['expires_at'], time.time())
        host = self.client.data['host']
        self.client.disconnect('OpenAI')
        self.assertNotIn('access_token', self.client.account())
        self.assertEqual(self.client.data['host'], host)
        self.assertEqual(self.client.account()['client_id'], 'oaiapp_test')
        self.assertNotIn('secret-access', json.dumps(self.events))

    def test_quota_midstream_stops_future_requests_without_paid_fallback(self):
        self.connect()
        self.mode = 'quota'
        self.send()
        self.assertFalse(any(e['event'] == 'completed' for e in self.events))
        self.assertIn('OpenAI', self.client.blocked)
        count = len(self.requests)
        self.send()
        self.assertEqual(len(self.requests), count)
        self.assertFalse(any('backend-api' in path for path, _, _ in self.requests))

    def test_interrupted_is_not_success_and_http_quota_redacted(self):
        self.connect()
        self.mode = 'interrupted'; self.send()
        self.assertFalse(any(e['event'] == 'completed' for e in self.events))
        self.assertTrue(any(e['event'] == 'error' for e in self.events))
        self.mode = 'httpquota'; self.events.clear(); self.send()
        self.assertIn('OpenAI', self.client.blocked)
        self.assertNotIn('secret-access', json.dumps(self.events))

    def test_identity_checks_reject_nonce_audience_signature_expiry(self):
        for token in (self.jwt('bad'), self.jwt('right', aud='other'), self.jwt('right', exp=1), self.jwt('right')[:-8] + 'tampered'):
            with self.assertRaises(ai.Failure):
                self.client.validate_id(token, 'oaiapp_test', 'right')

    def test_gemini_key_header_multimodal_stream_and_confirmation(self):
        self.client.handle({'action': 'gemini', 'provider': 'Gemini', 'key': 'secret-google', 'confirmed': False})
        self.assertFalse(self.requests)
        self.client.handle({'action': 'gemini', 'provider': 'Gemini', 'key': 'secret-google', 'confirmed': True})
        self.events.clear(); self.send('Gemini')
        self.assertEqual([e['text'] for e in self.events if e['event'] == 'completed'], ['Gemini listo'])
        path, headers, raw = next(r for r in self.requests if ':streamGenerateContent' in r[0])
        self.assertNotIn('secret-google', path)
        self.assertEqual({k.lower(): v for k, v in headers.items()}['x-goog-api-key'], 'secret-google')
        self.assertEqual(json.loads(raw)['contents'][0]['parts'][1]['inlineData']['mimeType'], 'image/png')
        self.assertNotIn('secret-google', json.dumps(self.events))
        self.client.disconnect('Gemini')
        self.assertNotIn('gemini', self.client.data)

if __name__ == '__main__':
    unittest.main()
