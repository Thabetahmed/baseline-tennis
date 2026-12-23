#!/usr/bin/env python3
"""Kit designs, skins, hair and sky for the game. usage: python3 textures.py"""
import os, sys
import numpy as np
from PIL import Image, ImageFilter
import people as P

T = P.OUT + '/textures'
os.makedirs(T, exist_ok=True)
N = 1024


def position_map():
    """For every texel of the kit: where on the body it sits (metres, feet at 0) and which garment it is."""
    v = P.person('male', **P.CAST['you']['v'])
    names, F, W = P.build_rig(v)
    _, _, prims, floor = P.dress(v, 'male_casualsuit06', 'shoes05', None, bands=False)
    pos, reg = np.zeros((N, N, 3), np.float32), np.zeros((N, N), np.uint8)
    for r, q in ((1, prims[1]), (2, prims[2])):
        p, uv = q['p'], q['uv'] * N
        for t in q['tri'].reshape(-1, 3):
            a, b, c = uv[t]
            x0, y0 = np.floor(np.minimum(np.minimum(a, b), c)).astype(int) - 1
            x1, y1 = np.ceil(np.maximum(np.maximum(a, b), c)).astype(int) + 1
            x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, N - 1), min(y1, N - 1)
            if x1 < x0 or y1 < y0: continue
            X, Y = np.meshgrid(np.arange(x0, x1 + 1) + .5, np.arange(y0, y1 + 1) + .5)
            d = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])
            if abs(d) < 1e-9: continue
            u = ((X - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (Y - a[1])) / d
            w = ((b[0] - a[0]) * (Y - a[1]) - (X - a[0]) * (b[1] - a[1])) / d
            m = (u > -.06) & (w > -.06) & (u + w < 1.06)
            pos[y0:y1 + 1, x0:x1 + 1][m] = (p[t[0]] + np.outer(u[m], p[t[1]] - p[t[0]]) + np.outer(w[m], p[t[2]] - p[t[0]]))
            reg[y0:y1 + 1, x0:x1 + 1][m] = r
    J = {n: F[n][:3, 3] for n in names}
    return pos, reg, J


def kits():
    pos, reg, J = position_map()
    x, y, z = pos[..., 0], pos[..., 1], pos[..., 2]
    ax = np.abs(x)
    sh, el, hip, kn = J['uarm1.L'], J['farm1.L'], J['thigh1.L'], J['shin1.L']
    arm = ((ax - sh[0]) * (el[0] - sh[0]) + (y - sh[1]) * (el[1] - sh[1])) / ((el[0] - sh[0]) ** 2 + (el[1] - sh[1]) ** 2)
    leg = ((ax - hip[0]) * (kn[0] - hip[0]) + (y - hip[1]) * (kn[1] - hip[1])) / ((kn[0] - hip[0]) ** 2 + (kn[1] - hip[1]) ** 2)
    chest, waist = J['chest'][1], J['spine1'][1]
    sleeve = (arm > .12) & (ax > sh[0] * .92)
    end = arm[(reg == 1) & sleeve].max()
    hem = leg[reg == 2].max()
    ss = lambda a, b, t: np.clip((t - a) / (b - a), 0, 1)
    band = lambda t, c, w, e=.03: ss(c - w - e, c - w, t) * (1 - ss(c + w, c + w + e, t))
    shirt, short = reg == 1, reg == 2
    neck = np.hypot(x, (z - J['neck1'][2]) * .9) < .98
    collar = shirt & neck & (y > J['neck1'][1] - 1.15)
    cuff = shirt & sleeve & (arm > end - .10)
    side = ss(-.10, .10, .30 - np.abs(z - .15)) * (ax > 1.05)
    out = {}
    def save(n, a, b):
        im = np.zeros((N, N, 3), np.float32)
        im[..., 0], im[..., 1], im[..., 2] = np.clip(a, 0, 1), np.clip(b, 0, 1), short
        Image.fromarray((im * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(.6)).save(f'{T}/kit_{n}.png')
    # R: accent colour, G: second colour, B: this is the shorts
    trim = np.maximum(collar, cuff) * 1.
    outer_leg = short * ss(.0, .06, ax - (hip[0] + (kn[0] - hip[0]) * leg) - .62)
    # you: diagonal chest slash
    s = y - chest - .42 * x
    save('you', shirt * ~sleeve * (band(s, 1.05, .13) + band(s, .62, .05)) + trim + outer_leg * band(leg, hem - .16, .05), shirt * ~sleeve * (1 - ss(-.9, .9, y - waist - .5)) * .8)
    # marrow: rugged horizontal hoops
    save('marrow', shirt * ~sleeve * sum(band(y - chest, c, .09) for c in (.9, .35, -.2)) + trim * .0 + short * band(leg, hem - .07, .05), trim + shirt * sleeve * .9)
    # veresk: contrasting sleeves and side panels
    save('veresk', shirt * ~sleeve * side + short * outer_leg, shirt * (sleeve | (y > sh[1] + .10)) * 1. + 0 * trim)
    # hallgrim: classic white with a chest line
    save('hallgrim', shirt * ~sleeve * (band(y - chest, .75, .05) + band(y - chest, .55, .05)) + cuff * 1. + collar * 1. + short * outer_leg * .9, shirt * 0.)
    # castell: black with a fading gold geometric front
    tri = np.abs(((x * 1.1 + y) / .55) % 1 - .5) + np.abs(((y - x * 1.1) / .55) % 1 - .5)
    fade = ss(-1.6, 1.4, y - chest)
    save('castell', shirt * ~sleeve * (tri < .55 * fade * fade) * (z > 0) + trim + short * band(leg, hem - .05, .03), shirt * sleeve * (tri < .35) * .6)
    ny = Image.open(P.MH + '/clothes/male_casualsuit06/male_casualsuit06_normal.png').convert('RGB').resize((N, N), Image.LANCZOS)
    ny.save(T + '/kit_normal.png')
    ao = np.asarray(Image.open(P.MH + '/clothes/male_casualsuit06/male_casualsuit06_ao.png').convert('L').resize((N, N), Image.LANCZOS))
    Image.fromarray(ao).save(T + '/kit_ao.png')


def copies():
    def cp(src, dst, size=None, mode=None):
        im = Image.open(f'{P.MH}/{src}')
        if mode: im = im.convert(mode)
        if size: im = im.resize((size, size), Image.LANCZOS)
        im.save(f'{T}/{dst}')
    cp('skins/young_caucasian_male/young_lightskinned_male_diffuse.png', 'skin_a.png', None, 'RGB')
    cp('skins/young_caucasian_male2/young_lightskinned_male_diffuse2.png', 'skin_b.png', None, 'RGB')
    cp('skins/young_african_male/young_darkskinned_male_diffuse.png', 'skin_c.png', None, 'RGB')
    for h in ('short01', 'short02', 'short03', 'short04'): cp(f'hair/{h}/{h}_diffuse.png', f'{h}.png', 1024, 'RGBA')
    cp('hair/afro01/afro_diffuse.png', 'afro01.png', 1024, 'RGBA')
    for e in ('brown', 'blue', 'grey', 'green'): cp(f'eyes/materials/{e}_eye.png', f'eye_{e}.png', 512, 'RGBA')
    for b in ('001', '010', '012'): cp(f'eyebrows/eyebrow{b}/eyebrow{b}.png', f'eyebrow{b}.png', 256, 'RGBA')
    cp('clothes/shoes05/shoes05_diffuse.png', 'shoes05.png', 1024, 'RGB')
    cp('clothes/shoes06/shoes06_diffuse.png', 'shoes06.png', 512, 'RGB')
    cp('clothes/shoes03/shoes03_diffuse.png', 'shoes03.png', 512, 'RGB')
    cp('clothes/male_casualsuit01/male_casualsuit01_diffuse.png', 'official.png', 1024, 'RGB')
    cp('clothes/male_casualsuit01/male_casualsuit01_normal.png', 'official_normal.png', 1024, 'RGB')


def read_hdr(path):
    f = open(path, 'rb')
    while f.readline().strip(): pass
    s = f.readline().split()
    h, w = int(s[1]), int(s[3])
    d, o = np.frombuffer(f.read(), np.uint8), 0
    img = np.zeros((h, w, 4), np.uint8)
    for y in range(h):
        assert d[o] == 2 and d[o + 1] == 2
        o += 4
        for c in range(4):
            x = 0
            while x < w:
                n = int(d[o]); o += 1
                if n > 128: img[y, x:x + n - 128, c] = d[o]; o += 1; x += n - 128
                else: img[y, x:x + n, c] = d[o:o + n]; o += n; x += n
    e = img[..., 3].astype(np.float32)
    return img[..., :3].astype(np.float32) * np.exp2(e - 136)[..., None]


def write_hdr(path, im):
    h, w, _ = im.shape
    m = np.maximum(im.max(2), 1e-9)
    e = np.ceil(np.log2(m)).astype(int)
    o = np.zeros((h, w, 4), np.uint8)
    o[..., :3] = np.clip(im / np.exp2(e)[..., None] * 256, 0, 255)
    o[..., 3] = np.clip(e + 128, 0, 255)
    with open(path, 'wb') as f:
        f.write(b'#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y %d +X %d\n' % (h, w))
        for y in range(h):
            f.write(bytes([2, 2, w >> 8, w & 255]))
            for c in range(4):
                for x in range(0, w, 128):
                    r = o[y, x:x + 128, c].tobytes()
                    f.write(bytes([len(r)]) + r)


def skies():
    for n, src in (('day', 'kloofendal_48d_partly_cloudy_puresky'), ('sunset', 'belfast_sunset_puresky'), ('night', 'qwantani_night_puresky')):
        p = f'{P.SRC}/sky/{src}.hdr'
        im = read_hdr(p)
        lum = im @ [.2126, .7152, .0722]
        h, w = lum.shape
        b = np.asarray(Image.fromarray(lum).resize((w // 8, h // 8), Image.BOX))
        yy, xx = np.unravel_index(b.argmax(), b.shape)
        top = im[:h // 2]
        print(n, 'brightest u=%.3f elevation=%.1f max=%.1f mean=%s' % ((xx + .5) / (w // 8), 90 - 180 * (yy + .5) / (h // 8), lum.max(), np.round(top.mean((0, 1)), 3)))
        lim = 40  # the sun itself is a separate light in the game
        write_hdr(f'{T}/sky_{n}.hdr', im * np.minimum(1, lim / np.maximum(im.max(2), 1e-9))[..., None])


def spectrum(n, seed, f0, f1, aniso=(1, 1), slope=1.0):
    """Seamless noise with detail between f0 and f1 cycles per tile."""
    r = np.random.default_rng(seed)
    fx, fy = np.meshgrid(np.fft.fftfreq(n) * n * aniso[0], np.fft.fftfreq(n) * n * aniso[1])
    f = np.hypot(fx, fy)
    amp = np.where((f >= f0) & (f <= f1), 1 / np.maximum(f, 1) ** slope, 0)
    v = np.fft.ifft2(np.fft.fft2(r.standard_normal((n, n))) * amp).real
    return v / v.std()


def surface(name, h, tone, strength):
    dx, dy = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * strength, (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * strength
    inv = 1 / np.sqrt(1 + dx * dx + dy * dy)
    im = np.stack([-dx * inv * .5 + .5, -dy * inv * .5 + .5, np.clip(tone * .16 + .5, 0, 1), np.clip(h * .18 + .5, 0, 1)], -1)
    Image.fromarray((np.clip(im, 0, 1) * 255).astype(np.uint8), 'RGBA').save(f'{T}/court_{name}.png')


def courts():
    """RG: bumps, B: light and dark patches, A: height. One tile covers 2 x 2 metres."""
    n = 1024
    grit = spectrum(n, 1, 120, 500, slope=.2)
    surface('hard', grit * .7 + np.maximum(spectrum(n, 2, 60, 260, slope=.4) - .8, 0) * 1.4, spectrum(n, 3, 2, 60, slope=1.1) * .7 + grit * .35, .30)
    crumbs = np.maximum(spectrum(n, 4, 50, 300, slope=.5) - 1.1, 0) * 2.2
    sweep = spectrum(n, 5, 2, 220, aniso=(1, .12), slope=.8)  # the drag net leaves fine lines
    surface('clay', crumbs + sweep * .35 + spectrum(n, 6, 150, 500, slope=.2) * .4, spectrum(n, 7, 1, 90, slope=1.0) * .8 + sweep * .35 + crumbs * .5, .34)
    b = np.max([spectrum(n, 10 + k, 40, 420, aniso=a, slope=.45) for k, a in enumerate([(1, .22), (.24, 1), (.8, .4), (.45, .8)])], 0)  # crossing blades
    surface('grass', b, b * .55 + spectrum(n, 20, 1, 24, slope=1.1) * .5, .55)


if __name__ == '__main__':
    for k in (sys.argv[1:] or ['kits', 'copies', 'skies', 'courts']): globals()[k]()
