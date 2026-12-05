from pathlib import Path
import re
import struct
import sys

log = Path(sys.argv[1]).read_text(encoding="utf-8", errors="replace")
ud, srt = (
    [int(word, 16) for word in re.search(rf"\[C116d\] {label}: ([0-9a-f ]+)", log)[1].split()]
    for label in ("ud", "srt")
)
assert len(ud) == 16 and len(srt) == 52
header = re.search(r"\[C116d\] frame=(\d+) vs=f585649d ps=3371ae8d root=12 address=([0-9a-f]+)", log)
assert int(header[1]) >= 828
assert int(header[2], 16) == ((ud[12] | (ud[13] << 32)) & 0xffffffffffff)
assert "[C116d] capture complete bytes=208" in log

if len(sys.argv) > 3:
    reference = Path(sys.argv[3]).read_text(encoding="utf-8")
    draw = reference.split("BEGIN frame=828 draw=131 ", 1)[1].split("END_PASS", 1)[0]
    for index, sharp in enumerate((ud[:8], srt[8:16], srt[32:40], srt[:8], srt[16:24], srt[24:32])):
        expected = re.search(rf"fs_img{index} [^\n]+ raw=([0-9a-f,]+)", draw)[1]
        assert sharp == [int(word, 16) for word in expected.split(",")], f"T# {index}"
    for index, sharp in enumerate((ud[8:12], srt[40:44])):
        expected = re.search(rf"fs_samp{index} raw=([0-9a-f,]+)", draw)[1]
        assert sharp == [int(word, 16) for word in expected.split(",")], f"S# {index}"
    for index, sharp in enumerate((srt[48:52], srt[44:48])):
        expected = re.search(rf"V buffer_index={index} raw=([0-9a-f,]+)", draw)[1]
        words = [int(word, 16) for word in expected.split(",")]
        assert sharp[1:] == words[1:], f"V# {index} metadata"
        print(f"V# {index} base low dword current={sharp[0]:08x} C36={words[0]:08x}")
    print("C36 comparison passed (6 T#, 2 S#, 2 V# metadata)")

Path(sys.argv[2]).write_bytes(struct.pack("<68I", *ud, *srt))
print("16 user-data + 52 SRT dwords saved")
