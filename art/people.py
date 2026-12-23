#!/usr/bin/env python3
"""Builds the game's people from MakeHuman's CC0 base mesh, clothes, hair and skins.
usage: python3 people.py        (reads ../assets_src, writes ../game/models/*.glb and ../game/textures)
Every bone is stored in world space with a simple convention: +Y runs along the bone, +Z is its front."""
import json, os, re, struct, sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
SRC, OUT = os.path.join(HERE, '../assets_src'), os.path.join(HERE, '../game')
MH, REPO = SRC + '/mh', SRC + '/mh_repo/makehuman/data'
UP, FWD = np.array([0, 1., 0]), np.array([0, 0, 1.])


def load_obj(p):
    v, vt, f, g = [], [], [], ''
    for l in open(p):
        s = l.split()
        if not s: continue
        if s[0] == 'v': v.append([float(x) for x in s[1:4]])
        elif s[0] == 'vt': vt.append([float(x) for x in s[1:3]])
        elif s[0] == 'g': g = s[1]
        elif s[0] == 'f': f.append((g, [tuple(int(k) - 1 for k in x.split('/')[:2]) for x in s[1:]]))
    return np.array(v), np.array(vt), f


BASE_V, BASE_VT, BASE_F = load_obj(REPO + '/3dobjs/base.obj')
BODY_F = [q for g, q in BASE_F if g == 'body']
SKEL = json.load(open(REPO + '/rigs/default.mhskel'))
WEIGHTS = json.load(open(REPO + '/rigs/default_weights.mhw'))['weights']


def target(name):
    d = np.zeros_like(BASE_V)
    for l in open(f'{REPO}/targets/{name}.target'):
        s = l.split()
        if len(s) == 4 and s[0].isdigit(): d[int(s[0])] = [float(x) for x in s[1:]]
    return d


def morph(spec):
    v = BASE_V.copy()
    for k, w in spec.items(): v += target(k) * w
    return v


def person(gender='male', race=('caucasian', 1), muscle=.5, thin=.2, height=.5, face=(), extra=None):
    m = f'universal-{gender}-young-'
    s = {f'macrodetails/{race[0]}-{gender}-young': race[1]}
    if len(race) > 2: s[f'macrodetails/{race[2]}-{gender}-young'] = 1 - race[1]
    s[f'macrodetails/{m}maxmuscle-averageweight'] = muscle * (1 - thin)
    s[f'macrodetails/{m}maxmuscle-minweight'] = muscle * thin
    s[f'macrodetails/{m}averagemuscle-minweight'] = (1 - muscle) * thin
    s[f'macrodetails/{m}averagemuscle-averageweight'] = (1 - muscle) * (1 - thin)
    s[f'macrodetails/height/{gender}-young-averagemuscle-averageweight-maxheight'] = height
    s[f'macrodetails/proportions/{gender}-young-averagemuscle-averageweight-idealproportions'] = .7
    for f, w in face: s[f] = w
    s.update(extra or {})
    return morph(s)


# ---------------------------------------------------------------- skeleton
def joint(v, n): return v[SKEL['joints'][n]].mean(0)


def frame(a, b, front):
    y = b - a
    y = y / np.linalg.norm(y)
    z = front - y * front.dot(y)
    z /= np.linalg.norm(z)
    m = np.eye(4)
    m[:3, 0], m[:3, 1], m[:3, 2], m[:3, 3] = np.cross(y, z), y, z, a
    return m


