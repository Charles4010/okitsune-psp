import re, struct, glob, sys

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

total = 0
for f in glob.glob(r'E:\Games\古今东西狐狸物语\psp\src\*.[ch]'):
    s = open(f, encoding='utf-8').read()
    t = transform(s)
    # count replacements
    cnt = t.count('fbits(') - s.count('fbits(')
    if cnt:
        open(f, 'w', encoding='utf-8').write(t)
        total += cnt
        print(f.split('\\')[-1], cnt)
print('total', total)
