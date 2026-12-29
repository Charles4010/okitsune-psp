# -*- coding: utf-8 -*-
import re
p = r'D:\msys64\opt\pspdev-src\scripts\002-pspsdk.sh'
s = open(p, encoding='utf-8').read()
m = re.search(r'else\n\s*cd \$REPO_FOLDER && git fetch origin.*?fi', s, re.S)
if m:
    s = s[:m.start()] + 'else\n\tcd $REPO_FOLDER || { exit 1; }\nfi' + s[m.end():]
    open(p, 'w', encoding='utf-8', newline='\n').write(s)
    print('patched 002-pspsdk.sh')
else:
    print('not found; showing lines:')
    for ln in s.splitlines()[:20]:
        print(repr(ln))
