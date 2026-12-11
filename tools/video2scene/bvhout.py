"""MediaPipe 3D body pose -> BVH motion file (in place, metres, T-pose skeleton with standard names).
Names (Hips, Spine, Neck, Head, LeftArm, LeftForeArm, LeftHand, LeftUpLeg, LeftLeg, LeftFoot ...) are mapped by the engine's retargeter."""
import numpy as np, math

def _unit(v):
    n = np.linalg.norm(v); return v / n if n > 1e-9 else v

def _arc(u, v):
    u, v = _unit(np.asarray(u, float)), _unit(np.asarray(v, float)); d = float(np.dot(u, v))
    if d < -0.99999:
        ax = np.array([1., 0, 0]) if abs(u[0]) < .9 else np.array([0, 1., 0]); c = _unit(np.cross(u, ax))
        return _axis(c, math.pi)
    c = np.cross(u, v); w = 1 + d; q = np.array([c[0], c[1], c[2], w]); q /= np.linalg.norm(q)
    return _quat_mat(q)

def _axis(a, ang):
    x, y, z = a; c, s = math.cos(ang), math.sin(ang); C = 1 - c
    return np.array([[c + x*x*C, x*y*C - z*s, x*z*C + y*s], [y*x*C + z*s, c + y*y*C, y*z*C - x*s], [z*x*C - y*s, z*y*C + x*s, c + z*z*C]])

def _quat_mat(q):
    x, y, z, w = q
    return np.array([[1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w)], [2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w)], [2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)]])

def _euler_zyx(R):
    b = -math.asin(max(-1., min(1., R[2, 0])))
    if abs(R[2, 0]) < 0.99999:
        a = math.atan2(R[1, 0], R[0, 0]); c = math.atan2(R[2, 1], R[2, 2])
    else:
        a = math.atan2(-R[0, 1], R[1, 1]); c = 0.
    return a, b, c

# COCO-17 indices: 0 nose,1 Leye,2 Reye,3 Lear,4 Rear,5 Lsh,6 Rsh,7 Lel,8 Rel,9 Lwr,10 Rwr,11 Lhip,12 Rhip,13 Lkn,14 Rkn,15 Lank,16 Rank
# (video2scene stores the MediaPipe subset in this order: [0,2,5,7,8,11,...] -> position 0 nose,1 Leye,2 Reye,3 Lear,4 Rear ...)
SK = [  # name, parent, offset
 ("Hips", None, (0, 0, 0)), ("Spine", "Hips", (0, 0, 0)), ("Neck", "Spine", (0, 0.50, 0)), ("Head", "Neck", (0, 0.12, 0)),
 ("LeftArm", "Spine", (0.18, 0.48, 0)), ("LeftForeArm", "LeftArm", (0.224, -0.168, 0)), ("LeftHand", "LeftForeArm", (0.2, -0.15, 0)),
 ("RightArm", "Spine", (-0.18, 0.48, 0)), ("RightForeArm", "RightArm", (-0.224, -0.168, 0)), ("RightHand", "RightForeArm", (-0.2, -0.15, 0)),
 ("LeftUpLeg", "Hips", (0.09, 0, 0)), ("LeftLeg", "LeftUpLeg", (0, -0.42, 0)), ("LeftFoot", "LeftLeg", (0, -0.42, 0)),
 ("RightUpLeg", "Hips", (-0.09, 0, 0)), ("RightLeg", "RightUpLeg", (0, -0.42, 0)), ("RightFoot", "RightLeg", (0, -0.42, 0))]
END = {"Head": (0, 0.15, 0), "LeftHand": (0.064, -0.048, 0), "RightHand": (-0.064, -0.048, 0), "LeftFoot": (0, -0.05, 0.12), "RightFoot": (0, -0.05, 0.12)}
HIPS_H = 0.92

