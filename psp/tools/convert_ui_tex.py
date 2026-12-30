#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Rebuild the UI textures used by the window skin / item screen.

The generic convert_tex.py path has two drawbacks for these three assets:

* system/Window and system/Menu_Cursor contain smooth alpha (bevelled frame,
  translucent paw cursor).  Quantising them to T8 with the old palette-alpha
  heuristic lost that gradient, so the item windows showed thick black frames
  and a strong striped backdrop.  They are tiny, so store them as RGBA4444
  (fmt=1): Window 128x128 = 32 KB, Menu_Cursor 32x32 = 2 KB, both still fit in
  the VRAM arena used by tex_upload().
* system/IconSet is 512x640 in the original game.  The generic picture path
  scaled it to fit 512x512, squashing every 32px icon and dropping rows 16-19.
  The game only uses icon indices <= 186 (rows 0-11), so cropping the top
  512x512 at its native 32px grid keeps all icons pixel-exact.

Usage:
    python tools/convert_ui_tex.py [--check]
Inputs are taken from <psp>/work/img/system (or the original www/img/system
PNG if the decrypted work copy is missing).  Outputs overwrite
<psp>/data/tex/system_Window.tex, system_Menu_Cursor.tex and system_IconSet.tex.
The previous files are copied to work/ui_tex_backup_20261230/ on first run.
"""
import os
import shutil
import struct
import sys
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import DATA, WORK, WWW
from convert_tex import quantize_t8

TEXDIR = os.path.join(DATA, 'tex')
BACKUP = os.path.join(WORK, 'ui_tex_backup_20261230')


def pack4444(r, g, b, a):
    r4 = (r * 15 + 127) // 255
    g4 = (g * 15 + 127) // 255
    b4 = (b * 15 + 127) // 255
    a4 = (a * 15 + 127) // 255
    return (a4 << 12) | (b4 << 8) | (g4 << 4) | r4


def write_tex4444(path, img, scale=256):
    img = img.convert('RGBA')
    w, h = img.size
    px = img.tobytes()
    head = b'OKTX' + struct.pack('<I', 1) + bytes([1, 0])
    head += struct.pack('<HHHH', 0, 0, 0, 0)
    head += struct.pack('<HH', scale, scale)
    head += struct.pack('<HHH', w, h, 0)
    head += bytes(1024)   # palette slot is unused for fmt=1 but kept in the file layout
    tail = bytearray(w * h * 2)
    for i in range(w * h):
        r, g, b, a = px[i * 4], px[i * 4 + 1], px[i * 4 + 2], px[i * 4 + 3]
        v = pack4444(r, g, b, a)
        tail[i * 2] = v & 0xff
        tail[i * 2 + 1] = v >> 8
    with open(path, 'wb') as f:
        f.write(head)
        f.write(tail)
    return w, h


def write_tex_t8(path, img, scale=256, cell=0, cols=0, rows=0):
    img = img.convert('RGBA')
    w, h = img.size
    q, pal = quantize_t8(img)
    head = b'OKTX' + struct.pack('<I', 1) + bytes([0, 0])
    head += struct.pack('<HHHH', cell, cell, cols, rows)
    head += struct.pack('<HH', scale, scale)
    head += struct.pack('<HHH', w, h, 0)
    for r, g, b, a in pal:
        head += bytes([r, g, b, a])
    with open(path, 'wb') as f:
        f.write(head)
        f.write(q.tobytes())
    return w, h


def source(name, w=None, h=None):
    for base in (os.path.join(WORK, 'img', 'system'), os.path.join(WWW, 'img', 'system')):
        p = os.path.join(base, name + '.png')
        if os.path.exists(p):
            im = Image.open(p).convert('RGBA')
            if w and h and im.size != (w, h):
                im = im.resize((w, h), Image.LANCZOS)
            return im, p
    raise FileNotFoundError(name)


def backup(name):
    os.makedirs(BACKUP, exist_ok=True)
    dst = os.path.join(BACKUP, name)
    if not os.path.exists(dst):
        shutil.copy2(os.path.join(TEXDIR, name), dst)


def main():
    check = '--check' in sys.argv
    os.makedirs(TEXDIR, exist_ok=True)
    win, wp = source('Window', 128, 128)
    paw, pp = source('Menu_Cursor', 32, 32)
    icons, ip = source('IconSet')
    icons = icons.crop((0, 0, 512, 512))   # native 32px grid, rows 0-15 (icons 0-255)
    print('Window     <-', wp, win.size)
    print('Menu_Cursor<-', pp, paw.size)
    print('IconSet    <-', ip, '-> crop 512x512')
    if check:
        return
    for n in ('system_Window.tex', 'system_Menu_Cursor.tex', 'system_IconSet.tex'):
        backup(n)
    write_tex4444(os.path.join(TEXDIR, 'system_Window.tex'), win)
    write_tex4444(os.path.join(TEXDIR, 'system_Menu_Cursor.tex'), paw)
    # IconSet keeps T8 (512 KB as 4444 would crowd the VRAM picture arena);
    # all live icons are in rows 0-11 and their alpha is 0/255 plus a thin
    # anti-aliased edge, which the existing palettiser handles well enough.
    write_tex_t8(os.path.join(TEXDIR, 'system_IconSet.tex'), icons)
    print('wrote system_Window.tex (4444), system_Menu_Cursor.tex (4444), system_IconSet.tex (T8 512x512)')


if __name__ == '__main__':
    main()
