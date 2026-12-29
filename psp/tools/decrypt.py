# -*- coding: utf-8 -*-
"""Decrypt all RPG Maker MV encrypted assets (.rpgmvp/.rpgmvo).

Format (verified empirically):
  16-byte header: "RPGMV" + 4 nulls + version byte 0x03 + 6 bytes
  Then data XOR-ed with the 16-byte encryption key (from System.json), repeating.
"""
import json, os, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
WWW = os.path.join(ROOT, 'www')
OUT = os.path.join(ROOT, 'psp', 'work')

sys_data = json.load(open(os.path.join(WWW, 'data', 'System.json'), encoding='utf-8'))
key = bytes.fromhex(sys_data['encryptionKey'])
assert len(key) == 16, 'unexpected key length %d' % len(key)

n_ok = n_skip = n_err = 0
errors = []
FORCE = '--force' in sys.argv

def decrypt(src, dst):
    global n_ok, n_skip, n_err
    if not FORCE and os.path.exists(dst) and os.path.getsize(dst) > 0:
        n_skip += 1
        return
    with open(src, 'rb') as f:
        data = f.read()
    if len(data) < 16 or data[:5] != b'RPGMV':
        errors.append('%s: bad header' % src)
        n_err += 1
        return
    body = bytearray(data[16:])
    # MV only encrypts the first 16 bytes of the payload (to hide the signature)
    for i in range(min(16, len(body))):
        body[i] ^= key[i]
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, 'wb') as f:
        f.write(bytes(body))
    n_ok += 1

ext_map = {'.rpgmvp': '.png', '.rpgmvo': '.ogg'}

for dirpath, dirnames, filenames in os.walk(WWW):
    for fn in filenames:
        ext = os.path.splitext(fn)[1]
        if ext not in ext_map:
            continue
        src = os.path.join(dirpath, fn)
        rel = os.path.relpath(src, WWW)
        dst = os.path.join(OUT, os.path.splitext(rel)[0] + ext_map[ext])
        try:
            decrypt(src, dst)
        except Exception as e:
            errors.append('%s: %r' % (src, e))
            n_err += 1

print('decrypted: %d, skipped: %d, errors: %d' % (n_ok, n_skip, n_err))
for e in errors[:20]:
    print('  ', e)

# copy plain (unencrypted) png files into work as well
import shutil
plain = []
for dirpath, dirnames, filenames in os.walk(WWW):
    for fn in filenames:
        if fn.lower().endswith('.png'):
            src = os.path.join(dirpath, fn)
            rel = os.path.relpath(src, WWW)
            if rel.startswith('psp') or 'OkitsuneTale_CN' in rel:
                continue
            dst = os.path.join(OUT, rel)
            if FORCE or not os.path.exists(dst):
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                shutil.copy2(src, dst)
            plain.append(rel)
print('plain png copied: %d' % len(plain))

# sanity check: verify a couple of outputs
for rel in ['img/system/Gameover.png', 'img/tilesets/1.png', 'img/characters/$TAMAHENGE11.png']:
    p = os.path.join(OUT, rel)
    if os.path.exists(p):
        with open(p, 'rb') as f:
            h = f.read(8)
        print('check', rel, h.hex(), 'size', os.path.getsize(p))
