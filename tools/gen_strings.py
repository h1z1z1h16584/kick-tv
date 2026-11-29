#!/usr/bin/env python3
"""Turn app/js/i18n.js into ps5/src/strings.inc for the PS5 port.

The Tizen app keeps its interface texts in a JavaScript object. Parsing that
object with node (already needed for dev/server.js) and emitting a C++ table
keeps the port's texts identical to the TV app's, in all ten languages, without
copying them by hand.

    python3 ps5/tools/gen_strings.py        # rewrites ps5/src/strings.inc
"""
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))  # ps5/
REPO = os.path.dirname(ROOT)
SRC = os.path.join(REPO, 'app', 'js', 'i18n.js')
OUT = os.path.join(ROOT, 'src', 'strings.inc')


def object_source(text):
    """The `{ ... }` that follows `var dict = `, brace-matched, quotes aware."""
    start = text.index('var dict = ') + len('var dict = ')
    if text[start] != '{':
        raise SystemExit('i18n.js: dict does not start with {')
    depth = 0
    i = start
    quote = None
    while i < len(text):
        ch = text[i]
        if quote:
            if ch == '\\':
                i += 2
                continue
            if ch == quote:
                quote = None
        elif ch in '\'"`':
            quote = ch
        elif ch == '{':
            depth += 1
        elif ch == '}':
            depth -= 1
            if depth == 0:
                return text[start:i + 1]
        i += 1
    raise SystemExit('i18n.js: unterminated dict')


def dump_with_node(source):
    script = 'process.stdout.write(JSON.stringify(%s))' % source
    out = subprocess.run(['node', '-e', script], check=True, capture_output=True)
    return json.loads(out.stdout)


def cpp_string(s):
    out = []
    for byte in s.encode('utf-8'):
        if byte == 0x22:
            out.append('\\"')
        elif byte == 0x5C:
            out.append('\\\\')
        elif 0x20 <= byte < 0x7F:
            out.append(chr(byte))
        else:
            # Octal, never hex: a hex escape would swallow the character after
            # it (\xc5\x82 needs three octal digits to stay one byte).
            out.append('\\%03o' % byte)
    text = ''.join(out)
    return '"%s"' % text


def main():
    with open(SRC, encoding='utf-8') as f:
        text = f.read()
    table = dump_with_node(object_source(text))
    languages = sorted(table)
    keys = sorted({k for lang in languages for k in table[lang]})
    en = table.get('en', {})
    missing = [k for k in keys if k not in en]
    if missing:
        raise SystemExit('keys missing from English: %s' % ', '.join(missing))

    lines = [
        '// Generated from app/js/i18n.js by ps5/tools/gen_strings.py. Do not edit.',
        '// %d languages, %d keys.' % (len(languages), len(keys)),
        '',
        'static const char* const kLangCodes[] = {%s};' % ', '.join(cpp_string(l) for l in languages),
        'static const int kLangCount = %d;' % len(languages),
        '',
        'static const char* const kKeys[] = {',
    ]
    for k in keys:
        lines.append('    %s,' % cpp_string(k))
    lines += ['};', 'static const int kKeyCount = %d;' % len(keys), '',
              '// One row per language, in kLangCodes order; missing texts fall back to English.',
              'static const char* const kValues[%d][%d] = {' % (len(languages), len(keys))]
    for lang in languages:
        row = []
        for k in keys:
            value = table[lang].get(k)
            row.append(cpp_string(value) if value is not None else 'nullptr')
        lines.append('    { // %s' % lang)
        for k, cell in zip(keys, row):
            lines.append('        %s, // %s' % (cell, k))
        lines.append('    },')
    lines += ['};', '']
    with open(OUT, 'w', encoding='utf-8') as f:
        f.write('\n'.join(lines))
    print('wrote %s: %d languages, %d keys' % (OUT, len(languages), len(keys)))


if __name__ == '__main__':
    sys.exit(main())
