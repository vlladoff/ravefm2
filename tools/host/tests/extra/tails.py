"""A long release's end (tb_engine_render: the cut once it is quiet, the output's 24 bits): SUB SINE on the track 4, RELEASE
at its longest, one short key, and the sound as it dies away."""
import numpy as np

NOTE = "W2800 E1,1 E1,1 E1,1 W100 E6,1 W100 B4 W200 E5,127 W200 "
DRIVE = "B7 W200 " + "E0,1 " * 10 + "W200 E5,127 W200 "    # (GLO, its last page: MASTER, DRIVE)
PLAY = "K7 W100000"


def tail(h, script, huds):
    """the sound, its last sample that is not zero, what is wrong with the recording itself (or nothing)"""
    err, a = h.run("rfm_shot", script, wav=True)
    lost = [x for x in huds if f"HUD {x}" not in err]
    on = np.flatnonzero(np.abs(a).max(axis=1))
    if lost:
        return a, 0, f"not reached in the script: {', '.join(lost)}"
    if not len(on) or np.abs(a).max() < 1000:
        return a, 0, "the key was not heard"
    return a, int(on[-1]), ""


def run(h):
    a, last, bad = tail(h, NOTE + PLAY, ["BASS | SUB SINE"])
    if bad:
        h.record("EXTRA-TAIL-END", "FAIL", bad)
    else:
        lv = h.db(a[last + 1 - h.FS // 10:last + 1])
        ends = len(a) - 1 - last >= h.FS
        h.record("EXTRA-TAIL-END", "PASS" if lv < -80 and ends else "FAIL",
                 f"the last 100 ms {lv:.1f} dB (under -80), {'silence' if ends else 'NOT silent'} from {last / h.FS:.1f} s of {len(a) / h.FS:.1f}")
    a, last, bad = tail(h, NOTE + DRIVE + PLAY, ["BASS | SUB SINE", "PAGE | MASTER"])
    if bad:
        h.record("EXTRA-TAIL-DRIVE", "FAIL", bad)
    else:
        pk = np.abs(a[-h.FS:]).max()
        h.record("EXTRA-TAIL-DRIVE", "PASS" if pk == 0 else "FAIL",
                 f"DRIVE up: the last second's peak {pk:.0f} (0), silence from {last / h.FS:.1f} s of {len(a) / h.FS:.1f}")
