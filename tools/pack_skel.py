#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Packs HOME's skeletons: each frame's run-length bytes as an LZ4 block of its own (tools/lz4blk.py), unpacked by
firmware/rfm/engine/rfm_lz4.h before it is drawn. Nothing lost: every block is decoded and compared.
  pack_skel.py [HEADER]     HEADER (default firmware/rfm/gen/rfm_skel.h, its frames not yet packed) rewritten in place
write_header() is also how tools/gen_home.py writes it."""
import re
import sys
from pathlib import Path

import lz4blk

HEADER = Path(__file__).resolve().parent.parent / "firmware" / "rfm" / "gen" / "rfm_skel.h"


def write_header(path, comment, height, nfr, idle, widths, frames):
    """frames[dancer][frame]: the frame's run-length bytes; (the packed bytes, the unpacked)"""
    body, offs, total = [], [], 0
    for k, seq in enumerate(frames):
        data, o = bytearray(), []
        for f, raw in enumerate(seq):
            raw = bytes(raw)
            blk = lz4blk.compress(raw)
            if lz4blk.decompress(blk) != raw:
                sys.exit(f"pack_skel: dancer {k}, frame {f}: the decode differs")
            o.append(len(data))
            data += blk
        o.append(len(data))                                # (the end of the last one)
        if len(data) > 0xFFFF:
            sys.exit(f"pack_skel: dancer {k}: {len(data)} bytes, past a 16-bit offset")
        offs.append(o)
        total += len(data)
        body.append(f"static const uint8_t RFM_SKEL_LZ_{k}[{len(data)}] = {{")
        body += ["    " + ", ".join(str(v) for v in data[j:j + 32]) + "," for j in range(0, len(data), 32)]
        body.append("};")
    raw_total = sum(len(raw) for seq in frames for raw in seq)
    L = [comment,
         "/* each frame an LZ4 block of its own (tools/pack_skel.py), unpacked by rfm_lz4.h */",
         f"#define RFM_SKEL_H {height}", f"#define RFM_SKEL_NFR {nfr}", f"#define RFM_SKEL_IDLE {idle}",
         f"#define RFM_SKEL_MAX {max(len(raw) for seq in frames for raw in seq)}"]
    L += body
    L.append("static const uint8_t *const RFM_SKEL_LZ[2] = {RFM_SKEL_LZ_0, RFM_SKEL_LZ_1};")
    L.append("static const uint16_t RFM_SKEL_OFF[2][RFM_SKEL_NFR + 1] = {"
             + ", ".join("{" + ", ".join(str(x) for x in o) + "}" for o in offs) + "};")
    L.append("static const uint8_t RFM_SKEL_W[2] = {%d, %d};" % tuple(widths))
    L.append(f"/* {total} bytes, {raw_total} unpacked */")
    Path(path).write_text("\n".join(L) + "\n")
    return total, raw_total


def read_header(path):
    """the unpacked header's parts, as write_header takes them"""
    t = Path(path).read_text()
    rle = [re.search(rf"RFM_SKEL_RLE_{k}\[(\d+)\] = \{{(.*?)\}};", t, re.S) for k in range(2)]
    if not all(rle):
        sys.exit(f"pack_skel: {path}: no RFM_SKEL_RLE arrays (packed already?)")

    def define(name):
        return int(re.search(rf"#define RFM_SKEL_{name} (\d+)", t).group(1))

    nfr = define("NFR")
    off = re.search(r"RFM_SKEL_OFF\[2\]\[RFM_SKEL_NFR\] = \{\{(.*?)\}, \{(.*?)\}\};", t)
    widths = re.search(r"RFM_SKEL_W\[2\] = \{(\d+), (\d+)\};", t)
    frames = []
    for k, m in enumerate(rle):
        data = bytes(int(v) for v in m.group(2).split(",") if v.strip())
        o = [int(v) for v in off.group(k + 1).split(",")] + [len(data)]
        if len(data) != int(m.group(1)) or len(o) != nfr + 1:
            sys.exit(f"pack_skel: {path}: dancer {k}: its sizes do not agree")
        frames.append([data[a:b] for a, b in zip(o, o[1:])])
    return t.split("\n", 1)[0], define("H"), nfr, define("IDLE"), [int(w) for w in widths.groups()], frames


def main():
    path = Path(sys.argv[1]) if len(sys.argv) > 1 else HEADER
    total, raw_total = write_header(path, *read_header(path))
    print(f"{raw_total} bytes -> {total} bytes")


if __name__ == "__main__":
    main()
