import sys, math
import numpy as np, bpy, bmesh, openvdb as vdb
OUT, HEADER = sys.argv[sys.argv.index('--') + 1:][:2]
CHROME, RUBBER, GOLD, DARK, SKIN = range(5)
A = np.array
def unit(v): v = A(v, float); return v / np.linalg.norm(v)

def frame(y, z=(0, 0, 1)):
    y = unit(y); x = np.cross(y, z); x = unit(x) if np.linalg.norm(x) > 1e-3 else A([1., 0, 0]); return np.stack([x, y, np.cross(x, y)])
def egg(c, r, y=(0, 1, 0), z=(0, 0, 1)):
    R, c, r = frame(y, z), A(c, float), A(r, float)
    def d(p):
        q = (p - c) @ R.T; a = np.linalg.norm(q / r, axis=-1); b = np.linalg.norm(q / r**2, axis=-1)
        return a * (a - 1) / np.maximum(b, 1e-9)
    return d
def cone(a, b, ra, rb):
    a, b = A(a, float), A(b, float); L = np.dot(b - a, b - a)
    def d(p): t = np.clip((p - a) @ (b - a) / L, 0, 1); return np.linalg.norm(p - a - t[..., None] * (b - a), axis=-1) - (ra + (rb - ra) * t)
    return d
def sleeve(rows, grow=.007):
    T = A(rows, float); y0, y1 = T[0, 0], T[-1, 0]; Y = np.linspace(y0, y1, 200); w = np.exp(-.5 * (np.arange(-30, 31) / 12)**2); w /= w.sum()
    cols = [np.convolve(np.pad(np.interp(Y, T[:, 0], T[:, i]), 30, 'edge'), w, 'valid') for i in range(1, 5)]
    def d(p):
        y = np.clip(p[..., 1], y0, y1); cx, cz, rx, rz = (np.interp(y, Y, c) for c in cols); rx, rz = rx + grow, rz + grow
        q = np.stack([(p[..., 0] - cx) / rx, (p[..., 1] - y) / .055, (p[..., 2] - cz) / rz], -1)
        return (np.linalg.norm(q, axis=-1) - 1) * np.minimum(rx, rz)
    return d
SKIN_UPPER = [(-.02, .005, .008, .078, .090), (.02, .007, .015, .080, .095), (.06, .007, .016, .089, .103), (.10, .010, .016, .098, .107), (.14, .014, .017, .106, .111), (.18, .017, .015, .109, .111), (.22, .016, .011, .107, .108), (.26, .016, .008, .105, .105), (.30, .015, .004, .103, .103), (.34, .015, .002, .102, .102), (.38, .016, .003, .094, .097), (.41, .02, .001, .072, .09)]
SKIN_FORE = [(.0, .004, .010, .090, .092), (.06, -.012, .003, .100, .096), (.10, -.013, .002, .099, .095), (.14, -.014, .001, .098, .095), (.18, -.016, 0, .096, .094), (.22, -.015, .001, .094, .092), (.26, -.012, .002, .089, .090), (.30, -.010, .002, .087, .088), (.34, -.013, 0, .078, .083), (.375, -.012, -.001, .066, .072), (.41, -.007, -.002, .045, .050)]
SKIN_BODY = [(-.41, 0, .008, .155, .150), (-.38, 0, .003, .186, .178), (-.337, 0, .001, .195, .187), (-.292, 0, -.001, .200, .190), (-.248, 0, -.001, .203, .189), (-.203, 0, -.002, .202, .187), (-.158, 0, -.005, .196, .183), (-.113, 0, -.006, .184, .177), (-.068, 0, -.006, .160, .162), (-.03, 0, 0, .125, .142)]
def melt(k, *shapes):
    def d(p):
        out = shapes[0](p)
        for s in shapes[1:]:
            b = s(p); h = np.maximum(k - np.abs(out - b), 0) / k; out = np.minimum(out, b) - h**3 * k / 6
        return out
    return d
def carve(k, a, b):
    def d(p): x, y = a(p), -b(p); h = np.maximum(k - np.abs(x - y), 0) / k; return np.maximum(x, y) + h**3 * k / 6
    return d

