#!/usr/bin/env python3
"""Write template_c.h: template.c as one C string, for the Script screen's
first text. Run after editing template.c:  python3 tools/embed_template.py"""
import os
here = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(here, '..', 'template.c'), encoding='utf-8').read()
out = ['/* Generated from template.c by tools/embed_template.py: do not edit. */',
       'static const char k_template[] =']
for line in src.splitlines(True):
    esc = line.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n')
    out.append('    "' + esc + '"')
out[-1] += ';'
open(os.path.join(here, '..', 'template_c.h'), 'w', encoding='utf-8').write('\n'.join(out) + '\n')
