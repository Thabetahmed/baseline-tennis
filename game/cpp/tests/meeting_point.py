"""A stand-in for ntfy.sh on this computer, so online play can be tested without the internet."""
import json, sys, threading, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

topics, change = {}, threading.Condition()

class Board(BaseHTTPRequestHandler):
	protocol_version = "HTTP/1.1"
	def log_message(self, *a): pass
	def do_POST(self):
		body = self.rfile.read(int(self.headers.get("Content-Length", 0))).decode()
		topic = self.path.strip("/")
		with change:
			m = {"id": str(time.time()), "time": int(time.time()), "event": "message", "topic": topic, "message": body}
			topics.setdefault(topic, []).append(m); change.notify_all()
		out = json.dumps(m).encode()
		self.send_response(200); self.send_header("Content-Length", str(len(out))); self.end_headers(); self.wfile.write(out)
	def do_GET(self):
		topic = self.path.strip("/").split("/")[0]
		self.send_response(200); self.send_header("Content-Type", "application/x-ndjson"); self.send_header("Transfer-Encoding", "chunked"); self.end_headers()
		def say(m):
			line = (json.dumps(m) + "\n").encode()
			self.wfile.write(b"%x\r\n%s\r\n" % (len(line), line)); self.wfile.flush()
		try:
			say({"event": "open", "topic": topic}); n = 0
			while True:
				with change:
					while len(topics.get(topic, [])) <= n: change.wait(20)
					new = topics[topic][n:]
				for m in new: say(m)
				n += len(new)
		except OSError: pass

ThreadingHTTPServer(("127.0.0.1", int(sys.argv[1])), Board).serve_forever()