def sculpt(d, look, tris, lo, hi, cell=0.004, exact=None):
    lo, hi = A(lo, float), A(hi, float); n = np.ceil((hi - lo) / cell).astype(int)
    g = np.stack(np.meshgrid(*[lo[i] + np.arange(n[i]) * cell for i in range(3)], indexing='ij'), -1)
    f = d(g).astype(np.float32); G = vdb.FloatGrid(background=1.0); G.copyFromArray(f / cell)
    pts, _, quads = G.convertToPolygons(isovalue=0.0, adaptivity=0.0)
    pts = pts * cell + lo
    me = bpy.data.meshes.new('m'); me.from_pydata(pts.tolist(), [], quads.tolist()); ob = bpy.data.objects.new('m', me); bpy.context.collection.objects.link(ob)
    sm = ob.modifiers.new('s', 'SMOOTH'); sm.factor = .5; sm.iterations = 6
    de = ob.modifiers.new('d', 'DECIMATE'); de.ratio = tris / (2 * len(quads))
    ev = ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh(); ev.calc_loop_triangles()
    v = A([x.co for x in ev.vertices]); t = A([x.vertices for x in ev.loop_triangles])
    d = exact or d
    for _ in range(3):
        e = 1e-4; N = np.stack([d(v + e * np.eye(3)[i]) - d(v - e * np.eye(3)[i]) for i in range(3)], -1) / (2 * e)
        N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9); v = v - N * d(v)[:, None] * .8
    bpy.data.objects.remove(ob)
    return [(v, N, t, np.full(len(v), look))]

def turned(profile, look, axis=(0, 1, 0), at=(0, 0, 0), round_=.006, seg=36, squash=1.0, steps=4):
    P = A(profile, float); pts = [P[0]]
    for i in range(1, len(P) - 1):
        a, b, c = P[i-1], P[i], P[i+1]; r = min(round_, .48 * np.linalg.norm(b - a), .48 * np.linalg.norm(c - b)); s, e = b + unit(a - b) * r, b + unit(c - b) * r
        for k in range(steps + 1): t = k / steps; pts.append((1-t)**2 * s + 2 * t * (1-t) * b + t * t * e)
    pts.append(P[-1]); P = A(pts); P = P[np.r_[True, np.linalg.norm(np.diff(P, axis=0), axis=1) > 1e-6]]
    e = np.diff(P, axis=0); e /= np.linalg.norm(e, axis=1, keepdims=True); w = np.vstack([e[:1], e[:-1] + e[1:], e[-1:]])
    if P[0][1] < 1e-6: w[0] = [0, 1]
    if P[-1][1] < 1e-6: w[-1] = [0, -1]
    n = np.stack([-w[:, 1], w[:, 0]], 1); n /= np.linalg.norm(n, axis=1, keepdims=True)
    R = frame(axis); v, N, t = [], [], []; m = seg + 1
    for (y, r), (ny, nr) in zip(P, n):
        for k in range(m):
            a = 2 * math.pi * k / seg; c, s = math.cos(a), math.sin(a)
            v.append(A([c * r, y, s * r * squash]) @ R + at); N.append(unit(A([c * nr, ny, s * nr / squash])) @ R)
    for i in range(len(P) - 1):
        for k in range(seg): a, b = i * m + k, i * m + k + 1; t += [[a, a + m, b], [b, a + m, b + m]]
    return [(A(v), A(N), A(t), np.full(len(v), look))]
def tube(points, r, look, seg=12):
    p = A(points, float); T = np.gradient(p, axis=0); T /= np.linalg.norm(T, axis=1, keepdims=True); v, N, t = [], [], []; x = unit(np.cross(T[0], [.3, .5, .8])); m = seg + 1
    for i in range(len(p)):
        x = unit(x - T[i] * np.dot(x, T[i])); y = np.cross(T[i], x)
        for k in range(m): a = 2 * math.pi * k / seg; n = x * math.cos(a) + y * math.sin(a); v.append(p[i] + n * r); N.append(n)
    for i in range(len(p) - 1):
        for k in range(seg): a, b = i * m + k, i * m + k + 1; t += [[a, a + m, b], [b, a + m, b + m]]
    return [(A(v), A(N), A(t), np.full(len(v), look))]
def letters(text, size, depth, look, at, x, up):
    cu = bpy.data.curves.new('t', 'FONT'); cu.body = text; cu.size = size; cu.extrude = depth; cu.bevel_depth = depth * .6; cu.bevel_resolution = 1; cu.resolution_u = 2; cu.align_x = 'CENTER'; cu.align_y = 'CENTER'
    ob = bpy.data.objects.new('t', cu); bpy.context.collection.objects.link(ob); bpy.context.view_layer.update()
    me = ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh(); me.calc_loop_triangles()
    v = A([q.co for q in me.vertices]); t = A([q.vertices for q in me.loop_triangles]); ln = A([q.normal for q in me.loop_triangles]); nn = np.zeros_like(v)
    ar = A([q.area for q in me.loop_triangles])
    for k in range(3): np.add.at(nn, t[:, k], ln * ar[:, None])
    nn /= np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-12)
    x, up = unit(x), unit(up); z = np.cross(up, x)
    B = np.stack([x, up, z]); bpy.data.objects.remove(ob); return [(v @ B + at, nn @ B, t, np.full(len(v), look))]

