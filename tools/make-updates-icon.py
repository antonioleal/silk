#!/usr/bin/env python3
# Silk - makes the tray icon for "updates available" (red tuxedo) from the
# logo. The jacket, sleeve and glove are found by filling the dark area from
# points inside them; cut lines keep the head, the pipe stem and the bow tie
# (all as black as the jacket, and touching it) out of the fill. The filled
# area turns red, keeping its shading. Needs Pillow and numpy.
#   tools/make-updates-icon.py silk.png updates-795.png
#   for n in 16 22 24 32 48 64 128 256; do
#     convert updates-795.png -filter Lanczos -resize ${n}x$n media/icons/silk-updates-$n.png
#   done
import sys, numpy as np
from PIL import Image, ImageDraw, ImageFilter
src, out = sys.argv[1], sys.argv[2]
A = np.asarray(Image.open(src).convert("RGBA")).astype(np.float32)
h, w = A.shape[:2]; r, g, b = A[...,0], A[...,1], A[...,2]
lum = 0.299*r + 0.587*g + 0.114*b
mx = np.maximum(np.maximum(r, g), b); mn = np.minimum(np.minimum(r, g), b)
dark = (lum < 120) & ((mx - mn) < 45) & (A[...,3] > 0)
P = lambda pts: [(x*w, y*h) for x, y in pts]
m = Image.fromarray((dark*255).astype(np.uint8)).copy()
d = ImageDraw.Draw(m)
cut = int(w*0.006)
walls = [
    [(0.62, 0.47), (0.70, 0.455), (0.78, 0.47), (0.86, 0.50), (0.98, 0.52)],   # right: neck / shoulder
    [(0.235, 0.575), (0.30, 0.585), (0.315, 0.570), (0.325, 0.550), (0.330, 0.525)],   # around the pipe bowl
    [(0.320, 0.462), (0.350, 0.468), (0.375, 0.472), (0.403, 0.480)],           # left: the collar line, as on the right
    [(0.397, 0.485), (0.585, 0.485), (0.585, 0.595), (0.397, 0.595), (0.397, 0.485)],   # around the bow tie
    [(0.585, 0.538), (0.627, 0.538), (0.627, 0.505)],                         # under and after its strap
]
for wl in walls: d.line(P(wl), fill=0, width=cut, joint="curve")
stem = [(0.351, 0.482), (0.360, 0.465), (0.370, 0.450), (0.383, 0.438), (0.396, 0.427), (0.406, 0.421), (0.420, 0.414)]
d.line(P(stem), fill=0, width=int(w*0.024), joint="curve")                     # the pipe stem
for sx, sy in [(0.35, 0.78), (0.80, 0.75), (0.10, 0.45)]:                       # jacket left, right, glove
    ImageDraw.floodfill(m, (int(sx*w), int(sy*h)), 128)
filled = (np.asarray(m) == 128).astype(np.uint8)*255
# the wall lines inside the jacket are filled too, so no black seams show
grown = np.asarray(Image.fromarray(filled).filter(ImageFilter.MaxFilter(2*(cut//2)+3))) > 0
mask = (grown & dark).astype(np.uint8)*255
soft = np.asarray(Image.fromarray(mask).filter(ImageFilter.GaussianBlur(w/600))).astype(np.float32)/255
soft *= dark
t = np.clip(lum/120.0, 0, 1)
red = np.stack([150 + 105*t, 12 + 60*t, 20 + 60*t], -1)
A[...,:3] = A[...,:3]*(1 - soft[...,None]) + red*soft[...,None]
Image.fromarray(A.clip(0, 255).astype(np.uint8)).save(out)
