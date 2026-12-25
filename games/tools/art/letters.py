"""Pictures made of letters for a terminal, drawn by hand in a text file:

  @wolf mirror  @y Vw          a picture; after its name signs that always have
                               the same colour (here @ is yellow and V white)
  the signs of a row§ g 3-5w   the colour of the row, then of some columns

A picture is 40 signs wide. With `mirror` a row is the left half, 20 signs, and
the right half is the same seen in a mirror. The letters of the colours are in
COLOURS. Outlines are drawn with signs that go the way of the line, / \\ | _ -
. ' `, the inside stays nearly empty."""
import re
COLOURS = dict(w='#f4f4f4', s='#a8b4c8', d='#707888', k='#586070', a='#8fa6cc', A='#5a6f98', r='#ff5050', R='#b83434', f='#ff6420', o='#ff9a3c',
               y='#ffd23c', Y='#ffefb8', l='#b8e060', g='#5fd75f', G='#3f8f4f', c='#5fd7ff', b='#5f9bff', B='#3f5fbf', p='#b48cff', P='#7550b0',
               m='#ff87af', t='#e8b888', n='#b87a42', N='#9c6640')
WIDTH = 40
TURN = str.maketrans("/\\()<>[]{}`'", "\\/)(><][}{'`")

def read(path):
    """{name: [(signs, [colour letter of each])]}"""
    pics, name, half, always = {}, None, False, {}
    for n, line in enumerate(open(path, encoding='utf-8'), 1):
        line = line.rstrip('\n')
        if '§' not in line:
            m = re.match(r'@(\w+)( mirror)?\s*(.*)$', line)
            if m: name, half, always = m[1], bool(m[2]), {t[0]: t[1] for t in m[3].split()}; pics[name] = []
            continue
        signs, spec = line.split('§'); w = WIDTH//2 if half else WIDTH; spec = spec.split()
        if len(signs) != w: raise SystemExit('%s:%d %s: %d signs, not %d' % (path, n, name, len(signs), w))
        col = [always.get(ch, spec[0]) for ch in signs]
        for s in spec[1:]:
            a, b, c = re.match(r'(\d+)-(\d+)(\w)$', s).groups()
            for i in range(int(a), min(w, int(b)+1)): col[i] = c
        if half: signs += signs[::-1].translate(TURN); col += col[::-1]
        pics[name].append((signs, col))
    return pics