models = {}
def model(name, *parts):
    v, n, t, l = [], [], [], []; base = 0
    for p in [q for part in parts for q in part]:
        a, b, c = (p[0][p[2][:, i]] for i in range(3)); flip = np.einsum('ij,ij->i', np.cross(b - a, c - a), p[1][p[2]].sum(1)) < 0
        T = p[2].copy(); T[flip] = T[flip][:, [0, 2, 1]]
        area = np.linalg.norm(np.cross(b - a, c - a), axis=1); T = T[area > 1e-10]
        v.append(p[0]); n.append(p[1]); t.append(T + base); l.append(p[3]); base += len(p[0])
    v, n, t, l = np.vstack(v), np.vstack(n), np.vstack(t), np.concatenate(l)
    used = np.unique(t); re = np.zeros(len(v), int); re[used] = np.arange(len(used)); models[name] = (v[used], n[used], re[t], l[used]); print(name, len(used), 'points', len(t), 'triangles')

def weight(s):
    X = lambda pr: [(p * s, r) for p, r in pr][::1 if s > 0 else -1]
    return (turned(X([(.076, .0), (.076, .030), (.086, .030), (.086, .0)]), GOLD, (1, 0, 0), round_=.004, seg=24, steps=2)
        + turned(X([(.084, .0), (.084, .078), (.130, .078), (.130, .0)]), RUBBER, (1, 0, 0), round_=.014, seg=40, steps=5)
        + turned(X([(.128, .0), (.128, .062), (.168, .062), (.168, .0)]), RUBBER, (1, 0, 0), round_=.013, seg=40, steps=4)
        + turned(X([(.105, .0), (.105, .0795), (.109, .0795), (.109, .0)]), GOLD, (1, 0, 0), round_=.0015, seg=40, steps=1)
        + turned(X([(.165, .0), (.165, .047), (.172, .047), (.172, .040), (.170, .036), (.170, .0)]), CHROME, (1, 0, 0), round_=.003, seg=36, steps=2)
        + letters('HV', .040, .0014, GOLD, (.1712 * s, 0, 0), (0, 0, s), (0, 1, 0)))
grip = [(-.08, 0), (-.08, .0145), (-.055, .0165), (-.03, .0178), (0, .0185), (.03, .0178), (.055, .0165), (.08, .0145), (.08, 0)]
rings = sum([turned([(x - .0032, .0100), (x - .0032, .0192), (x + .0032, .0192), (x + .0032, .0100)], DARK, (1, 0, 0), round_=.0028, seg=18, steps=2) for x in (-.048, -.036, -.024, -.012, 0, .012, .024, .036, .048)], [])
model('kDumbbell', turned(grip, CHROME, (1, 0, 0), round_=.008, seg=24, steps=2), rings, weight(1), weight(-1))

X = (1, 0, 0); at = (.0, .004, 0)
model('kWatch', turned([(-.016, .066), (-.016, .078), (.016, .072), (.016, .060)], RUBBER, at=(-.004, -.012, 0), round_=.005, seg=36, steps=3),
    turned([(.066, 0), (.066, .032), (.071, .0355), (.085, .0355), (.085, .0)], CHROME, X, at, round_=.004, seg=40, steps=3),
    turned([(.082, .027), (.0865, .0285), (.0885, .0315), (.0865, .0345), (.082, .035)], GOLD, X, at, round_=.002, seg=40, steps=2), turned([(.0845, 0), (.0845, .029), (.0857, .029), (.0857, 0)], DARK, X, at, round_=.0006, seg=32, steps=1),
    turned([(.035, 0), (.035, .0045), (.0425, .0045), (.0425, 0)], GOLD, (0, 0, 1), (.077, .0, 0), round_=.0015, seg=14, steps=2))