def merge_rule(n):
    """MakeHuman's 139 weighted bones -> the 64 the game animates."""
    s = n[-2:] if n[-2:] in ('.L', '.R') else ''
    b = n[:-2] if s else n
    if b in ('root', 'spine05', 'pelvis'): return 'pelvis'
    if b == 'breast': return 'spine3'
    if b in ('spine04', 'spine03', 'spine02', 'spine01'): return {'spine04': 'spine1', 'spine03': 'spine2', 'spine02': 'spine3', 'spine01': 'chest'}[b]
    if b in ('neck01', 'neck02'): return 'neck1'
    if b == 'neck03': return 'neck2'
    if b == 'eye': return 'eye' + s
    if b in ('clavicle', 'shoulder01'): return 'clav' + s
    if b in ('upperarm01', 'upperarm02'): return 'uarm' + b[-1] + s
    if b in ('lowerarm01', 'lowerarm02'): return 'farm' + b[-1] + s
    if b == 'wrist' or b.startswith('metacarpal'): return 'hand' + s
    if b.startswith('finger'): return 'f' + b[6] + b[8] + s
    if b in ('upperleg01', 'upperleg02'): return 'thigh' + b[-1] + s
    if b in ('lowerleg01', 'lowerleg02'): return 'shin' + b[-1] + s
    if b == 'foot': return 'foot' + s
    if b.startswith('toe'): return 'toes' + s
    return 'head'


def build_rig(v):
    J = lambda n: joint(v, n)
    F = {}
    hips = (J('upperleg01.L____head') + J('upperleg01.R____head')) / 2
    F['pelvis'] = frame(hips, hips + UP, FWD)
    for b, m in (('spine1', 'spine04'), ('spine2', 'spine03'), ('spine3', 'spine02'), ('chest', 'spine01'), ('neck1', 'neck01'), ('neck2', 'neck03'), ('head', 'head')):
        a = J(m + '____head')
        F[b] = frame(a, a + UP, FWD)
    for s in ('.L', '.R'):
        e = J('eye' + s + '____head')
        F['eye' + s] = frame(e, e + UP, FWD)
        sh, el, wr = J('upperarm01' + s + '____head'), J('lowerarm01' + s + '____head'), J('wrist' + s + '____head')
        c = J('clavicle' + s + '____head')
        F['clav' + s] = frame(c, sh, FWD)
        pole = (el - sh) - (wr - sh) * (el - sh).dot(wr - sh) / (wr - sh).dot(wr - sh)
        for k in '12': F['uarm' + k + s], F['farm' + k + s] = frame(sh, el, -pole), frame(el, wr, -pole)
        mid, idx, pin = J('finger3-1' + s + '____head'), J('finger2-1' + s + '____head'), J('finger5-1' + s + '____head')
        F['hand' + s] = frame(wr, mid, idx - pin)  # front: from the little finger towards the index finger
        palm = np.cross(mid - wr, idx - pin) * (1 if s == '.L' else -1)
        tip = J('finger3-3' + s + '____tail')
        if palm.dot(tip - mid) < 0: palm = -palm  # relaxed fingers bend towards the palm
        F['hand' + s + '#palm'] = palm / np.linalg.norm(palm)
        for f in '12345':
            for k in '123':
                n = f'finger{f}-{k}{s}'
                a, b = J(n + '____head'), J(n + '____tail')
                side = palm
                if f == '1': side = palm + (pin - idx) / np.linalg.norm(pin - idx)  # the thumb closes across the palm
                F[f'f{f}{k}{s}'] = frame(a, b, side)
        hp, kn, an = J('upperleg01' + s + '____head'), J('lowerleg01' + s + '____head'), J('foot' + s + '____head')
        for k in '12': F['thigh' + k + s], F['shin' + k + s] = frame(hp, kn, FWD), frame(kn, an, FWD)
        toe = J('toe3-1' + s + '____head')
        d = toe - an
        d[1] = 0
        F['foot' + s] = frame(an, an + d, UP)
        F['toes' + s] = frame(toe, toe + d, UP)
    names = [n for n in F if '#' not in n]
    W = np.zeros((len(v), len(names)))
    for b, lst in WEIGHTS.items():
        i = names.index(merge_rule(b))
        for vi, w in lst: W[vi, i] += w
    W /= np.maximum(W.sum(1, keepdims=True), 1e-9)
    return names, F, W


