#!/usr/bin/env python3
"""video2scene: video -> Sabak scene tracking file.
Detects and tracks people (17 body keypoints each) and every other object class (horse, car, dog, chair ...) with YOLO11,
and writes <out>.sabakscene.json, which the engine turns into a scene with engine characters doing the same motion.
Usage: python3 video2scene.py input.mp4 out.sabakscene.json [--max-seconds 20] [--fps 30]"""
import argparse, json, sys
import cv2
from ultralytics import YOLO
import os
import numpy as np
import mediapipe as mp
from mediapipe.tasks import python as mpt
from mediapipe.tasks.python import vision as mpv

ap = argparse.ArgumentParser()
ap.add_argument("video"); ap.add_argument("out")
ap.add_argument("--max-seconds", type=float, default=20.0)
ap.add_argument("--fps", type=float, default=30.0)
ap.add_argument("--pose-model", default="yolo11m-pose.pt")
ap.add_argument("--det-model", default="yolo11m.pt")
ap.add_argument("--min-frames", type=int, default=8)
ap.add_argument("--mp-dir", default="models_mp")   # pose_landmarker_heavy.task + face_landmarker.task
a = ap.parse_args()

cap = cv2.VideoCapture(a.video)
if not cap.isOpened(): sys.exit("cannot open video")
src_fps = cap.get(cv2.CAP_PROP_FPS) or 30.0
W = int(cap.get(cv2.CAP_PROP_FRAME_WIDTH)); H = int(cap.get(cv2.CAP_PROP_FRAME_HEIGHT))
step = max(1, round(src_fps / a.fps)); fps = src_fps / step
max_frames = int(a.max_seconds * fps)

pose = YOLO(a.pose_model); det = YOLO(a.det_model)
use_mp = os.path.exists(os.path.join(a.mp_dir, "pose_landmarker_heavy.task"))
if use_mp:
    plm = mpv.PoseLandmarker.create_from_options(mpv.PoseLandmarkerOptions(base_options=mpt.BaseOptions(model_asset_path=os.path.join(a.mp_dir, "pose_landmarker_heavy.task")), num_poses=1))
    flm = None
    fp = os.path.join(a.mp_dir, "face_landmarker.task")
    if os.path.exists(fp):
        flm = mpv.FaceLandmarker.create_from_options(mpv.FaceLandmarkerOptions(base_options=mpt.BaseOptions(model_asset_path=fp), output_face_blendshapes=True, num_faces=1))
MP2COCO = [0, 2, 5, 7, 8, 11, 12, 13, 14, 15, 16, 23, 24, 25, 26, 27, 28]
def mp_pose(img, box):
    """3D body pose (metres, camera space x right / y up / z toward camera) of the person inside box"""
    h, w = img.shape[:2]; x1, y1, x2, y2 = box; bw, bh = x2 - x1, y2 - y1
    X1, Y1, X2, Y2 = int(max(0, x1 - bw * .15)), int(max(0, y1 - bh * .1)), int(min(w, x2 + bw * .15)), int(min(h, y2 + bh * .1))
    crop = np.ascontiguousarray(img[Y1:Y2, X1:X2, ::-1])
    if crop.size == 0: return None
    r = plm.detect(mp.Image(image_format=mp.ImageFormat.SRGB, data=crop))
    if not r.pose_world_landmarks: return None
    L = r.pose_world_landmarks[0]
    return [[L[i].x, -L[i].y, -L[i].z, min(L[i].visibility, L[i].presence)] for i in MP2COCO]
def mp_face(img, kp):
    """52 ARKit blendshape weights from the head region"""
    if flm is None: return None
    h, w = img.shape[:2]; pts = [(k[0], k[1]) for k in kp[:5] if k[2] > 0.3]
    if len(pts) < 2: return None
    xs = [p[0] for p in pts]; ys = [p[1] for p in pts]; cx, cy = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2
    sz = max(max(xs) - min(xs), max(ys) - min(ys), 24) * 2.4
    X1, Y1, X2, Y2 = int(max(0, cx - sz / 2)), int(max(0, cy - sz / 2)), int(min(w, cx + sz / 2)), int(min(h, cy + sz / 2))
    crop = np.ascontiguousarray(img[Y1:Y2, X1:X2, ::-1])
    if crop.size == 0: return None
    r = flm.detect(mp.Image(image_format=mp.ImageFormat.SRGB, data=crop))
    if not r.face_blendshapes: return None
    out = {}
    for c in r.face_blendshapes[0]:
        nm = c.category_name.replace("Left", "L").replace("Right", "R")
        if c.score > 0.02 and nm != "_neutral": out[nm] = round(c.score, 3)
    return out
