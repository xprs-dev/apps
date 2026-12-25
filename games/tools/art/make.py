#!/usr/bin/env python3
"""Draws the pictures of a game and writes them where the wapp takes them from:

  python3 tools/art/make.py dragon

  stories/dragon.art        coloured letters for a terminal, 40 and 64 wide
  media/dragon/<name>.svg   the picture itself, for the page of a phone

Needs numpy and pillow. Run it after a change to a drawing, then
tools/embed.py. A line of the .art file: `@name width height`, a line with the
colours used (numbers of the 256 of a terminal, in hex), then two lines for
each row: the signs, and for each sign the letter of its colour."""
import base64, io, os, sys
here = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, here)
import ink
from ink import *
import dragon_places, dragon_beasts

GAMES = {'dragon': [(dragon_places.PLACES, dragon_places.LOOK), (dragon_beasts.BEASTS, dragon_beasts.LOOK)]}
INKS = ''.join(chr(c) for c in range(48, 123) if chr(c) not in '\\`"')

def letters(name, cs):
    use = {}
    for t, F in cs:
        for ch, f in zip(t, F):
            if ch != ' ': use[int(f)] = use.get(int(f), 0)+1
    top = sorted(use, key=lambda c: -use[c])[:len(INKS)]
    near = {c: c if c in top else min(top, key=lambda k: ((XT[k-16]-XT[c-16])**2).sum()) for c in use}
    while not cs[0][0].strip(): cs = cs[1:]          # no empty rows above and below
    while not cs[-1][0].strip(): cs = cs[:-1]
    out = ['@%s %d %d' % (name, len(cs[0][0]), len(cs)), ''.join('%02x' % c for c in top)]
    for t, F in cs:
        out += ['|'+t.rstrip(), '|'+''.join(INKS[top.index(near[int(f)])] if ch != ' ' else ' ' for ch, f in zip(t, F)).rstrip()]
    return out

game = sys.argv[1]; root = os.path.dirname(os.path.dirname(here)); out = []
os.makedirs(f'{root}/media/{game}', exist_ok=True)
for pics, look in GAMES[game]:
    for name, draw in pics.items():
        ink.INK[0] = False; im = draw().image().resize((560, 392), Image.LANCZOS)
        b = io.BytesIO(); im.save(b, 'WEBP', quality=62, method=6)
        open(f'{root}/media/{game}/{name}.svg', 'w').write('<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" viewBox="0 0 560 392" width="560" height="392"><image width="560" height="392" xlink:href="data:image/webp;base64,%s"/></svg>\n' % base64.b64encode(b.getvalue()).decode())
        ink.INK[0] = True; q = draw().image(); lk = look.get(name, (W/2, H/2, 1.0)); sm = FACE if name in ('lucia', 'daniel') else SMALL
        out += letters(name, cells(frame(q, sm, lk), *sm)) + letters(name, cells(frame(q, LARGE, (lk[0], lk[1], 1.0)), *LARGE))
open(f'{root}/stories/{game}.art', 'w').write('\n'.join(out)+'\n')
print(len(out), 'lines')
