#!/usr/bin/env python3
# Silk - makes the tray icon for "updates available" (red tuxedo) from the
# logo: the dark cloth below the head turns red, keeping its shading; the
# head, the bow tie, the shirt buttons, the glass and the pipe stay as they
# are. Needs Pillow and numpy.
#   tools/make-updates-icon.py silk.png updates-795.png
#   for n in 16 22 24 32 48 64 128 256; do
#     convert updates-795.png -filter Lanczos -resize ${n}x$n media/icons/silk-updates-$n.png
#   done
import sys, numpy as np
from PIL import Image, ImageFilter
src, out = sys.argv[1], sys.argv[2]
im = Image.open(src).convert("RGBA"); a = np.asarray(im).astype(np.float32)
h, w = a.shape[:2]; r,g,b = a[...,0],a[...,1],a[...,2]
lum = 0.299*r+0.587*g+0.114*b; mx = np.maximum(np.maximum(r,g),b); mn = np.minimum(np.minimum(r,g),b)
dark = (lum < 120) & ((mx-mn) < 45)
Y, X = np.mgrid[0:h, 0:w]; y = Y/h; x = X/w
def box(x0,x1,y0,y1): return (x>=x0)&(x<x1)&(y>=y0)&(y<y1)
head = ((x-0.56)/0.215)**2 + ((y-0.20)/0.33)**2 < 1.0
region = ~head & (y > 0.28)
region &= ~box(0.36,0.65,0.43,0.57)     # bow tie
region &= ~box(0.40,0.54,0.54,0.80)     # shirt buttons
region &= ~box(0.05,0.24,0.40,0.56)     # glass foot and pipe
region &= ~box(0.20,0.36,0.40,0.52)     # pipe bowl
m = (dark & region).astype(np.uint8)*255
soft = np.asarray(Image.fromarray(m).filter(ImageFilter.GaussianBlur(w/400))).astype(np.float32)/255
soft *= dark                               # never spill onto light pixels
t = np.clip(lum/120.0, 0, 1)
red = np.stack([150+105*t, 12+60*t, 20+60*t], -1)
a[...,:3] = a[...,:3]*(1-soft[...,None]) + red*soft[...,None]
Image.fromarray(a.clip(0,255).astype(np.uint8)).save(out)
