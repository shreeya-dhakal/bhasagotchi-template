#!/usr/bin/env python3
"""Check that every word looked up by name resolves to exactly one row.

wordIndexOf() matches on the romanized string and returns the FIRST
row that matches. Two rows can legitimately share a romanization -
chha is both "six" and "is", and they are the same word in Devanagari
too - so duplicates are not themselves an error. Referencing an
ambiguous one is: the lookup silently binds to whichever comes first,
which is how CUE_IDLE "tara" ended up meaning "but" instead of "star".

    python3 tools/test/test_names.py
"""
import collections
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def read(name):
    return open(os.path.join(ROOT, name), encoding="utf-8").read()


def words():
    src = read("words.h")
    body = src[src.index("static const Word WORDS[]"):]
    body = body[:body.index("\n};")]
    return re.findall(r'\{"([^"]*)",\s*"([^"]*)",\s*"([^"]*)",\s*(TAMA_\w+)\}', body)


def referenced():
    """Every string the firmware hands to wordIndexOf(), with its source."""
    out = []
    for fname, pattern in (
        ("events.h",   r'\{"([a-z ]+)",\s*"'),
        ("festival.h", r'\{"[A-Za-z]+",\s*"([a-z ]+)"'),
        ("speech.h",   r'\{CUE_\w+,\s*"([a-z ]+)"'),
        ("actions.h",  r'\{"([a-z ]+)",\s*"'),
    ):
        for m in re.finditer(pattern, read(fname)):
            out.append((fname, m.group(1)))
    return out


def main():
    rows = words()
    count = collections.Counter(w for w, _, _, _ in rows)
    dups = {w: n for w, n in count.items() if n > 1}

    bad = 0
    for fname, name in referenced():
        if name not in count:
            print("  FAIL %-12s '%s' is not in words.h" % (fname, name))
            bad += 1
        elif count[name] > 1:
            meanings = [m for w, m, _, _ in rows if w == name]
            print("  FAIL %-12s '%s' is ambiguous: %s" % (fname, name, meanings))
            print("       wordIndexOf picks the first, '%s'" % meanings[0])
            bad += 1

    print("%d words, %d referenced by name, %d ambiguous rows"
          % (len(rows), len(referenced()), len(dups)))
    for w, n in sorted(dups.items()):
        meanings = [m for x, m, _, _ in rows if x == w]
        print("  note: '%s' appears %d times (%s) - fine while nothing "
              "looks it up" % (w, n, ", ".join(meanings)))
    print("%d problems" % bad)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