def write_bvh(path, kp3, fps, smooth=0.55):
    P = np.array(kp3, float)[:, :, :4]      # N x 17 x (x,y,z,vis), y up, z toward camera
    n = len(P)
    for i in range(1, n):                   # temporal smoothing of confident joints
        m = P[i, :, 3] > 0.3
        P[i, m, :3] = P[i-1, m, :3] * (1 - smooth) + P[i, m, :3] * smooth
        P[i, ~m, :3] = P[i-1, ~m, :3]
    names = [s[0] for s in SK]; par = {s[0]: s[1] for s in SK}
    rots = []; roots = []
    prev = {}
    for f in range(n):
        p = P[f, :, :3]; g = lambda i: p[i]
        hipM = (g(11) + g(12)) / 2; shM = (g(5) + g(6)) / 2; earM = (g(3) + g(4)) / 2
        y = _unit(shM - hipM)
        y = _unit(y * 0.15 + np.array([0, 1., 0]) * 0.85)   # monocular depth lean is unreliable: damp torso lean toward upright
        x0 = _unit(g(11) - g(12)); x = _unit(x0 - np.dot(x0, y) * y); z = np.cross(x, y)
        Rh = np.stack([x, y, z], axis=1)
        W = {"Hips": Rh, "Spine": Rh}
        up = np.array([0, 1., 0]); rx = np.array([1., 0, 0]); dn = np.array([0, -1., 0])
        V0 = P[f, :, 3]; ev = min(V0[3], V0[4]); wn = min(1.0, max(0.0, (ev - 0.5) / 0.3)); dneck = _unit(_unit(earM - shM) * wn + up * (1 - wn)); W["Neck"] = _arc(up, dneck); W["Head"] = W["Neck"]
        V = P[f, :, 3]
        def lim(a, bb, default):   # measured direction a->bb, blended to a default (hanging) pose when the joints are hidden (coat, occlusion)
            wv = min(1.0, max(0.0, (min(V[a], V[bb]) - 0.45) / 0.35)); d = _unit(g(bb) - g(a)) * wv + _unit(default) * (1 - wv)
            return d if np.linalg.norm(d) > 1e-6 else default
        rl = np.array([0.8, -0.6, 0.]); rr = np.array([-0.8, -0.6, 0.])   # arm rest axes (A-pose, matches the engine hero)
        hang = np.array([0, -1., 0]) + (rx if False else 0)
        W["LeftArm"] = _arc(rl, lim(5, 7, hang)); W["LeftForeArm"] = _arc(rl, lim(7, 9, hang)); W["LeftHand"] = W["LeftForeArm"]
        W["RightArm"] = _arc(rr, lim(6, 8, hang)); W["RightForeArm"] = _arc(rr, lim(8, 10, hang)); W["RightHand"] = W["RightForeArm"]
        W["LeftUpLeg"] = _arc(dn, lim(11, 13, hang)); W["LeftLeg"] = _arc(dn, lim(13, 15, hang)); W["LeftFoot"] = W["LeftLeg"]
        W["RightUpLeg"] = _arc(dn, lim(12, 14, hang)); W["RightLeg"] = _arc(dn, lim(14, 16, hang)); W["RightFoot"] = W["RightLeg"]
        row = []
        for nm in names:
            R = W[nm] if par[nm] is None else W[par[nm]].T @ W[nm]
            a, b, c = _euler_zyx(R)
            if nm in prev:                   # unwrap
                for k, v in enumerate((a, b, c)):
                    pv = prev[nm][k]
                    while v - pv > math.pi: v -= 2 * math.pi
                    while v - pv < -math.pi: v += 2 * math.pi
                    if k == 0: a = v
                    elif k == 1: b = v
                    else: c = v
            prev[nm] = (a, b, c); row.append((a, b, c))
        rots.append(row)
        # hips height from the lowest ankle (crouch / jump) relative to leg length
        leg = (np.linalg.norm(g(11) - g(13)) + np.linalg.norm(g(13) - g(15)) + np.linalg.norm(g(12) - g(14)) + np.linalg.norm(g(14) - g(16))) / 2
        low = -min(g(15)[1], g(16)[1]) + 0.0 - (hipM[1] * 0)
        roots.append(HIPS_H * min(1.4, max(0.35, (-(min(g(15)[1], g(16)[1]) - hipM[1])) / max(leg, 1e-3))))
    with open(path, "w") as f:
        f.write("HIERARCHY\n")
        children = {}
        for nm, pa, off in SK: children.setdefault(pa, []).append((nm, off))
        def emit(nm, off, depth):
            ind = "\t" * depth
            if depth == 0:
                f.write(f"ROOT {nm}\n{{\n\tOFFSET 0 0 0\n\tCHANNELS 6 Xposition Yposition Zposition Zrotation Yrotation Xrotation\n")
            else:
                f.write(f"{ind}JOINT {nm}\n{ind}{{\n{ind}\tOFFSET {off[0]} {off[1]} {off[2]}\n{ind}\tCHANNELS 3 Zrotation Yrotation Xrotation\n")
            for c, o in children.get(nm, []): emit(c, o, depth + 1)
            if nm in END:
                e = END[nm]; f.write(f"{ind}\tEnd Site\n{ind}\t{{\n{ind}\t\tOFFSET {e[0]} {e[1]} {e[2]}\n{ind}\t}}\n")
            f.write(f"{ind}}}\n")
        emit("Hips", (0, 0, 0), 0)
        f.write(f"MOTION\nFrames: {n}\nFrame Time: {1.0 / fps:.6f}\n")
        for i in range(n):
            vals = [0.0, roots[i] * 1.0, 0.0]
            for (a, b, c) in rots[i]: vals += [math.degrees(a), math.degrees(b), math.degrees(c)]
            f.write(" ".join(f"{v:.4f}" for v in vals) + "\n")


def clean_kp3(kp3):
    """drop implausible 3D poses (person tiny/dark/occluded -> upside-down or low-confidence poses); hold the nearest good frame instead."""
    P = np.array(kp3, float); n = len(P); good = np.zeros(n, bool)
    for f in range(n):
        p = P[f]; hipM = (p[11, :3] + p[12, :3]) / 2; shM = (p[5, :3] + p[6, :3]) / 2
        up = shM - hipM; L = np.linalg.norm(up)
        vis = (p[11, 3] + p[12, 3] + p[5, 3] + p[6, 3]) / 4
        legv = (p[15, 3] + p[16, 3] + p[13, 3] + p[14, 3]) / 4
        good[f] = L > 0.2 and up[1] / max(L, 1e-6) > 0.55 and vis > 0.5 and legv > 0.25
    if not good.any(): return kp3, 0, 0
    idx = np.where(good)[0]
    for f in range(n):
        if not good[f]:
            j = idx[np.argmin(np.abs(idx - f))]; P[f] = P[j]
    return P.tolist(), int((~good).sum()), int(idx[0])
