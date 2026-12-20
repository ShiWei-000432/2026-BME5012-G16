from http.server import BaseHTTPRequestHandler,HTTPServer
from pathlib import Path
import webbrowser
class Page(BaseHTTPRequestHandler):
 def do_GET(self):
  if self.path!='/':return self.send_error(404)
  page=Path(__file__).with_name('ble.html').read_bytes()
  self.send_response(200);self.send_header('Content-Type','text/html; charset=utf-8');self.end_headers();self.wfile.write(page)
if __name__=='__main__':
 srv=HTTPServer(('127.0.0.1',8770),Page)
 print('请在 Chrome 或 Edge 打开 http://127.0.0.1:8770/')
 webbrowser.open('http://127.0.0.1:8770/')
 srv.serve_forever()
