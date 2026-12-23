"""Takes single files out of a big zip on the web without downloading all of it."""
import io, sys, urllib.request, zipfile
class Web(io.RawIOBase):
	def __init__(s, url):
		s.url = urllib.request.urlopen(urllib.request.Request(url, method="HEAD", headers={"User-Agent": "curl/8"})).geturl()
		s.n = int(urllib.request.urlopen(urllib.request.Request(s.url, method="HEAD", headers={"User-Agent": "curl/8"})).headers["Content-Length"]); s.p = 0
	def seekable(s): return True
	def readable(s): return True
	def tell(s): return s.p
	def seek(s, o, w=0): s.p = [0, s.p, s.n][w] + o; return s.p
	def readinto(s, b):
		if s.p >= s.n: return 0
		e = min(s.p + len(b), s.n) - 1
		d = urllib.request.urlopen(urllib.request.Request(s.url, headers={"Range": f"bytes={s.p}-{e}", "User-Agent": "curl/8"})).read()
		b[:len(d)] = d; s.p += len(d); return len(d)
z = zipfile.ZipFile(io.BufferedReader(Web(sys.argv[1]), 4 << 20))
if len(sys.argv) < 4:
	for i in z.infolist(): print(i.file_size, i.compress_size, i.filename)
else:
	for f in sys.argv[3:]:
		with z.open(f) as a, open(sys.argv[2] + "/" + f.split("/")[-1], "wb") as b:
			while d := a.read(4 << 20): b.write(d)
		print("got", f)
