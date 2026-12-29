import struct, sys
from PIL import Image

def load_tex(path):
    b = open(path, 'rb').read()
    assert b[:4] == b'OKTX', path[:20]
    fmt = b[8]
    w, h = struct.unpack_from('<HH', b, 22)
    data = b[1052:]
    if fmt == 2:
        im = Image.frombytes('RGBA', (w, h), data[:w*h*4])
    else:
        pal = data[:1024]
        idx = data[1024:1024+w*h]
        im = Image.new('RGBA', (w, h))
        px = im.load()
        for i, v in enumerate(idx):
            px[i % w, i // w] = (pal[v*4], pal[v*4+1], pal[v*4+2], pal[v*4+3])
    return im

if __name__ == '__main__':
    for name in sys.argv[1:]:
        im = load_tex(name)
        out = name.rsplit('\\', 1)[-1].replace('.tex', '.png')
        im.save(r'D:\测试\截图\coverprev_' + out.split('_')[-1])
        print(out, im.size)