SHOULDER, ELBOW, WRIST = A([-.1299, -.0360, -.0106]), A([-.2336, -.4286, -.0206]), A([-.2714, -.7939, .0836])
UP3 = A([[-.93763, -.25546, -.23579], [.25382, -.96651, .03782], [-.23756, -.02439, .97107]])
FO3 = A([[.89090, -.09902, -.44327], [-.20739, -.95695, -.20306], [-.40408, .27283, -.87309]])
REST = (SHOULDER, UP3, ELBOW, FO3, WRIST)
_a = math.radians(-48); OUT_ = A([[math.cos(_a), -math.sin(_a), 0], [math.sin(_a), math.cos(_a), 0], [0, 0, 1]])
ELBOW, WRIST = SHOULDER + OUT_ @ (ELBOW - SHOULDER), SHOULDER + OUT_ @ (WRIST - SHOULDER); UP3, FO3 = OUT_ @ UP3, OUT_ @ FO3
def rows(T, grow=.007):
    T = A(T, float); Y = np.linspace(T[0, 0], T[-1, 0], 200); w = np.exp(-.5 * (np.arange(-30, 31) / 12)**2); w /= w.sum()
    return Y, [np.convolve(np.pad(np.interp(Y, T[:, 0], T[:, i]), 30, 'edge'), w, 'valid') + (grow if i > 2 else 0) for i in range(1, 5)]
RU, RF, RB = rows(SKIN_UPPER), rows(SKIN_FORE), rows(SKIN_BODY)
def on(R, y, d, lift):
    cx, cz, rx, rz = (np.interp(y, R[0], c) for c in R[1]); d = A(d) / np.hypot(*d); r = 1 / math.hypot(d[0] / rx, d[1] / rz); return A([cx + d[0] * (r + lift), y, cz + d[1] * (r + lift)])
def body(deg, y, lift=0.): a = math.radians(deg); return on(RB, y, (-math.sin(a), math.cos(a)), lift)
F_ = A([-.65, .76]); L_ = A([-.76, -.65]); F_ = F_ / np.hypot(*F_); L_ = L_ / np.hypot(*L_)
if (REST[1] @ A([L_[0], 0, L_[1]]))[0] > 0: L_ = -L_
def arm(deg, y, lift=0.): a = math.radians(deg); return SHOULDER + UP3 @ on(RU, y, F_ * math.cos(a) + L_ * math.sin(a), lift)
fz, fx = REST[3].T @ A([0, 0, 1.]), REST[3].T @ A([-1., 0, 0])
def fore(deg, y, lift=0.): a = math.radians(deg); d = fz * math.cos(a) + fx * math.sin(a); return ELBOW + FO3 @ on(RF, y, (d[0], d[2]), lift)
def curve(P, n=14):
    P = np.vstack([2 * P[0] - P[1], P, 2 * P[-1] - P[-2]]); out = []
    for i in range(1, len(P) - 2):
        for t in np.arange(n) / n: out.append(.5 * (2 * P[i] + (P[i+1] - P[i-1]) * t + (2 * P[i-1] - 5 * P[i] + 4 * P[i+1] - P[i+2]) * t**2 + (3 * P[i] - P[i-1] - 3 * P[i+1] + P[i+2]) * t**3))
    return np.vstack([out, P[-2:-1]])
def fibre(*pr):
    P = curve(A([A(p) for p, _ in pr])); r = curve(A([[x, 0, 0] for _, x in pr]))[:, 0]; lo, hi = P.min(0) - r.max() - .035, P.max(0) + r.max() + .035
    def d(p):
        out = np.full(p.shape[:-1], .2); m = np.all((p > lo) & (p < hi), -1); q = p[m]
        if not len(q): return out
        best = np.full(len(q), 9.)
        for i in range(len(P) - 1):
            e = P[i+1] - P[i]; t = np.clip((q - P[i]) @ e / max(e @ e, 1e-12), 0, 1); best = np.minimum(best, np.linalg.norm(q - P[i] - t[:, None] * e, axis=1) - r[i] - (r[i+1] - r[i]) * t)
        out[m] = best; return out
    return d
def pad(deg, y, w, h, r, lift):
    c = body(deg, y, lift); f = unit(c * [1, 0, 1]); s = np.cross([0, 1, 0], f)
    def d(p): q = p - c; a = np.stack([np.maximum(np.abs(q @ s) - w, 0), np.maximum(np.abs(q[..., 1]) - h, 0), q @ f], -1); return np.linalg.norm(a, axis=-1) - r
    return d
