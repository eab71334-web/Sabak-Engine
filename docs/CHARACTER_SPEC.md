# Character from measurements (.sabakspec)
Write real body numbers; the engine builds the character, measures the generated mesh and corrects it until the numbers match.

```
name: Test man
height_cm: 182      weight_kg: 88       age: 38        sex: male | female | 0..1
shoulder_cm: 48     chest_cm: 104       waist_cm: 90   hip_cm: 101   neck_cm: 40   inseam_cm: 84
muscle: 0.55        ethnicity: african | asian | caucasian | mix 0.3 0.3 0.4
bones: 65 | 100     (100 = toes + facial rig + subdivided skin)
wrinkles freckles stubble skin_oil acne moles pores: 0..1      hair: 0..n   outfit: 0..2
skin: d9a07a   hair_color: 3a2418   shirt: 3b6fb6   pants: 2d3340   shoes: 1c1c1c   eyes: 4a2f1c
```
Run: sim op `mt spec` (env SABAK_SPEC=file, SABAK_SPECOUT=out.sabakchar). Prints wanted vs measured for every number.
Limits: arm length and leg/torso ratio cannot be set directly (the base mesh has no limb-length targets); inseam is matched through torso length.

## Face from a photo
1. Put a clear front-facing photo in `faces/` (e.g. `faces/me.jpg`) and push.
2. Run the GitHub Action **photo2face** with `photo = faces/me.jpg`. It writes `faces/me.sabakface` (face slider values).
3. Add `face_file: faces/me.sabakface` to your `.sabakspec`. The generator applies the values to the face sliders.
Limits: it only adjusts proportions (face length, eye spacing/size, nose, mouth, lips, jaw, cheeks) — not skin texture or identity-level likeness.
