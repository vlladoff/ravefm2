"""OTT (firmware/rfm/engine/tb_ott.c): ott_test.c with the sanitizers, then the panel's way to it, the song playing."""
import os
import re
import subprocess
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", "..", ".."))


def crest(x):
    return 20 * np.log10(np.abs(x).max() / np.sqrt((x ** 2).mean()))


def panel(h):
    """track 5 (the lead) alone, FX > EXTRA, TYPE four up to OTT, DEPTH to its top; and the same with the knobs left"""
    lv, cr, kn = [], [], []
    os.environ["RFM_KNOBLOG"] = "1"
    for ott in (0, 1):
        turn = "E2,1 " * 4 + "W100 " + "E3,1 " * 60 if ott else "W40 " * 4 + "W100 " + "W40 " * 60   # (the same time)
        err, a = h.run("rfm_shot", h.SONG + " " + "E1,1 " * 4 + f"W100 H7 K{h.W[12]} U7 W200 B2 W200 " + "E0,1 " * 5 + "W200 "
                       + turn + " W6000", wav=True)
        a = a[-5 * h.FS:].mean(1)
        lv.append(h.db(a)), cr.append(crest(a) if a.any() else 0)
        kn.append(re.findall(r"KNOB (\d) \+\d+ from (\d+) \[0\.\.(\d+)\]", err))
    del os.environ["RFM_KNOBLOG"]
    there = ("0", "3", "4") in kn[1] and kn[1][-1] == ("1", "127", "127") and not kn[0]   # (TYPE from its 4th to its 5th, the last)
    ok = there and lv[0] > -60 and (abs(lv[1] - lv[0]) >= 3 or abs(cr[1] - cr[0]) >= 3)
    h.record("EXTRA-OTT-PANEL", "PASS" if ok else "FAIL",
             f"the lead: OFF {lv[0]:.1f} dB, crest {cr[0]:.1f}; OTT {lv[1]:.1f} dB, crest {cr[1]:.1f}"
             + ("" if there else f"; the knobs did not get there: {kn[1][-1:]}"))


def hum(h):
    """track 5 (the lead), FLANGER and its RETURN, TREMOLO and OTT's DEPTH at their tops, one short note: silent again (the
    flanger's feedback rounds for ever, some steps of 16 bits, that OTT would bring up)"""
    os.environ["RFM_KNOBLOG"] = "1"
    err, a = h.run("rfm_shot", "W2800 " + "E1,1 " * 4 + "W100 B2 W200 " + "E0,1 " * 2 + "W200 E2,127 W100 E5,127 W100 " + "E0,1 " * 2
                   + "W200 E2,127 W100 E0,1 W200 " + "E2,1 " * 4 + "W100 E3,127 W300 K12 W20000", wav=True)
    del os.environ["RFM_KNOBLOG"]
    kn = re.findall(r"KNOB (\d) \+\d+ from (\d+) \[0\.\.(\d+)\]", err)
    there = ("0", "3", "4") in kn and len(kn) == 8        # (FLANGER 2, TREMOLO 1, TYPE 4, DEPTH 1)
    pk, end = np.abs(a).max(), np.abs(a[-h.FS:]).max()
    h.record("EXTRA-OTT-HUM", "PASS" if there and pk > 1000 and end == 0 else "FAIL",
             f"a note's peak {pk:.0f}, the last of 20 s {end:.2f} (0)" + ("" if there else f"; the knobs did not get there: {kn}"))


def rest(h):
    """track 5, FLANGER standing still, its RETURN at its top, then OTT, DEPTH at its top: silent by itself, before OTT's own way
    down (from 2.4 s on: what the flanger held for ever was heard moving then)"""
    err, a = h.run("rfm_shot", "W2800 " + "E1,1 " * 4 + "W100 B2 W200 " + "E0,1 " * 2 + "W200 E2,127 W100 E3,-127 W100 E4,-127 W100 E5,127 "
                   + "W100 " + "E0,1 " * 3 + "W200 " + "E2,1 " * 4 + "W100 E3,127 W100 E4,-127 W300 K12 W6000", wav=True)
    on = np.flatnonzero(np.abs(a).max(axis=1))
    t = (on[-1] - on[0]) / h.FS if len(on) else -1
    h.record("EXTRA-OTT-REST", "PASS" if np.abs(a).max() > 1000 and 0 < t < 2.2 else "FAIL",
             f"a note's peak {np.abs(a).max():.0f}, silent {t:.1f} s after its start (under 2.2)")


def run(h):
    exe = os.path.join(h.B, "ott_test")
    r = subprocess.run(["gcc", "-O1", "-g", *h.FLAGS.split(), "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                        "-o", exe, os.path.join(HERE, "ott_test.c"), "firmware/rfm/engine/tb_ott.c", "firmware/rfm/engine/tb_dsp.c",
                        "-lm"], cwd=ROOT, capture_output=True, text=True)
    for mode in ("off", "up", "down", "silence", "split", "max"):
        tid = f"EXTRA-OTT-{mode.upper()}"
        if r.returncode:
            h.record(tid, "FAIL", f"ott_test.c does not compile: {r.stderr[:300]}")
            continue
        t = subprocess.run([exe, mode], capture_output=True, text=True, errors="replace", timeout=900)
        ok = t.returncode == 0 and not t.stderr
        h.record(tid, "PASS" if ok else "FAIL", t.stdout.strip() if ok else (t.stderr.strip() or t.stdout.strip())[:300])
    panel(h)
    hum(h)
    rest(h)
