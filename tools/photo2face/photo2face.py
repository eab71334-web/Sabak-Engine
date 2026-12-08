"""photo -> Sabak face sliders using Google MediaPipe FaceLandmarker (478 landmarks).
usage: photo2face.py photo.jpg out.sabakface [models_mp]
Output lines: "<slot> <value 0..1>"  (0.5 = average face).  Used by a .sabakspec line  face_file: faces/x.sabakface"""
import sys, os, math
import numpy as np, mediapipe as mp
from mediapipe.tasks import python as mpt
from mediapipe.tasks.python import vision as mpv
src, out = sys.argv[1], sys.argv[2]
md = sys.argv[3] if len(sys.argv) > 3 else "models_mp"
lm = mpv.FaceLandmarker.create_from_options(mpv.FaceLandmarkerOptions(base_options=mpt.BaseOptions(model_asset_path=os.path.join(md, "face_landmarker.task")), num_faces=1))
img = mp.Image.create_from_file(src)
r = lm.detect(img)
if not r.face_landmarks: sys.exit("no face found in the photo")
L = r.face_landmarks[0]; h, w = img.height, img.width
P = lambda i: np.array([L[i].x * w, L[i].y * h])
d = lambda a, b: float(np.linalg.norm(P(a) - P(b)))
W = d(234, 454); H = d(10, 152)
eyeW = (d(33, 133) + d(263, 362)) / 2; eyeH = (d(159, 145) + d(386, 374)) / 2
R = {
 "face_len": H / W, "eye_gap": d(133, 362) / W, "eye_w": eyeW / W, "eye_open": eyeH / max(eyeW, 1e-6),
 "nose_w": d(129, 358) / W, "nose_len": d(168, 2) / H, "mouth_w": d(61, 291) / W,
 "upper_lip": d(0, 13) / H, "lower_lip": d(14, 17) / H, "jaw_w": d(172, 397) / W, "cheek_w": d(116, 345) / W,
 "brow_eye": d(105, 159) / H, "chin_h": d(17, 152) / H}
# slot, ratio key, average, gain (slider units per unit of ratio)
MAP = [(107, "face_len", 1.28, 1.6), (114, "eye_gap", 0.31, 3.0), (111, "eye_w", 0.235, 3.5), (113, "eye_open", 0.30, 2.5),
       (118, "nose_w", 0.255, 3.0), (121, "nose_len", 0.205, 3.0), (125, "mouth_w", 0.36, 2.5), (123, "upper_lip", 0.045, 6.0),
       (124, "lower_lip", 0.06, 6.0), (134, "jaw_w", 0.80, 2.2), (135, "cheek_w", 0.88, 2.0), (129, "chin_h", 0.095, 4.0)]
with open(out, "w") as f:
    for slot, k, avg, g in MAP:
        v = min(1.0, max(0.0, 0.5 + (R[k] - avg) * g)); f.write(f"{slot} {v:.3f}\n")
print({k: round(v, 3) for k, v in R.items()})
