#!/usr/bin/env python3
"""Merges src/cord.hpp and every header it includes into a single cord.hpp at the repo root.

Starts from src/cord.hpp and follows its local includes ("x.hpp"), so a new header needs no
change here. Each header is inlined once, after the headers it includes. System includes
(<x>) are collected, deduplicated and listed once at the top.

Usage: python3 scripts/gen_single_header.py [output path, default: cord.hpp at the repo root]
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / 'src'
ENTRY = 'cord.hpp'

LOCAL_INCLUDE = re.compile(r'^\s*#\s*include\s*"([^"]+)"')
SYSTEM_INCLUDE = re.compile(r'^\s*#\s*include\s*<([^>]+)>')
PRAGMA_ONCE = re.compile(r'^\s*#\s*pragma\s+once\b')
PROJECT_VERSION = re.compile(r'project\s*\(\s*cord\b[^)]*\bVERSION\s+([0-9.]+)', re.IGNORECASE)


def version():
    match = PROJECT_VERSION.search((ROOT / 'CMakeLists.txt').read_text())
    return match.group(1) if match else 'unknown'


def inline(name, included_from, done, in_progress, system_includes, body):
    """Appends name's content to body, after the content of every local header it includes."""
    if name in done:
        return
    if name in in_progress:
        sys.exit(f'error: include cycle through {name}')

    path = SRC / name
    if not path.is_file():
        sys.exit(f'error: {name} not found in src/ (included from {included_from})')

    in_progress.add(name)
    lines = path.read_text().splitlines(keepends=True)
    for line in lines:
        match = LOCAL_INCLUDE.match(line)
        if match:
            inline(match.group(1), name, done, in_progress, system_includes, body)
    in_progress.remove(name)
    done.add(name)

    content = []
    for line in lines:
        if PRAGMA_ONCE.match(line) or LOCAL_INCLUDE.match(line):
            continue
        match = SYSTEM_INCLUDE.match(line)
        if match:
            system_includes.add(match.group(1))
            continue
        content.append(line)

    body.append(f'\n// ---- {name} ----\n\n')
    body.extend(content)


def collapse_blank_lines(lines):
    """Keeps at most one blank line in a row, which the removed includes leave behind."""
    result = []
    for line in lines:
        if line.strip() == '' and result and result[-1].strip() == '':
            continue
        result.append(line)
    return result


def main():
    output = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'cord.hpp'

    system_includes = set()
    body = []
    inline(ENTRY, 'the command line', set(), set(), system_includes, body)

    lines = [
        f'// cord v{version()}, a config reader: https://github.com/louisbgl/cord-cpp\n',
        '// Generated from src/ by scripts/gen_single_header.py, do not edit by hand.\n',
        '\n',
        '#pragma once\n',
        '\n',
    ]
    lines += [f'#include <{name}>\n' for name in sorted(system_includes)]
    lines += body

    lines = ''.join(lines).splitlines(keepends=True)
    output.write_text(''.join(collapse_blank_lines(lines)))
    print(f'Generated {output}')


if __name__ == '__main__':
    main()
