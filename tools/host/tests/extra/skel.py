"""HOME's packed skeletons (firmware/rfm/gen/rfm_skel.h, unpacked by rfm_lz4.h): skel_test.c with the sanitizers."""
import os
import subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", "..", ".."))
SAME = "67567 bytes, FNV-1a 0xcefb8cbf"                  # (the frames as they were before they were packed)


def run(h):
    exe = os.path.join(h.B, "skel_test")
    r = subprocess.run(["gcc", "-O1", "-g", "-std=gnu99", "-Wall", "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                        "-Ifirmware/rfm/engine", "-Ifirmware/rfm/gen", "-o", exe, os.path.join(HERE, "skel_test.c")],
                       cwd=ROOT, capture_output=True, text=True)
    for tid, mode in (("EXTRA-SKEL-SAME", "same"), ("EXTRA-SKEL-BOUND", "bound")):
        if r.returncode:
            h.record(tid, "FAIL", f"skel_test.c does not compile: {r.stderr[:300]}")
            continue
        t = subprocess.run([exe, mode], capture_output=True, text=True, errors="replace", timeout=900)
        out = t.stdout.strip()
        ok = t.returncode == 0 and not t.stderr and (mode != "same" or out == SAME)
        h.record(tid, "PASS" if ok else "FAIL", out if ok else (t.stderr.strip() or out)[:300])