B, U, O = body, arm, fore
def sheet(k, *f): return melt(k, *[fibre(*x) for x in f])
IN = arm(-12, .135, -.020)
PEC = sheet(.030,
    [(B(26, -.030, -.012), .012), (B(40, -.055, -.008), .030), (arm(12, .110, -.018), .024)],
    [(B(9, -.042, -.014), .014), (B(30, -.078, -.012), .035), (B(47, -.082, .000), .032), (arm(4, .118, -.018), .027)],
    [(B(5, -.078, -.016), .017), (B(26, -.104, -.012), .038), (B(48, -.102, .002), .035), (arm(-4, .126, -.018), .029)],
    [(B(4, -.112, -.018), .020), (B(25, -.131, -.012), .040), (B(49, -.122, .003), .036), (arm(-12, .134, -.018), .029)],
    [(B(4, -.146, -.018), .020), (B(24, -.157, -.013), .040), (B(48, -.143, .002), .035), (arm(-20, .140, -.019), .027)],
    [(B(6, -.176, -.018), .018), (B(25, -.180, -.017), .035), (B(46, -.162, -.004), .029), (arm(-28, .144, -.020), .023)])
DELT = [sheet(.024, [((-.080, -.012, .098), .012), (U(20, .035, -.012), .034), (U(48, .115, -.014), .036), (U(78, .205, -.014), .014)],
                    [((-.108, .004, .066), .014), (U(48, .028, -.010), .036), (U(64, .110, -.013), .038), (U(82, .210, -.014), .014)]),
        sheet(.024, [((-.142, .022, .020), .016), (U(78, .020, -.008), .038), (U(80, .100, -.010), .042), (U(86, .215, -.014), .015)],
                    [((-.142, .020, -.022), .016), (U(104, .022, -.008), .038), (U(98, .102, -.010), .042), (U(90, .215, -.014), .015)]),
        sheet(.024, [((-.116, .006, -.066), .014), (U(132, .030, -.010), .036), (U(118, .110, -.013), .038), (U(95, .210, -.014), .014)],
                    [((-.085, -.014, -.108), .012), (U(160, .040, -.012), .034), (U(136, .120, -.014), .036), (U(99, .205, -.014), .014)])]
BICEPS = [[(U(24, .070, -0.0090), .016), (U(20, .150, -0.0070), .034), (U(17, .235, -0.0020), .041), (U(12, .305, -0.0050), .032), (U(3, .378, -0.0010), .011)],
          [(U(-24, .070, -0.0090), .018), (U(-21, .150, -0.0070), .036), (U(-18, .230, -0.0030), .042), (U(-12, .300, -0.0050), .032), (U(-3, .378, -0.0010), .011)]]
ARM = [[(U(60, .200, -0.0085), .016), (U(56, .285, -0.0055), .027), (U(40, .365, -0.0065), .016)],
       [(U(-62, .220, -0.0085), .014), (U(-55, .300, -0.0055), .023), (U(-35, .370, -0.0065), .014)],
       [(U(128, .075, -0.0105), .018), (U(126, .145, -0.0045), .037), (U(134, .215, -0.0065), .034), (U(158, .300, -0.0045), .012), (U(178, .385, 0.0035), .012)],
       [(U(-125, .060, -0.0105), .020), (U(-132, .150, -0.0055), .041), (U(-140, .235, -0.0055), .039), (U(-160, .315, -0.0045), .014), (U(180, .390, 0.0035), .012)],
       [(U(-118, .270, -0.0065), .016), (U(-125, .330, -0.0055), .022), (U(-150, .385, -0.0025), .012)],
       [(U(176, .245, -0.0045), .012), (U(178, .320, 0.0005), .015), (U(180, .400, 0.0035), .017)]]
FOREARM = [[(U(72, .310, -0.0095), .016), (O(48, .030, -0.0055), .030), (O(32, .110, -0.0075), .033), (O(18, .205, -0.0085), .022), (O(8, .335, -.0040), .0070), (O(8, .410, -.0125), .0050)],
           [(U(92, .345, -0.0095), .014), (O(74, .055, -0.0055), .027), (O(64, .145, -0.0075), .027), (O(48, .240, -0.0055), .014), (O(36, .335, -.0040), .0070), (O(36, .410, -.0125), .0050)],
           [(O(104, .010, -0.0095), .018), (O(104, .100, -0.0055), .028), (O(97, .195, -0.0065), .022), (O(84, .335, -.0040), .0070), (O(84, .410, -.0125), .0050)],
           [(O(142, .020, -0.0095), .018), (O(138, .115, -0.0065), .026), (O(130, .215, -0.0065), .020), (O(118, .335, -.0040), .0070), (O(118, .410, -.0125), .0050)],
           [(O(178, -.005, -0.0015), .020), (O(172, .060, -0.0075), .018), (O(168, .200, -0.0045), .010), (O(165, .335, -.0040), .0070), (O(165, .410, -.0125), .0050)],
           [(O(-150, .015, -0.0095), .020), (O(-145, .105, -0.0065), .031), (O(-134, .210, -0.0065), .021), (O(-120, .335, -.0040), .0070), (O(-120, .410, -.0125), .0050)],
           [(O(-112, .010, -0.0095), .021), (O(-102, .105, -0.0055), .033), (O(-88, .205, -0.0065), .021), (O(-78, .335, -.0040), .0070), (O(-78, .410, -.0125), .0050)],
           [(U(-48, .360, -0.0095), .016), (O(-52, .035, -0.0065), .026), (O(-32, .115, -0.0075), .021), (O(-8, .180, -0.0075), .010)]]
