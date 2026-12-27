#!/usr/bin/env python3
"""Check deva_shape.h against HarfBuzz, word by word.

HarfBuzz shaping the real font is the only definition of "correct" we
have, so the test is a diff: shape a corpus both ways and compare the
glyph id sequences. Anything the device shaper gets wrong shows up as
the two lists disagreeing, with the word that triggered it.

    python3 tools/test/test_shape.py
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FONT = os.path.join(ROOT, "assets", "fonts", "Sahitya-Bold.ttf")
BIN  = "/tmp/claude-501/shape_dump"

# The spec's cases, plus Nepali the device will actually meet.
WORDS = """
भाषा तिमीले नेपाली कम्प्युटर प्रयोग क्षमता सप्तरी
कि की ति ती नि मे से
क् क्त क्त्र क्न क्म
क्ष त्र ज्ञ श्र
सप्त शब्द प्रश्न स्वास्थ्य
नमस्ते धन्यवाद खुसी दुखी माया घर पानी खाना
र्क र्म कं कृ कँ कः
अ आ इ ई उ ऊ ए ऐ ओ औ
""".split()


def fuzz(n=400, seed=7):
    """Random syllables. Hand-picked words only prove the cases you
    thought of; this is for the rules, not the vocabulary."""
    import random
    r = random.Random(seed)
    cons = [chr(c) for c in range(0x0915, 0x093A)]
    matr = [chr(c) for c in range(0x093E, 0x094D)]
    mark = ["\u0901", "\u0902", "\u0903", ""]
    out = []
    for _ in range(n):
        w = ""
        for _ in range(r.randint(1, 3)):          # syllables
            for _ in range(r.randint(0, 2)):      # stacked consonants
                w += r.choice(cons) + "\u094D"
            w += r.choice(cons)
            if r.random() < 0.6: w += r.choice(matr)
            w += r.choice(mark)
        out.append(w)
    return out


def hb(word):
    out = subprocess.run(
        ["hb-shape", "--font-file=" + FONT, "--no-glyph-names", "--no-clusters",
         "--no-positions", word],
        capture_output=True, text=True).stdout.strip()
    return [] if not out or out == "[]" else out.strip("[]").split("|")


def main():
    src = os.path.join(ROOT, "tools", "test", "shape_dump.cpp")
    subprocess.run(["c++", "-std=c++17", "-O1", "-w", "-DPROGMEM=", src, "-o", BIN],
                   check=True)

    corpora = [("real words", WORDS), ("random syllables", fuzz())]
    allw = [w for _, ws in corpora for w in ws]
    dumped = subprocess.run([BIN], input="\n".join(allw), capture_output=True,
                            text=True).stdout.strip().split("\n")
    mine = {}
    for line in dumped:
        word, _, gids = line.partition("\t")
        mine[word] = gids.split() if gids else []

    failed_real = 0
    for name, words in corpora:
        bad = 0
        for w in words:
            want, got = hb(w), mine.get(w, [])
            if want != got:
                bad += 1
                if name == "real words":
                    print("  FAIL %-14s want %-28s got %s"
                          % (w, " ".join(want), " ".join(got)))
        print("%-18s %3d words, %3d differ from HarfBuzz  (%.0f%% exact)"
              % (name, len(words), bad, 100.0 * (len(words) - bad) / len(words)))
        if name == "real words":
            failed_real = bad
    # Random stacks are a stress test, not a promise. Real words are.
    return 1 if failed_real else 0


if __name__ == "__main__":
    sys.exit(main())
