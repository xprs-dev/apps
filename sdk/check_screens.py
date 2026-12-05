#!/usr/bin/env python3
"""Fail when a wapp's screens/*.ui.json name two screens alike.

ui.screen.open finds a screen by its name, so the second one of a name is
never shown: Devices 1.5.0-1.5.2 had two "Firmware" screens and its
over-the-air update page could not be opened. Run by build-archive.sh.

    python3 sdk/check_screens.py <wapp dir>
"""
import collections
import glob
import json
import sys


def names(o, out):
    if isinstance(o, dict):
        if o.get('$') == 'screen' and o.get('name'):
            out[o['name']] += 1
        for v in o.values():
            names(v, out)
    elif isinstance(o, list):
        for v in o:
            names(v, out)


def main(d):
    seen = collections.Counter()
    for f in sorted(glob.glob(d + '/screens/*.json')):
        with open(f) as fh:
            names(json.load(fh), seen)
    twice = sorted(k for k, v in seen.items() if v > 1)
    if twice:
        print('%s: screens named more than once: %s' % (d, ', '.join(twice)))
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1]))
