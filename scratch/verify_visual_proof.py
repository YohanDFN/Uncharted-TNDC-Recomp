#!/usr/bin/env python3
"""Verify one published PNG, its provenance, and its embedded copy."""

import argparse
import base64
import hashlib
from html.parser import HTMLParser
import json
from pathlib import Path
import struct


class CaptureSection(HTMLParser):
    def __init__(self, anchor):
        super().__init__()
        self.anchor = anchor
        self.container = None
        self.depth = 0
        self.anchors = 0
        self.images = []

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        if attrs.get("id") == self.anchor:
            self.anchors += 1
            if tag != "img":
                self.container = tag
        if self.container == tag:
            self.depth += 1
        if tag == "img" and (self.depth or attrs.get("id") == self.anchor):
            src = attrs.get("src", "")
            if src.startswith("data:image/png;base64,"):
                self.images.append(src.split(",", 1)[1])

    def handle_endtag(self, tag):
        if tag == self.container:
            self.depth -= 1
            if self.depth == 0:
                self.container = None


def verify(folder, anchor, index):
    provenance = json.loads((folder / "provenance.json").read_text(encoding="utf-8-sig"))
    captures = [capture for capture in provenance["captures"] if capture.get("id") == anchor]
    if len(captures) != 1:
        raise ValueError("la provenance doit contenir une capture avec cet identifiant")
    capture = captures[0]
    png = folder / capture["path"]
    data = png.read_bytes()
    if len(data) < 24 or data[:16] != b"\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR":
        raise ValueError(f"en-tête PNG invalide : {png}")
    dimensions = list(struct.unpack(">II", data[16:24]))
    digest = hashlib.sha256(data).hexdigest()
    if capture["sha256"].lower() != digest or capture["size"] != dimensions:
        raise ValueError(f"dimensions ou SHA-256 divergents : {png}")

    html = folder / "preuves_avancement.html"
    section = CaptureSection(anchor)
    with html.open(encoding="utf-8-sig") as source:
        for line in source:
            section.feed(line)
    section.close()
    if section.anchors != 1 or not any(
        base64.b64decode(image, validate=True) == data for image in section.images
    ):
        raise ValueError(f"ancre ou PNG embarqué divergent : {html}#{anchor}")

    link = html.resolve().relative_to(index.parent.resolve()).as_posix() + f"#{anchor}"
    if f"]({link})" not in index.read_text(encoding="utf-8-sig"):
        raise ValueError(f"lien absent dans {index} : {link}")
    print(f"OK : {anchor} · {dimensions[0]}x{dimensions[1]} · SHA-256 {digest}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("anchor")
    parser.add_argument(
        "--index", type=Path,
        default=Path(__file__).resolve().parent.parent / "docs" / "PREUVES_AVANCEMENT.md",
    )
    args = parser.parse_args()
    try:
        verify(args.folder, args.anchor, args.index)
    except (KeyError, OSError, ValueError) as exc:
        parser.exit(1, f"FAIL : {exc}\n")


if __name__ == "__main__":
    main()
