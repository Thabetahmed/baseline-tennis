"""Motion capture -> the compact movement library the game plays (game/models/motion.bin).

Reads the CMU clips (BVH), works out where hips, chest, hands and feet are, finds foot contacts, and writes 60 poses a second
relative to a smooth path along the ground. The game then searches the library for the piece that fits what a player is doing."""
import glob, os, struct, sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
BVH = os.path.join(HERE, "../assets_src/mocap/bvh")
UNIT = 0.056444  # metres per unit in this conversion of the database

def load(path, keep_rest=False):
	"""-> dict of joint positions (frames, 3) in metres, dict of joint rotations (frames, 3, 3); x left/right, y up"""
	joints, stack, order, rows = [], [], [], []
	f = open(path)
	for line in f:
		w = line.split()
		if not w: continue
		if w[0] in ("ROOT", "JOINT"): joints.append([w[1], stack[-1] if stack else -1, None, None]); cur = len(joints) - 1
		elif w[0] == "End": joints.append([joints[cur][0] + "End", cur, None, []]); cur = len(joints) - 1
		elif w[0] == "{": stack.append(cur)
		elif w[0] == "}": stack.pop(); cur = stack[-1] if stack else 0
		elif w[0] == "OFFSET": joints[cur][2] = np.array(list(map(float, w[1:4])))
		elif w[0] == "CHANNELS": joints[cur][3] = w[2:]
		elif w[0] == "Frame": dt = float(w[2]); break
	data = np.array([l.split() for l in f if l.strip()], float)[0 if keep_rest else 1:]  # the first frame is a T pose
	pos, rot, c = {}, {}, 0
	raw = data
	for name, parent, off, ch in joints:
		n = len(raw); r = np.tile(np.eye(3), (n, 1, 1)); p = np.tile(off, (n, 1))
		for k in ch:
			v = raw[:, c]; c += 1
			if k.endswith("position"): p[:, "XYZ".index(k[0])] = v; continue
			a = np.radians(v); m = np.zeros((n, 3, 3)); i = "XYZ".index(k[0]); j, l = (i + 1) % 3, (i + 2) % 3
			m[:, i, i] = 1; m[:, j, j] = m[:, l, l] = np.cos(a); m[:, j, l] = -np.sin(a); m[:, l, j] = np.sin(a)
			r = r @ m
		if parent < 0: pos[name], rot[name] = p, r
		else:
			q = joints[parent][0]
			pos[name] = pos[q] + np.einsum("nij,nj->ni", rot[q], p); rot[name] = rot[q] @ r
	return {k: v * UNIT for k, v in pos.items()}, rot, 1 / dt

def smooth(x, sigma):
	if sigma <= 0: return x
	r = int(sigma * 3) + 1; k = np.exp(-.5 * (np.arange(-r, r + 1) / sigma) ** 2); k /= k.sum()
	pad = np.concatenate([np.repeat(x[:1], r, 0), x, np.repeat(x[-1:], r, 0)])
	return np.stack([np.convolve(pad[:, i], k, "valid") for i in range(x.shape[1])], 1)

def unit(v): return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def smooth_path(x, sigma):
	"""Smooths without flattening the speed at both ends."""
	r = min(int(sigma * 3) + 1, len(x) - 1); k = np.exp(-.5 * (np.arange(-r, r + 1) / sigma) ** 2); k /= k.sum()
	pad = np.concatenate([2 * x[:1] - x[r:0:-1], x, 2 * x[-1:] - x[-2:-r - 2:-1]])
	return np.stack([np.convolve(pad[:, i], k, "valid") for i in range(x.shape[1])], 1)