people = {}   # id -> {frame: (box, kps)}
objs = {}     # id -> {"cls":..., frame: box}
fi = 0; n = 0
while n < max_frames:
    ok, img = cap.read()
    if not ok: break
    if (fi % step) == 0:
        r = pose.track(img, persist=True, verbose=False, tracker="bytetrack.yaml")[0]
        if r.boxes is not None and r.boxes.id is not None and r.keypoints is not None:
            ids = r.boxes.id.int().tolist(); bx = r.boxes.xyxy.tolist()
            kxy = r.keypoints.xy.tolist(); kc = r.keypoints.conf.tolist() if r.keypoints.conf is not None else None
            for i, tid in enumerate(ids):
                kp = [[kxy[i][j][0], kxy[i][j][1], (kc[i][j] if kc else 1.0)] for j in range(17)]
                extra = None
                if use_mp:
                    extra = (mp_pose(img, bx[i]), mp_face(img, kp))
                people.setdefault(tid, {})[n] = (bx[i], kp, extra)
        d = det.track(img, persist=True, verbose=False, tracker="bytetrack.yaml")[0]
        if d.boxes is not None and d.boxes.id is not None:
            for tid, c, b in zip(d.boxes.id.int().tolist(), d.boxes.cls.int().tolist(), d.boxes.xyxy.tolist()):
                name = det.names[c]
                if name == "person": continue
                o = objs.setdefault(1000 + tid, {"cls": name}); o[n] = b
        n += 1
    fi += 1
cap.release()

def fill(frames):
    """contiguous frame range with linear interpolation across short gaps"""
    ks = sorted(k for k in frames if isinstance(k, int)); f0, f1 = ks[0], ks[-1]; out = []
    for f in range(f0, f1 + 1):
        if f in frames: out.append(frames[f]); continue
        p = max(k for k in ks if k < f); q = min(k for k in ks if k > f); t = (f - p) / (q - p); A, B = frames[p], frames[q]
        if isinstance(A, tuple):
            box = [A[0][i] + (B[0][i] - A[0][i]) * t for i in range(4)]
            kp = [[A[1][j][c] + (B[1][j][c] - A[1][j][c]) * t for c in range(3)] for j in range(17)]
            out.append((box, kp, A[2]))
        else:
            out.append([A[i] + (B[i] - A[i]) * t for i in range(4)])
    return f0, out

tracks = []
for tid, fr in people.items():
    if len(fr) < a.min_frames: continue
    f0, seq = fill(fr)
    t = {"id": tid, "cls": "person", "f0": f0, "boxes": [s[0] for s in seq], "kps": [s[1] for s in seq]}
    if use_mp:
        last3 = None; k3 = []; fc = []
        for s in seq:
            e = s[2] or (None, None)
            if e[0] is not None: last3 = e[0]
            k3.append(last3); fc.append(e[1] or {})
        first = next((v for v in k3 if v is not None), None)
        if first is not None:
            from bvhout import clean_kp3
            t["kp3"], nbad, t["good0"] = clean_kp3([v if v is not None else first for v in k3]); print("track", tid, "bad 3D frames replaced:", nbad, "of", len(k3))
            if any(fc): t["face"] = fc
    tracks.append(t)
for tid, fr in objs.items():
    cls = fr.pop("cls")
    if len(fr) < a.min_frames: continue
    f0, seq = fill(fr)
    tracks.append({"id": tid, "cls": cls, "f0": f0, "boxes": seq})
try:
    from bvhout import write_bvh
    base = a.out.replace(".sabakscene.json", "")
    for t in tracks:
        if t.get("kp3"):
            bp = f"{base}_p{t['id']}.bvh"; write_bvh(bp, t["kp3"][t.get("good0", 0):], fps); print("bvh ->", bp)
except Exception as e:
    print("bvh export failed:", e)
json.dump({"version": 1, "fps": fps, "width": W, "height": H, "frames": n, "tracks": tracks}, open(a.out, "w"))
print(f"{n} frames, {sum(t['cls']=='person' for t in tracks)} people, {sum(t['cls']!='person' for t in tracks)} objects -> {a.out}")
