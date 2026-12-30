"""One-off migration: rewrite decimal float literals in C sources as fbits(0x...u).

GCC 15 for PSP (single-float) could miscompile decimal float literals to +Inf.
This tree is already migrated; the helper is kept for reference and for any
new files.  It rewrites files in place.

Usage:
    python replace_float_literals.py [files/globs...]
Default target: all *.[ch] under OKITSUNE_SRC_DIR (or <psp>/src).
"""
import re, struct, glob, sys, os

num_re = re.compile(r'(?<![\w.])(?:(?:\d+\.\d*|\.\d+)(?:[eE][+-]?\d+)?|\d+[eE][+-]?\d+)[fF]?')

def bits_of(tok):
    t = tok.rstrip('fF')
    v = float(t)
    return struct.unpack('<I', struct.pack('<f', v))[0]

def transform(src):
    out = []
    i = 0
    n = len(src)
    state = 'code'
    while i < n:
        c = src[i]
        if state == 'code':
            if c == '/' and i + 1 < n and src[i+1] == '/':
                state = 'line'; out.append(c); i += 1; continue
            if c == '/' and i + 1 < n and src[i+1] == '*':
                state = 'block'; out.append(c); i += 1; continue
            if c == '"':
                state = 'str'; out.append(c); i += 1; continue
            if c == "'":
                state = 'chr'; out.append(c); i += 1; continue
            m = num_re.match(src, i)
            if m:
                tok = m.group(0)
                b = bits_of(tok)
                out.append('fbits(0x%08Xu)' % b)
                i = m.end(); continue
            out.append(c); i += 1; continue
        if state == 'line':
            out.append(c); i += 1
            if c == '\n': state = 'code'
            continue
        if state == 'block':
            out.append(c); i += 1
            if c == '*' and i < n and src[i] == '/':
                out.append('/'); i += 1; state = 'code'
            continue
        if state == 'str':
            out.append(c); i += 1
            if c == '\\' and i < n:
                out.append(src[i]); i += 1; continue
            if c == '"': state = 'code'
            continue
        if state == 'chr':
            out.append(c); i += 1
            if c == '\\' and i < n:
                out.append(src[i]); i += 1; continue
            if c == "'": state = 'code'
            continue
    return ''.join(out)

def main():
    here = os.path.dirname(os.path.abspath(__file__))
    psp = os.environ.get('OKITSUNE_PSP_DIR') or os.path.dirname(here)
    src = os.environ.get('OKITSUNE_SRC_DIR') or os.path.join(psp, 'src')
    targets = sys.argv[1:] or [os.path.join(src, '*.[ch]')]
    files = []
    for pat in targets:
        found = glob.glob(pat)
        if found:
            files.extend(found)
        elif os.path.isfile(pat):
            files.append(pat)
    files = sorted(set(files))
    if not files:
        raise SystemExit('no source files matched: ' + ', '.join(targets))
    total = 0
    for f in files:
        s = open(f, encoding='utf-8').read()
        t = transform(s)
        cnt = t.count('fbits(') - s.count('fbits(')
        if cnt:
            open(f, 'w', encoding='utf-8').write(t)
            total += cnt
            print(os.path.basename(f), cnt)
    print('total', total)

if __name__ == '__main__':
    main()