# clip: tag (0 = sport, 1 = walking), from, to in seconds
SPORT = "102_05 102_06 102_07 102_08 102_10 102_22 102_23 102_24 102_25 102_26 102_27 102_28 102_30 127_03 127_04 127_05 127_06 127_07 127_08 127_09 127_10 127_11 127_12 127_13 127_14 127_15 127_16 127_17 127_18 127_19 127_20 104_06 104_08 104_10 104_53 104_54 104_55 104_56 104_57 16_08 16_21 16_22 16_35 16_36 16_45 16_46 16_49 16_50 16_55 16_56 16_57 09_01 09_02 09_05 09_07 35_17 35_18 35_20 35_22 35_24"
WALK = "35_01 16_15 16_16 40_02:12 41_02:12 69_34:8 69_42:8 69_60 69_64 76_11"
OUT = 60
NAMES = ["hip", "pelvis_up", "pelvis_front", "chest_up", "chest_front", "ball", "toe", "knee", "hand", "elbow", "contact", "move"]

def convert(name, limit=None):
	p, r, fps = load(f"{BVH}/{name}.bvh", keep_rest=True)
	turn = lambda j, v: np.einsum("nij,j->ni", r[j] @ r[j][0].T, np.array(v, float))[1:]
	rest = {k: v[0] for k, v in p.items()}; p = {k: v[1:] for k, v in p.items()}
	hip = (p["LeftUpLeg"] + p["RightUpLeg"]) / 2
	hip0 = ((rest["LeftUpLeg"] + rest["RightUpLeg"]) / 2)[1] - min(rest["LeftToeBase"][1], rest["RightToeBase"][1]) + .02
	front = turn("Hips", (0, 0, 1)); chest = turn("Spine1", (0, 0, 1))
	g = smooth_path(hip[:, [0, 2]], fps * .12)
	head = unit(smooth_path(unit(front[:, [0, 2]]) * .65 + unit(chest[:, [0, 2]]) * .35, fps * .12))
	n = len(g); F = np.stack([head[:, 0], 0 * head[:, 0], head[:, 1]], 1); R = np.cross(F, [0, 1, 0]); U = np.tile([0., 1, 0], (n, 1))
	M = np.stack([R, U, F], 1)  # world -> right, up, forward
	loc = lambda v: np.einsum("nij,nj->ni", M, v)
	root = np.stack([g[:, 0], 0 * g[:, 0], g[:, 1]], 1); s = 1 / hip0
	arm = np.linalg.norm(rest["LeftArm"] - rest["LeftForeArm"]) + np.linalg.norm(rest["LeftHand"] - rest["LeftForeArm"])
	ch = {k: [] for k in NAMES}
	floor = min(np.percentile(p[j + "ToeBase"][:, 1], 4) for j in ("Left", "Right"))
	ch["hip"] = [loc(hip - root - U * floor) * s]
	ch["pelvis_up"], ch["pelvis_front"] = [loc(turn("Hips", (0, 1, 0)))], [loc(front)]
	ch["chest_up"], ch["chest_front"] = [loc(turn("Spine1", (0, 1, 0)))], [loc(chest)]
	for j in ("Right", "Left"):
		b = p[j + "ToeBase"]; own = np.percentile(b[:, 1], 5); h = b[:, 1] - max(min(own, floor + .03), floor)
		ch["ball"].append(loc(np.stack([b[:, 0], np.maximum(h, 0), b[:, 2]], 1) - root) * s)
		ch["toe"].append(loc(turn(j + "Foot", (0, 0, 1)))); ch["knee"].append(loc(turn(j + "UpLeg", (0, 0, 1))))
		sh, el, ha = p[j + "Arm"], p[j + "ForeArm"], p[j + "Hand"]; d = unit(ha - sh); e = el - sh; e = e - d * (e * d).sum(1, keepdims=True)
		ch["hand"].append(loc(ha - sh) / arm); ch["elbow"].append(loc(unit(e + .02 * (-U - F * .5))))
		sp = np.linalg.norm(np.gradient(smooth_path(b, fps * .015), axis=0) * fps, axis=1); rs = np.linalg.norm(np.gradient(g, axis=0) * fps, axis=1)
		c = (h < .055) & (sp < np.maximum(.55, .30 * rs)); k = int(fps * .05)
		for want in (False, True):  # drop flickers
			edges = np.flatnonzero(np.diff(np.concatenate([[not c[0]], c, [not c[-1]]]).astype(int))); 
			for a, bb in zip(edges[:-1], edges[1:]):
				if bb - a < k and c[a] == want and a > 0 and bb < n: c[a:bb] = not want
		ch["contact"].append(c[:, None].astype(float))
	v = np.gradient(g, axis=0) * fps; v = np.stack([v[:, 0], 0 * v[:, 0], v[:, 1]], 1); w = np.unwrap(np.arctan2(-(F @ np.array([1., 0, 0])), F @ np.array([0, 0, 1.])))
	lv = loc(v) * s; ch["move"] = [np.stack([lv[:, 0], lv[:, 2], np.gradient(w) * fps], 1)]
	flat = np.concatenate([np.concatenate(ch[k], 1) for k in NAMES], 1)
	step = round(fps / OUT); sp = np.linalg.norm(v, axis=1); on = np.flatnonzero(sp > .3); m = int(.3 * fps)
	a, b = (max(0, on[0] - m), min(n, on[-1] + m)) if len(on) else (0, n)
	if limit: b = min(b, a + int(limit * fps))
	return flat[a:b:step], root[a:b:step], F[a:b:step], s