# ---------------------------------------------------------------- clothes that follow the body
def fit(v, W, path, obj=None):
    d = os.path.dirname(path)
    off, idx, wt, dele, mode, scale = [], [], [], set(), '', {}
    objf = obj
    for l in open(path):
        s = l.split()
        if not s or s[0].startswith('#'): continue
        if s[0] == 'obj_file': objf = objf or d + '/' + s[1]
        elif s[0] in ('x_scale', 'y_scale', 'z_scale'): scale[s[0][0]] = (int(s[1]), int(s[2]), float(s[3]))
        elif s[0] == 'verts': mode = 'v'
        elif s[0] == 'delete_verts': mode = 'd'
        elif mode == 'v' and re.match(r'^\d', s[0]) and len(s) in (1, 6, 9):
            if len(s) == 1: idx.append([int(s[0])] * 3), wt.append([1, 0, 0]), off.append([0, 0, 0])
            else: idx.append([int(x) for x in s[:3]]), wt.append([float(x) for x in s[3:6]]), off.append([float(x) for x in s[6:9]] if len(s) == 9 else [0, 0, 0])
        elif mode == 'd':
            for m in re.finditer(r'(\d+)(?:\s*-\s*(\d+))?', l): dele.update(range(int(m[1]), int(m[2] or m[1]) + 1))
    idx, wt, off = np.array(idx), np.array(wt), np.array(off)
    sc = np.ones(3)
    for k, ax in (('x', 0), ('y', 1), ('z', 2)):
        if k in scale: sc[ax] = abs(v[scale[k][0]][ax] - v[scale[k][1]][ax]) / scale[k][2]
    p = (v[idx] * wt[..., None]).sum(1) + off * sc
    w = (W[idx] * wt[..., None]).sum(1)
    w = np.maximum(w, 0)
    w /= np.maximum(w.sum(1, keepdims=True), 1e-9)
    ov, ovt, of = load_obj(objf)
    assert len(ov) == len(p), (path, len(ov), len(p))
    return dict(p=p, w=w, vt=ovt, f=[q for _, q in of], dele=dele)


def components(n, faces):
    p = np.arange(n)
    def find(x):
        while p[x] != x: p[x] = p[p[x]]; x = p[x]
        return x
    for q in faces:
        for k in q[1:]: p[find(k[0])] = find(q[0][0])
    return np.array([find(i) for i in range(n)])


def normals(p, faces):
    n = np.zeros_like(p)
    for q in faces:
        i = [k[0] for k in q]
        c = np.cross(p[i[1]] - p[i[0]], p[i[-1]] - p[i[0]])
        for k in i: n[k] += c
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)


def prim(name, p, w, vt, faces, colour=None, nrm=None):
    """Splits vertices at texture seams and triangulates."""
    nn = normals(p, faces) if nrm is None else nrm
    key, vi, ti, tri = {}, [], [], []
    for q in faces:
        ids = []
        for a, t in q:
            if (a, t) not in key: key[(a, t)] = len(vi); vi.append(a); ti.append(t)
            ids.append(key[(a, t)])
        for k in range(1, len(ids) - 1): tri += [ids[0], ids[k], ids[k + 1]]
    uv = vt[ti].copy()
    uv[:, 1] = 1 - uv[:, 1]
    r = dict(name=name, p=p[vi], n=nn[vi], uv=uv, w=w[vi], tri=np.array(tri, np.uint32))
    if colour is not None: r['c'] = colour[vi]
    return r


