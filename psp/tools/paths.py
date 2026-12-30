# -*- coding: utf-8 -*-
"""Shared portable paths and font discovery for the PSP port tools.

The tools work from any current directory.  Defaults assume:

    <repo>/psp/tools/paths.py
    <repo>/www/                 original game files (not in git)
    <repo>/psp/data/            generated PSP data (not in git)
    <repo>/psp/work/            intermediates (not in git)
    <repo>/psp/src/             C sources

Every location can be overridden with environment variables:

    OKITSUNE_WWW_DIR            original game `www/` directory
    OKITSUNE_DATA_DIR           generated `data/` directory
    OKITSUNE_WORK_DIR           intermediate `work/` directory
    OKITSUNE_PSP_DIR            `psp/` project directory
    OKITSUNE_GAME_FONT          original game font (default <www>/fonts/font_cn.ttf)
    OKITSUNE_FONT               preferred CJK UI/keyguide font
    OKITSUNE_FALLBACK_FONTS     ${os.pathsep}-separated fallback font files
    OKITSUNE_MIRROR_TEX         extra data/tex directory to update (e.g. memstick)
"""
import os
import sys

TOOLS = os.path.dirname(os.path.abspath(__file__))
PSP = os.path.abspath(os.environ.get('OKITSUNE_PSP_DIR') or os.path.dirname(TOOLS))
ROOT = os.path.dirname(PSP)
WWW = os.path.abspath(os.environ.get('OKITSUNE_WWW_DIR') or os.path.join(ROOT, 'www'))
DATA = os.path.abspath(os.environ.get('OKITSUNE_DATA_DIR') or os.path.join(PSP, 'data'))
WORK = os.path.abspath(os.environ.get('OKITSUNE_WORK_DIR') or os.path.join(PSP, 'work'))
SRC = os.path.join(PSP, 'src')

# Font file names commonly shipped by Windows, Linux and macOS for CJK UI text.
_FONT_NAMES = (
    'msyh.ttc', 'msyh.ttf', 'simsun.ttc', 'simhei.ttf',
    'NotoSansCJK-Regular.ttc', 'NotoSansCJKsc-Regular.otf',
    'NotoSansSC-Regular.otf', 'SourceHanSansSC-Regular.otf',
    'SourceHanSansCN-Regular.otf', 'wqy-zenhei.ttc', 'wqy-microhei.ttc',
    'DroidSansFallbackFull.ttf', 'PingFang.ttc', 'STHeiti Light.ttc',
)


def env_paths(name):
    """Split an ${os.pathsep}-separated path-list environment variable."""
    return [os.path.abspath(os.path.expanduser(p))
            for p in os.environ.get(name, '').split(os.pathsep) if p]


def game_font():
    """Original game font used to bake glyphs/title text."""
    return os.environ.get('OKITSUNE_GAME_FONT') or os.path.join(WWW, 'fonts', 'font_cn.ttf')


def system_font_dirs():
    """Standard OS font directories (no machine-specific absolute paths)."""
    dirs = []
    if os.name == 'nt':
        for var in ('WINDIR', 'SystemRoot'):
            base = os.environ.get(var)
            if base:
                dirs.append(os.path.join(base, 'Fonts'))
        local = os.environ.get('LOCALAPPDATA')
        if local:
            dirs.append(os.path.join(local, 'Microsoft', 'Windows', 'Fonts'))
    elif sys.platform == 'darwin':
        dirs += ['/System/Library/Fonts', '/Library/Fonts',
                 os.path.expanduser('~/Library/Fonts')]
    else:
        dirs += ['/usr/share/fonts', '/usr/local/share/fonts',
                 os.path.expanduser('~/.local/share/fonts'),
                 os.path.expanduser('~/.fonts')]
    return dirs


def system_fonts(extra_env=('OKITSUNE_FALLBACK_FONTS', 'OKITSUNE_FONTS')):
    """CJK font candidates: explicit env paths first, then OS font directories."""
    found = []

    def add(p):
        p = os.path.abspath(os.path.expanduser(p))
        if os.path.isfile(p) and p not in found:
            found.append(p)

    for var in extra_env:
        for p in env_paths(var):
            add(p)
    for d in system_font_dirs():
        if not os.path.isdir(d):
            continue
        try:
            for root_dir, subdirs, files in os.walk(d):
                if root_dir[len(d):].count(os.sep) >= 3:
                    subdirs[:] = []
                for fn in sorted(files):
                    if fn in _FONT_NAMES:
                        add(os.path.join(root_dir, fn))
        except OSError:
            pass
    return found


def ui_fonts():
    """Candidates for UI text: explicit OKITSUNE_FONT, fallbacks, system, game font."""
    out = []

    def add(p):
        if p and os.path.isfile(p) and p not in out:
            out.append(p)

    for p in env_paths('OKITSUNE_FONT'):
        add(p)
    for p in system_fonts():
        add(p)
    add(game_font())
    return out