def build():
	clips, data = [], []
	for tag, names in ((0, SPORT), (1, WALK)):
		for c in names.split():
			c, _, lim = c.partition(":")
			f = convert(c, float(lim) if lim else None)[0]
			clips.append((sum(map(len, data)), len(f), tag, c)); data.append(f)
	d = np.concatenate(data).astype("<f4"); out = os.path.join(HERE, "../game/models/motion.bin")
	with open(out, "wb") as o:
		o.write(struct.pack("<4sIIII", b"BMOT", 1, len(clips), len(d), d.shape[1]))
		for a, n, t, _ in clips: o.write(struct.pack("<III", a, n, t))
		o.write(d.tobytes())
	print(len(clips), "clips", len(d), "poses", len(d) / OUT, "s", d.shape[1], "numbers", os.path.getsize(out), "bytes; NaN", np.isnan(d).any())

if __name__ == "__main__" and "--list" not in sys.argv: build()

if __name__ == "__main__" and "--list" in sys.argv:
	for f in sorted(glob.glob(BVH + "/*.bvh")):
		p, r, fps = load(f)
		hip = (p["LeftUpLeg"] + p["RightUpLeg"]) / 2; n = len(hip)
		g = smooth(hip[:, [0, 2]], fps * .12); v = np.gradient(g, axis=0) * fps
		side = p["LeftUpLeg"] - p["RightUpLeg"]; front = unit(np.cross(side, [0, 1, 0])); fv = front[:, [0, 2]]
		sp = np.linalg.norm(v, axis=1); ang = np.degrees(np.arctan2(v[:, 0] * fv[:, 1] - v[:, 1] * fv[:, 0], (v * fv).sum(1)))
		a = np.linalg.norm(np.gradient(v, axis=0) * fps, axis=1); mv = sp > .7
		leg = np.linalg.norm(p["LeftUpLeg"] - p["LeftLeg"], axis=1)[0] + np.linalg.norm(p["LeftFoot"] - p["LeftLeg"], axis=1)[0]
		h = np.histogram(ang[mv], bins=[-180, -135, -45, 45, 135, 180])[0] / max(1, mv.sum())
		print(f"{os.path.basename(f)[:-4]:7s} {n / fps:5.1f}s fps {fps:.0f} leg {leg:.2f} hip {np.median(hip[:, 1]):.2f} speed med {np.median(sp):.1f} max {np.percentile(sp, 98):.1f} acc {np.percentile(a, 95):4.1f}  back {h[0] + h[4]:.2f} right {h[1]:.2f} fwd {h[2]:.2f} left {h[3]:.2f}")