def tube(name, a, b, rings, bone_w, seg=36, vscale=1):
    """A band around an axis; rings = [(t, radius(angle array))]."""
    y = (b - a) / np.linalg.norm(b - a)
    ref = FWD if abs(y.dot(FWD)) < .8 else UP
    z = ref - y * ref.dot(y); z /= np.linalg.norm(z)
    x = np.cross(y, z)
    ang = np.linspace(0, 2 * np.pi, seg, endpoint=False)
    p, vt, f = [], [], []
    for j, (t, rad) in enumerate(rings):
        for i, an in enumerate(ang):
            p.append(a + (b - a) * t + (x * np.cos(an) + z * np.sin(an)) * rad[i]); vt.append([i / seg * 4, j / len(rings)])
    for j in range(len(rings) - 1):
        for i in range(seg):
            k = (i + 1) % seg
            f.append([(j * seg + i, j * seg + i), ((j + 1) * seg + i,) * 2, ((j + 1) * seg + k,) * 2, (j * seg + k,) * 2])
    p = np.array(p)
    n = normals(p, f)
    c = p - (a + np.outer((p - a) @ y, y))
    if (n * c).sum() < 0: f = [q[::-1] for q in f]
    return prim(name, p, np.tile(bone_w, (len(p), 1)), np.array(vt), f)


def radial_profile(pts, a, b, seg, pad):
    """Outer radius per angle of a point cloud around an axis, smoothed: used to fit bands snugly."""
    y = (b - a) / np.linalg.norm(b - a)
    ref = FWD if abs(y.dot(FWD)) < .8 else UP
    z = ref - y * ref.dot(y); z /= np.linalg.norm(z)
    x = np.cross(y, z)
    q = pts - a
    ang, rad = np.arctan2(q @ z, q @ x) % (2 * np.pi), np.hypot(q @ x, q @ z)
    r = np.zeros(seg)
    for i in range(seg):
        d = np.abs((ang - 2 * np.pi * i / seg + np.pi) % (2 * np.pi) - np.pi)
        near = d < 2 * np.pi / seg * 1.6
        r[i] = rad[near].max() if near.any() else 0
    r[r == 0] = r[r > 0].mean()
    for _ in range(2): r = np.maximum(r, (np.roll(r, 1) + np.roll(r, -1)) / 2)
    return r + pad


