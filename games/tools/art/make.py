#!/usr/bin/env python3
"""Writes the pictures of a game where the wapp takes them from:

  python3 tools/art/make.py dragon

  stories/dragon.art        for a terminal: tools/art/dragon.txt, drawn by hand
                            in coloured letters (letters.py says how)
  media/dragon/<name>.svg   for the page of a phone: drawn by dragon_places.py
                            and dragon_beasts.py (`letters` leaves these alone:
                            python3 tools/art/make.py dragon letters)

Needs numpy and pillow. Run tools/embed.py after it. A line of the .art file:
`@name width height`, a line with the colours used (numbers of the 256 of a
terminal, in hex), then two lines for each row: the signs, and for each sign
the letter of its colour."""
import base64, io, os, sys
here = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, here)
import letters
from ink import Image, nearest, np, rgb
import dragon_places, dragon_beasts

GAMES = {'dragon': [dragon_places.PLACES, dragon_beasts.BEASTS]}
INKS = ''.join(chr(c) for c in range(48, 123) if chr(c) not in '\\`"')
NUMBER = {k: int(nearest(np.array([rgb(v)]))[0]) for k, v in letters.COLOURS.items()}

def rows(name, pic):
    use = sorted({c for t, col in pic for ch, c in zip(t, col) if ch != ' '})
    out = ['@%s %d %d' % (name, letters.WIDTH, len(pic)), ''.join('%02x' % NUMBER[c] for c in use)]
    for t, col in pic:
        out += ['|'+t.rstrip(), '|'+''.join(INKS[use.index(c)] if ch != ' ' else ' ' for ch, c in zip(t, col)).rstrip()]
    return out

game = sys.argv[1]; root = os.path.dirname(os.path.dirname(here))
drawn = letters.read(f'{here}/{game}.txt'); names = [n for pics in GAMES[game] for n in pics]
if set(drawn) != set(names): raise SystemExit('not in both: %s' % sorted(set(drawn) ^ set(names)))
open(f'{root}/stories/{game}.art', 'w').write('\n'.join(l for n in names for l in rows(n, drawn[n]))+'\n')
if 'letters' in sys.argv: raise SystemExit
os.makedirs(f'{root}/media/{game}', exist_ok=True)
for pics in GAMES[game]:
    for name, draw in pics.items():
        im = draw().image().resize((560, 392), Image.LANCZOS)
        b = io.BytesIO(); im.save(b, 'WEBP', quality=62, method=6)
        open(f'{root}/media/{game}/{name}.svg', 'w').write('<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" viewBox="0 0 560 392" width="560" height="392"><image width="560" height="392" xlink:href="data:image/webp;base64,%s"/></svg>\n' % base64.b64encode(b.getvalue()).decode())
