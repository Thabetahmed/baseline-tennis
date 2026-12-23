"""Draws clips from the motion library as stick figures, to check them by eye. usage: motion_look.py out.png clip [clip...]"""
import sys, numpy as np, matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
import motion
clips = sys.argv[2:]; fig, ax = plt.subplots(len(clips), 1, figsize=(18, 2.6 * len(clips)), squeeze=False)
for a, c in zip(ax[:, 0], clips):
	d, root, F, s = motion.convert(c); n = len(d); i0 = np.linspace(0, n - 1, 22).astype(int)
	for k, i in enumerate(i0):
		x = d[i]; v = lambda o: x[o:o + 3] * [1, 1, 1]
		pr = lambda p: (k * .62 + p[2] * .75 + p[0] * .45, p[1] + p[0] * .12)  # seen from the side and a little in front
		hip, up, chest = v(0), v(3), v(9); neck = hip + chest * .52
		line = lambda pts, col, w=1.6: a.plot(*zip(*[pr(p) for p in pts]), color=col, lw=w)
		line([hip, neck, neck + chest * .22], "k", 2.4); line([hip, hip + v(6) * .15], "orange"); line([neck, neck + v(12) * .15], "orange")
		for j, col in ((0, "r"), (1, "b")):
			ball, toe, knee = v(15 + 3 * j), v(21 + 3 * j), v(27 + 3 * j); right = np.cross(v(6), up) * (.1 if j == 0 else -.1)
			an = ball - toe * .15 + np.array([0, .07, 0]); h = hip + right; m = (h + an) / 2; dd = an - h; l = np.linalg.norm(dd); kn = m + (knee - dd * (knee @ dd) / l ** 2) * np.sqrt(max(.245 ** 2 * 1 - (l / 2) ** 2, 0) + 1e-9)
			line([h, kn, an, ball], col); sh = neck + np.cross(v(12), chest) * (.2 if j == 0 else -.2); line([sh, sh + v(33 + 3 * j) * .6], col, 1)
			if x[45 + j] > .5: a.plot(*pr(ball), "o", color=col, ms=5)
		a.text(k * .62, -.13, f"{np.hypot(x[47], x[48]) / s:.1f}", fontsize=8, ha="center")
	a.set_aspect("equal"); a.axis("off"); a.set_title(f"{c}  {n / 60:.1f} s   red right, blue left, dots = foot down, numbers = m/s", fontsize=9)
plt.tight_layout(); plt.savefig(sys.argv[1], dpi=75)