# ---------------------------------------------------------------- output
def write_glb(path, names, F, prims, height, floor):
    """dm -> metres, feet on the ground."""
    scale = height / (F['head'][1, 3] + 1.72 - floor)  # crown sits about 17 cm above the head joint
    S = lambda p: (p - [0, floor, 0]) * scale
    buf, views, acc = bytearray(), [], []
    def add(a, typ, comp, target=None, mm=False):
        while len(buf) % 4: buf.append(0)
        views.append({'buffer': 0, 'byteOffset': len(buf), 'byteLength': a.nbytes, **({'target': target} if target else {})})
        buf.extend(a.tobytes())
        e = {'bufferView': len(views) - 1, 'componentType': comp, 'count': len(a), 'type': typ}
        if mm: e['min'], e['max'] = a.min(0).tolist(), a.max(0).tolist()
        acc.append(e)
        return len(acc) - 1
    pr, mats = [], []
    for q in prims:
        if not len(q['p']): continue
        o = np.argsort(-q['w'], axis=1)[:, :4]
        w = np.take_along_axis(q['w'], o, 1)
        w = (w / np.maximum(w.sum(1, keepdims=True), 1e-9)).astype(np.float32)
        at = {'POSITION': add(S(q['p']).astype(np.float32), 'VEC3', 5126, 34962, True), 'NORMAL': add(q['n'].astype(np.float32), 'VEC3', 5126, 34962),
              'TEXCOORD_0': add(q['uv'].astype(np.float32), 'VEC2', 5126, 34962), 'JOINTS_0': add(o.astype(np.uint16), 'VEC4', 5123, 34962), 'WEIGHTS_0': add(w, 'VEC4', 5126, 34962)}
        if 'c' in q: at['COLOR_0'] = add(q['c'].astype(np.float32), 'VEC4', 5126, 34962)
        mats.append({'name': q['name'], 'doubleSided': True})
        pr.append({'attributes': at, 'indices': add(q['tri'], 'SCALAR', 5125, 34963), 'material': len(mats) - 1})
    rest, inv = [], []
    for n in names:
        m = F[n].copy()
        m[:3, 3] = S(m[:3, 3])
        rest.append(m); inv.append(np.linalg.inv(m).T)
    ibm = add(np.array(inv, np.float32).reshape(-1, 16), 'MAT4', 5126)
    nodes = [{'name': 'body', 'mesh': 0, 'skin': 0}] + [{'name': n.replace('.', '_'), 'matrix': np.round(rest[i].T.reshape(-1), 7).tolist()} for i, n in enumerate(names)]
    j = {'asset': {'version': '2.0'}, 'scene': 0, 'scenes': [{'nodes': [0, len(nodes)]}], 'nodes': nodes + [{'name': 'rig', 'children': list(range(1, len(nodes)))}],
         'meshes': [{'name': 'body', 'primitives': pr}], 'skins': [{'joints': list(range(1, len(nodes))), 'inverseBindMatrices': ibm}],
         'materials': mats, 'accessors': acc, 'bufferViews': views, 'buffers': [{'byteLength': len(buf)}]}
    js = json.dumps(j, separators=(',', ':')).encode()
    js += b' ' * (-len(js) % 4)
    buf += b'\0' * (-len(buf) % 4)
    with open(path, 'wb') as f:
        f.write(struct.pack('<4sII', b'glTF', 2, 28 + len(js) + len(buf)) + struct.pack('<I4s', len(js), b'JSON') + js + struct.pack('<I4s', len(buf), b'BIN\0') + buf)
    print(os.path.basename(path), sum(len(q['p']) for q in prims), 'verts', sum(len(q['tri']) for q in prims) // 3, 'tris', os.path.getsize(path) // 1024, 'KB')


def dress(v, suit, shoes, hair, shorts=True, bands=True, brow='eyebrow010', hair_puff=0):
    names, F, W = build_rig(v)
    prims, hidden = [], set()
    J = lambda n: joint(v, n)
    c = fit(v, W, f'{MH}/clothes/{suit}/{suit}.mhclo')
    comp = components(len(c['p']), c['f'])
    p, w = c['p'].copy(), c['w']
    lower = np.zeros(len(p), bool)
    for k in np.unique(comp):
        m = comp == k
        if p[m][:, 1].min() < J('lowerleg01.L____head')[1]: lower |= m
    HEM = .80
    if shorts:  # tennis shorts: the trousers cut above the knee and made loose
        t_all = np.full(len(p), -1.)
        for s, sg in (('.L', 1), ('.R', -1)):
            a, b = J('upperleg01' + s + '____head'), J('lowerleg01' + s + '____head')
            m = lower & (p[:, 0] * sg > 0)
            ax = b - a
            t = (p[m] - a) @ ax / ax.dot(ax)
            t_all[m] = t
            on = a + np.outer(t, ax)
            k = np.clip((t + .05) / HEM, 0, 1)[:, None]
            inner = np.clip(.35 - (p[m] - on)[:, :1] * sg, 0, 1)  # less flare between the legs
            p[m] = on + (p[m] - on) * (1 + (.30 - .16 * inner) * k * k)
            p[m] -= ax * np.maximum(t - HEM, 0)[:, None]  # an even hem
        keep = lambda q: min(t_all[k[0]] for k in q) < HEM - .02
        c['f'] = [q for q in c['f'] if not lower[q[0][0]] or keep(q)]
    up_f, lo_f = [q for q in c['f'] if not lower[q[0][0]]], [q for q in c['f'] if lower[q[0][0]]]
    nn = normals(p, c['f'])
    p[~lower] += nn[~lower] * .035  # the shirt hangs slightly away from the body
    prims += [prim('shirt', p, w, c['vt'], up_f), prim('shorts', p, w, c['vt'], lo_f)]
    hem_y = min(p[lower][:, 1].min(), 0) if shorts else -99
    hidden |= {i for i in c['dele'] if i < len(v) and (not shorts or v[i][1] > hem_y + .55)}
    s = fit(v, W, f'{MH}/clothes/{shoes}/{shoes}.mhclo')
    prims.append(prim('shoes', s['p'], s['w'], s['vt'], s['f']))
    hidden |= s['dele']
    body = [q for q in BODY_F if not all(k[0] in hidden for k in q)]
    prims.insert(0, prim('skin', v, W, BASE_VT, body))
    if hair:
        h = fit(v, W, f'{MH}/hair/{hair}/{hair}.mhclo')
        prims.append(prim('hair', h['p'] + normals(h['p'], h['f']) * hair_puff, h['w'], h['vt'], h['f']))
    e = fit(v, W, f'{MH}/eyes/low-poly/low-poly.mhclo')
    prims.append(prim('eyes', e['p'], e['w'], e['vt'], e['f']))
    b = fit(v, W, f'{MH}/eyebrows/{brow}/{brow}.mhclo')
    prims.append(prim('brows', b['p'], b['w'], b['vt'], b['f']))
    if bands:
        one = lambda n: np.eye(len(names))[names.index(n)]
        hd, seg = J('head____head'), 40
        cloud = np.vstack([v[:13380][W[:13380, names.index('head')] > .6]] + ([h['p']] if hair else []))
        ey = J('eye.L____head')
        a = np.array([0, ey[1] + .42, cloud[:, 2].mean()])
        ax = np.array([0, .30, -.055])  # tilted: high on the forehead, low at the back
        a[1] += .10
        d = cloud - a
        t = d @ ax / ax.dot(ax)
        r = radial_profile(cloud[(t > -.3) & (t < 1.2)], a, a + ax, seg, .035)
        prims.append(tube('headband', a, a + ax, [(0, r - .04), (.02, r - .004), (.2, r + .012), (.8, r + .012), (.98, r - .004), (1, r - .04)], one('head'), seg))
        for sd in ('.L', '.R'):
            el, wr = J('lowerarm01' + sd + '____head'), J('wrist' + sd + '____head')
            m = (W[:13380, names.index('farm2' + sd)] > .3) | (W[:13380, names.index('hand' + sd)] > .3)
            q = v[:13380][m]
            t = (q - el) @ (wr - el) / (wr - el).dot(wr - el)
            q = q[(t > .70) & (t < .96)]
            r = radial_profile(q, el, wr, 24, .03)
            prims.append(tube('wristband', el, wr, [(.70, r - .05), (.705, r), (.73, r + .03), (.93, r + .03), (.955, r), (.96, r - .05)], one('farm2' + sd), 24))
    return names, F, prims, s['p'][:, 1].min()


def crowd(path, gender, race):
    """Light spectators: the 741-vertex proxy, coloured by body region (UV.x): 0 shirt, .25 legs, .5 skin, .75 hair, 1 shoes."""
    v = person(gender, race, .4, .1, .4)
    names, F, W = build_rig(v)
    q = fit(v, W, f'{MH}/proxymeshes/proxy741/proxy741.proxy', f'{MH}/proxymeshes/proxy741/proxy741.obj')
    p, w, f = q['p'], q['w'], q['f']
    top = np.array(names)[w.argmax(1)]
    ey = joint(v, 'eye.L____head')
    reg = np.zeros(len(p))
    for i, b in enumerate(top):
        b0 = b.split('.')[0]
        if b0 in ('pelvis',) or b0.startswith(('thigh', 'shin')): reg[i] = .25
        elif b0.startswith(('foot', 'toes')): reg[i] = 1
        elif b0.startswith(('farm', 'hand', 'f1', 'f2', 'f3', 'f4', 'f5', 'neck')): reg[i] = .5
        elif b0 in ('head', 'eye'):
            hairline = p[i][1] > ey[1] + .62 or (p[i][2] < ey[2] - .95 and p[i][1] > ey[1] - (.55 if gender == 'male' else 1.3))
            reg[i] = .75 if hairline else .5
    n = normals(p, f)
    grow = np.select([reg == 0, reg == .25, reg == .75, reg == 1], [.16, .14, .16 if gender == 'male' else .30, .12], 0)
    p = p + n * grow[:, None]
    vt = np.array([[r, 1.] for r in reg])
    faces = []
    for a in f:
        r = np.median([reg[k[0]] for k in a])
        faces.append([(k[0], int(r * 4)) for k in a])
    vt = np.array([[k / 4, 1.] for k in range(5)])
    write_glb(path, names, F, [prim('crowd', p, w, vt, faces)], 1.76 if gender == 'male' else 1.66, p[:, 1].min())


M = 'macrodetails/'
CAST = {
    'you': dict(h=1.85, v=dict(race=('caucasian', 1), muscle=.55, thin=.35, height=.42, face=[('head/head-oval', .4), ('chin/chin-width-incr', .3), ('cheek/l-cheek-bones-incr', .4), ('cheek/r-cheek-bones-incr', .4)]), hair='short02', brow='eyebrow010'),
    'marrow': dict(h=1.8, v=dict(race=('caucasian', 1), muscle=.45, thin=.55, height=.30, face=[('head/head-rectangular', .5), ('nose/nose-hump-incr', .5), ('chin/chin-triangle', .4)]), hair='short01', brow='eyebrow001'),
    'veresk': dict(h=1.86, v=dict(race=('caucasian', .75, 'asian'), muscle=.60, thin=.30, height=.48, face=[('head/head-diamond', .5), ('nose/nose-scale-vert-incr', .3), ('eyebrows/eyebrows-trans-down', .5)]), hair='short04', brow='eyebrow012'),
    'hallgrim': dict(h=1.96, v=dict(race=('caucasian', 1), muscle=.70, thin=.10, height=.78, face=[('head/head-square', .6), ('chin/chin-prominent-incr', .5), ('chin/chin-width-incr', .5)]), hair='short03', brow='eyebrow001'),
    'castell': dict(h=1.88, v=dict(race=('caucasian', .45, 'african'), muscle=.80, thin=.25, height=.52, face=[('head/head-oval', .3), ('chin/chin-prominent-incr', .4), ('cheek/l-cheek-volume-decr', .5), ('cheek/r-cheek-volume-decr', .5)]), hair='afro01', brow='eyebrow010'),
}

if __name__ == '__main__':
    os.makedirs(OUT + '/models', exist_ok=True)
    only = sys.argv[1:]
    for n, s in CAST.items():
        if only and n not in only: continue
        names, F, prims, floor = dress(person('male', **s['v']), 'male_casualsuit06', 'shoes05', s['hair'], brow=s['brow'], hair_puff=0 if s['hair'] != 'afro01' else -.12)
        write_glb(f'{OUT}/models/{n}.glb', names, F, prims, s['h'], floor)
    if not only or 'official' in only:
        names, F, prims, floor = dress(person('male', ('caucasian', 1), .35, .05, .35), 'male_casualsuit01', 'shoes03', 'short03', shorts=False, bands=False)
        write_glb(f'{OUT}/models/official.glb', names, F, prims, 1.80, floor)
        names, F, prims, floor = dress(person('male', ('asian', .5, 'caucasian'), .25, .4, .05), 'male_casualsuit06', 'shoes06', 'short01', bands=False)
        write_glb(f'{OUT}/models/ballkid.glb', names, F, prims, 1.62, floor)
    if not only or 'crowd' in only:
        crowd(f'{OUT}/models/crowd_m.glb', 'male', ('caucasian', 1))
        crowd(f'{OUT}/models/crowd_f.glb', 'female', ('caucasian', 1))