TRAPS = [sheet(.034, [((-.012, .050, -.052), .024), ((-.062, .020, -.050), .028), ((-.122, .012, -.016), .016)], [((-.012, .030, -.080), .026), ((-.066, .006, -.074), .030), ((-.122, .004, -.044), .016)],
                     [(B(176, -.040, -.020), .026), (B(152, -.040, -.016), .029), ((-.112, -.008, -.080), .015)], [(B(177, -.082, -.020), .026), (B(158, -.070, -.017), .027), (B(141, -.050, -.012), .013)]),
         sheet(.032, [(B(178, -.130, -.018), .022), (B(164, -.103, -.015), .023), (B(146, -.070, -.010), .012)], [(B(178, -.180, -.017), .019), (B(168, -.140, -.013), .020), (B(151, -.088, -.010), .011)], [(B(179, -.235, -.016), .015), (B(172, -.180, -.012), .016), (B(156, -.106, -.010), .010)])]
BACK = [sheet(.026, [(B(156, -.112, -.015), .018), (B(138, -.108, -.013), .029), (arm(170, .040, -.018), .016)], [(B(154, -.142, -.015), .016), (B(136, -.132, -.013), .025), (arm(178, .055, -.018), .014)]),
        sheet(.012, [(B(148, -.172, -.016), .017), (B(130, -.158, -.010), .030), (arm(-150, .110, -.018), .016)]),
        sheet(.040, [(B(168, -.215, -.022), .024), (B(140, -.196, -.018), .040), (B(108, -.160, -.004), .036), (arm(-112, .100, -.016), .018)], [(B(166, -.265, -.022), .024), (B(134, -.232, -.019), .043), (B(103, -.185, -.003), .038), (arm(-105, .108, -.016), .018)],
                    [(B(163, -.315, -.022), .024), (B(130, -.270, -.021), .042), (B(100, -.210, -.006), .036), (arm(-98, .116, -.016), .017)], [(B(158, -.365, -.021), .022), (B(127, -.310, -.023), .038), (B(98, -.240, -.012), .031), (arm(-90, .122, -.016), .014)]),
        sheet(.030, [(B(179, -.075, -.024), .020), (B(179, -.140, -.021), .023), (B(179, -.240, -.022), .018)]),
        sheet(.010, [(B(170, -.225, -.020), .022), (B(168, -.300, -.014), .029), (B(168, -.370, -.015), .029), (B(171, -.435, -.020), .020)])]
SERR = [[(B(94, y + .004, -.006), .013), (B(78, y - .016, -.001), .0170), (B(58, y - .046, -.004), .008)] for y in (-.176, -.210, -.244, -.278)]
OBL = sheet(.020, [(B(80, -.300, -.010), .018), (B(64, -.330, -.009), .024), (B(44, -.368, -.013), .018), (B(30, -.395, -.020), .012)], [(B(94, -.315, -.012), .022), (B(76, -.360, -.009), .028), (B(52, -.392, -.014), .020), (B(36, -.408, -.022), .012)], [(B(112, -.335, -.015), .022), (B(98, -.375, -.012), .026), (B(80, -.402, -.017), .020), (B(64, -.415, -.024), .012)])
ABS = [pad(13.6, -.2215, .0205, .0060, .0260, -.0145), pad(13.6, -.2800, .0205, .0065, .0265, -.0140), pad(12.8, -.3385, .0190, .0070, .0260, -.0145), pad(10.6, -.3960, .0120, .0170, .0230, -.0150)]
BONES = [[(B(8, -.026, -.004), .010), (B(30, -.012, .002), .009), ((-.132, .012, .036), .010)]]
SKINS = melt(.045, sleeve(SKIN_BODY), lambda p: sleeve(SKIN_UPPER)((p - SHOULDER) @ UP3), lambda p: sleeve(SKIN_FORE)((p - ELBOW) @ FO3))
def pair(f, uneven=0):
    def d(p):
        q = np.concatenate([-np.abs(p[..., :1]), p[..., 1:]], -1)
        if uneven: q[..., 1] += uneven * np.tanh(p[..., 0] / .008) * np.exp(-((p[..., 1] + .29) / .075)**2) / (1 + np.exp(-(p[..., 2] - .08) / .02))
        return f(q)
    return d
