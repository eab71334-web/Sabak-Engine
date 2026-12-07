#!/usr/bin/env python3
"""video2scene: video -> Sabak scene tracking file.
Detects and tracks people (17 body keypoints each) and every other object class (horse, car, dog, chair ...) with YOLO11,
and writes <out>.sabakscene.json, which the engine turns into a scene with engine characters doing the same motion.
Usage: python3 video2scene.py input.mp4 out.sabakscene.json [--max-seconds 20] [--fps 30]"""
import argparse, json, sys
import cv2
from ultralytics import YOLO

ap = argparse.ArgumentParser()
ap.add_argument("video"); ap.add_argument("out")
ap.add_argument("--max-seconds", type=float, default=20.0)
ap.add_argument("--fps", type=float, default=30.0)
ap.add_argument("--pose-model", default="yolo11m-pose.pt")
ap.add_argument("--det-model", default="yolo11m.pt")
ap.add_argument("--min-frames", type=int, default=8)
a = ap.parse_args()

cap = cv2.VideoCapture(a.video)
if not cap.isOpened(): sys.exit("cannot open video")
src_fps = cap.get(cv2.CAP_PROP_FPS) or 30.0
W = int(cap.get(cv2.CAP_PROP_FRAME_WIDTH)); H = int(cap.get(cv2.CAP_PROP_FRAME_HEIGHT))
step = max(1, round(src_fps / a.fps)); fps = src_fps / step
max_frames = int(a.max_seconds * fps)

pose = YOLO(a.pose_model); det = YOLO(a.det_model)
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
                people.setdefault(tid, {})[n] = (bx[i], kp)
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
            out.append((box, kp))
        else:
            out.append([A[i] + (B[i] - A[i]) * t for i in range(4)])
    return f0, out

tracks = []
for tid, fr in people.items():
    if len(fr) < a.min_frames: continue
    f0, seq = fill(fr)
    tracks.append({"id": tid, "cls": "person", "f0": f0, "boxes": [s[0] for s in seq], "kps": [s[1] for s in seq]})
for tid, fr in objs.items():
    cls = fr.pop("cls")
    if len(fr) < a.min_frames: continue
    f0, seq = fill(fr)
    tracks.append({"id": tid, "cls": cls, "f0": f0, "boxes": seq})
json.dump({"version": 1, "fps": fps, "width": W, "height": H, "frames": n, "tracks": tracks}, open(a.out, "w"))
print(f"{n} frames, {sum(t['cls']=='person' for t in tracks)} people, {sum(t['cls']!='person' for t in tracks)} objects -> {a.out}")
