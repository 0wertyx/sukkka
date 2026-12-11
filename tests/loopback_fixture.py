"""Protocol fixture on an ephemeral loopback port; no model is loaded."""
import json
import subprocess
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

class Endpoint(BaseHTTPRequestHandler):
    def log_message(self, *_): pass
    def do_POST(self):
        obj = json.loads(self.rfile.read(int(self.headers['content-length'])))
        if self.path == '/api/generate':
            assert obj['stream'] is False and obj['model'] == 'gemma3:4b'
            assert 'English' in obj['system'] and 'Russian' in obj['system']
            q, key = obj['prompt'], 'response'
        else:
            assert self.path == '/translate' and (obj['source'], obj['target']) == ('en','ru')
            q, key = obj['q'], 'translatedText'
        if q == 'redirect':
            self.send_response(307); self.send_header('Location','/forbidden'); self.end_headers(); return
        if q == 'missing':
            self.send_error(404); return
        if q == 'slow': time.sleep(2)
        data = b'{' if q == 'bad' else json.dumps({key: 'Привет 🌍','done':True}).encode()
        self.send_response(200); self.send_header('Content-Length',str(len(data))); self.end_headers()
        try: self.wfile.write(data)
        except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError): pass

with ThreadingHTTPServer(('127.0.0.1',0), Endpoint) as server:
    threading.Thread(target=server.serve_forever,daemon=True).start()
    result = subprocess.run([sys.argv[1],str(server.server_port)], timeout=25)
    server.shutdown()
sys.exit(result.returncode)