def ALL(p):
    m = melt(.008, PEC, *DELT, *TRAPS, *BACK, melt(.022, OBL, melt(.013, *ABS)), *[fibre(*x) for x in BICEPS + ARM + FOREARM + SERR + BONES]); return melt(.014, SKINS, m)(p)
def fast(f, cell=.03):
    def d(p):
        if p.ndim < 4: return f(p)
        base = SKINS(p); near = base < .075; out = np.maximum(base - .06, .012); out[near] = f(p[near]); return out
    return d
MUSCLE = pair(ALL, .004); PLAIN = pair(SKINS)
model('kMuscles', sculpt(pair(fast(ALL), .004), SKIN, 13000, (-.92, -.78, -.27), (.92, .11, .27), .0048, MUSCLE))
v, n = models['kMuscles'][:2]
tri = models['kMuscles'][2]; edges = np.unique(np.sort(np.vstack([tri[:, [0, 1]], tri[:, [1, 2]], tri[:, [2, 0]]]), 1), axis=0); links = np.bincount(edges.ravel(), minlength=len(v))[:, None]
def even(x):
    out = np.zeros_like(x); np.add.at(out, edges[:, 0], x[edges[:, 1]]); np.add.at(out, edges[:, 1], x[edges[:, 0]]); return out / links
def slope_of(f, p): e = 1e-4; g = np.stack([f(p + e * np.eye(3)[i]) - f(p - e * np.eye(3)[i]) for i in range(3)], -1); return g / np.maximum(np.linalg.norm(g, axis=1, keepdims=True), 1e-12)
def onto(f, p, times):
    for _ in range(times): p = p - slope_of(f, p) * np.clip(f(p), -.03, .03)[:, None] * .7
    return p
NORMAL_ = melt(.022, SKINS, egg((0, -.337, 0), (.194, .122, .184))); PLAIN = pair(NORMAL_)
soft = onto(PLAIN, v.copy(), 8)
for _ in range(12): soft = onto(PLAIN, soft + (even(soft) - soft) * .5, 1)
soft = onto(PLAIN, soft, 6); N = slope_of(PLAIN, soft)
def ROUND(p):
    S0, U0, E0, O0, W0 = SHOULDER, UP3, ELBOW, FO3, WRIST
    trunk = melt(.05, egg((0, -.255, .004), (.196, .215, .188)), egg((0, -.115, -.012), (.168, .125, .160)))
    chest = egg((-.045, -.130, .085), (.125, .095, .085), y=(.25, 1, 0))
    up = melt(.035, cone(S0, S0 + U0 @ A([.016, .36, .006]), .098, .094), egg(S0 + U0 @ A([.004, .02, .012]), (.105, .115, .105)), egg(S0 + U0 @ A([-.02, .21, .04]), (.085, .13, .080)))
    lo = melt(.035, egg(E0, (.094, .080, .090)), cone(E0 + O0 @ A([-.012, .07, .002]), E0 + O0 @ A([-.013, .20, .001]), .094, .086), cone(E0 + O0 @ A([-.013, .19, .001]), W0, .086, .040))
    return melt(.03, NORMAL_, melt(.045, melt(.07, trunk, chest), melt(.03, up, lo)))(p)
FAT = pair(ROUND)
fat = soft.copy()
for k in range(1, 9): fat = onto(lambda p: (1 - k / 8) * PLAIN(p) + k / 8 * FAT(p), fat + (even(fat) - fat) * .3, 2)
fat = onto(FAT, fat, 6)
fatSlope = slope_of(FAT, fat); far = np.linalg.norm(fat - soft, axis=1) * 1000; print('fat: off by', np.abs(FAT(fat)).max().round(5), 'mm rounder than normal: middle', np.median(far).round(1), 'most', far.max().round(1), 'line of points inside', (PLAIN(fat) < -.001).sum())
shade = np.mean([np.clip(1 - MUSCLE(v + n * h) / h, 0, 1) for h in (.008, .018, .035)], 0)
def share(v):
    q = v * [-1, 1, 1] if False else np.c_[-np.abs(v[:, 0]), v[:, 1:]]; step = lambda x: (lambda t: t * t * (3 - 2 * t))(np.clip(x, 0, 1))
    trunk, upper = sleeve(SKIN_BODY)(q), sleeve(SKIN_UPPER)((q - SHOULDER) @ UP3); a = step(.5 + (trunk - upper) / .10) * step((-q[:, 0] - .055) / .085); along = ((q - ELBOW) @ (UP3[:, 1] + FO3[:, 1]) / 2)
    below = step(.5 + along / .075); w = np.zeros((len(v), 5)); left = v[:, 0] < 0
    w[:, 0] = 1 - a; w[left, 1], w[left, 2] = (a * (1 - below))[left], (a * below)[left]; w[~left, 3], w[~left, 4] = (a * (1 - below))[~left], (a * below)[~left]; return w
