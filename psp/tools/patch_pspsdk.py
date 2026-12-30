# -*- coding: utf-8 -*-
"""Patch a pspdev-src checkout's 002-pspsdk.sh so it builds offline.

This is a one-off helper for building pspdev from source without a network
fetch; normal users do NOT need it (build.sh only needs an installed pspdev).

Usage:
    python patch_pspsdk.py /path/to/pspdev-src
    PSPDEV_SRC=/path/to/pspdev-src python patch_pspsdk.py
"""
import os, re, sys

def main():
    arg = sys.argv[1] if len(sys.argv) > 1 else os.environ.get('PSPDEV_SRC', '')
    if not arg:
        raise SystemExit('usage: patch_pspsdk.py <pspdev-src checkout> (or set PSPDEV_SRC)')
    p = os.path.join(arg, 'scripts', '002-pspsdk.sh') if os.path.isdir(arg) else arg
    if not os.path.isfile(p):
        raise SystemExit('not found: ' + p)
    s = open(p, encoding='utf-8').read()
    m = re.search(r'else\n\s*cd \$REPO_FOLDER && git fetch origin.*?fi', s, re.S)
    if m:
        s = s[:m.start()] + 'else\n\tcd $REPO_FOLDER || { exit 1; }\nfi' + s[m.end():]
        open(p, 'w', encoding='utf-8', newline='\n').write(s)
        print('patched', p)
    else:
        print('pattern not found; showing lines:')
        for ln in s.splitlines()[:20]:
            print(repr(ln))

if __name__ == '__main__':
    main()
