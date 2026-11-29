#!/usr/bin/env python3
"""Write template_c.h: the template scripts (t_*.c) as C strings, for the
Script screen. Run after editing a template:  python3 tools/embed_template.py"""
import os
here = os.path.dirname(os.path.abspath(__file__))
root = os.path.join(here, '..')
names = [('hello', 'Hello, with a database and the web'),
         ('echo', 'Echo'),
         ('watch', 'Web watcher'),
         ('digest', 'Daily digest'),
         ('chat', 'Chat'),
         ('guard', 'Spam guard')]
out = ['/* Generated from t_*.c by tools/embed_template.py: do not edit. */']


def cstr(name, text):
    lines = ['static const char k_t_%s[] =' % name]
    for line in text.splitlines(True):
        esc = line.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n')
        lines.append('    "' + esc + '"')
    lines[-1] += ';'
    return lines


for n, _ in names:
    out += cstr(n, open(os.path.join(root, 't_%s.c' % n), encoding='utf-8').read())
out.append('static const char *const k_template = k_t_hello;')
out.append('static const struct { const char *id; const char *title; const char *src; } k_templates[] = {')
for n, title in names:
    out.append('    { "%s", "%s", 0 },' % (n, title))
out.append('};')
out.append('static const char *template_src(int i)')
out.append('{')
out.append('    switch (i) {')
for i, (n, _) in enumerate(names):
    out.append('    case %d: return k_t_%s;' % (i, n))
out.append('    }')
out.append('    return k_t_hello;')
out.append('}')
out.append('#define TEMPLATE_N %d' % len(names))
open(os.path.join(root, 'template_c.h'), 'w', encoding='utf-8').write('\n'.join(out) + '\n')