def rest(p, w):
    out = w[:, :1] * p
    for side, k in ((1, 1), (-1, 3)):
        m = A([side, 1, 1.]); q = p * m
        out = out + w[:, k:k+1] * ((REST[0] + ((q - SHOULDER) @ UP3) @ REST[1].T) * m) + w[:, k+1:k+2] * ((REST[2] + ((q - ELBOW) @ FO3) @ REST[3].T) * m)
    return out
weights = share(v)
for _ in range(3): weights = weights + (even(weights) - weights) * .5
skinned = dict(soft=soft, softSlope=N, fat=fat, fatSlope=fatSlope, shade=shade, share=weights)

S = 1 / 26000
np.savez(OUT + '/models.npz', **{f'{k}_{i}': x for k, m in models.items() for i, x in enumerate(m)}, **{'skin_' + k: x for k, x in skinned.items()})
with open(HEADER, 'w', newline='\n') as f:
    f.write('''#pragma once
#include <cstdint>
#include <span>

struct ModelData { std::span<int16_t const> at; std::span<int8_t const> slope; std::span<uint16_t const> triangles; };
struct ThingData : ModelData { std::span<uint16_t const> looks; };
struct MuscleData : ModelData { std::span<int16_t const> softAt; std::span<int8_t const> softSlope; std::span<int16_t const> fatAt; std::span<int8_t const> fatSlope; std::span<uint8_t const> depth, chest, upper; };
struct Joint { float at[3], x[3], y[3], z[3]; };
namespace models {
inline constexpr float kModelStep = 1.0f / 26000;
''')
    def put(ty, name, a):
        f.write(f'inline constexpr {ty} {name}[]{{'); line = ''
        for x in np.asarray(a).ravel():
            s = f'{x},'
            if len(line) + len(s) > 150: f.write('\n' + line); line = ''
            line += s
        f.write('\n' + line.rstrip(',') + '};\n')
    def points(a): q = np.round(a / S).astype(int); assert abs(q).max() < 32767 and len(a) < 65536; return q
    def slopes(a): return np.round(a * 127).astype(int)
    def share_(a): return np.round(np.clip(a, 0, 1) * 255).astype(int)
    for k, (v, n, t, l) in models.items():
        put('int16_t', k + 'At', points(v)); put('int8_t', k + 'Slope', slopes(n)); put('uint16_t', k + 'Triangles', t)
        if k == 'kMuscles':
            w = skinned['share']; put('int16_t', k + 'SoftAt', points(skinned['soft'])); put('int8_t', k + 'SoftSlope', slopes(skinned['softSlope'])); put('int16_t', k + 'FatAt', points(skinned['fat'])); put('int8_t', k + 'FatSlope', slopes(skinned['fatSlope']))
            put('uint8_t', k + 'Depth', share_(skinned['shade'])); put('uint8_t', k + 'Chest', share_(w[:, 0])); put('uint8_t', k + 'Upper', share_(w[:, 1] + w[:, 3]))
            f.write(f'inline constexpr MuscleData {k}{{{{{k}At, {k}Slope, {k}Triangles}}, {k}SoftAt, {k}SoftSlope, {k}FatAt, {k}FatSlope, {k}Depth, {k}Chest, {k}Upper}};\n')
            for name, p, m in (('kUpperArm', SHOULDER, UP3), ('kForearm', ELBOW, FO3)):
                f.write(f'inline constexpr Joint {name}{{' + ', '.join('{' + ', '.join(f'{x:.6f}f' for x in r) + '}' for r in (p, m[:, 0], m[:, 1], m[:, 2])) + '};\n')
        else:
            cut = np.r_[0, np.flatnonzero(np.diff(l)) + 1, len(l)]; put('uint16_t', k + 'Looks', [int(x) for i in range(len(cut) - 1) for x in (cut[i+1] - cut[i], l[cut[i]])])
            f.write(f'inline constexpr ThingData {k}{{{{{k}At, {k}Slope, {k}Triangles}}, {k}Looks}};\n')
    f.write('}  // namespace models\n')
