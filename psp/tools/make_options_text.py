#!/usr/bin/env python
"""Generate TTF text textures for the options (settings) screen."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_title_text as mt

OUT = mt.OUT

def main():
    labels = ['BGM 音量', 'BGS 音量', 'SE 音量', '控制器设置', '键位设置', '滤镜效果']
    for i, s in enumerate(labels):
        img = mt.render_plain(s, 14, 1)
        mt.write_tex('opt_l%d' % i, img)
    for k in range(11):
        img = mt.render_plain('%d%%' % (k * 10), 14, 1)
        mt.write_tex('opt_p%d' % k, img)
    mt.write_tex('opt_on', mt.render_plain('ON', 14, 1))
    mt.write_tex('opt_off', mt.render_plain('OFF', 14, 1))

if __name__ == '__main__':
    main()
