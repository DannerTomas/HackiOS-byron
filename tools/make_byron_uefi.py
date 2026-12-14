#!/usr/bin/env python3
"""Create the byron UEFI package from a local myron (SM8850) checkout.

Local-only helper: it reads the gitignored `upstream/` and `device-dump/`
directories and writes `upstream/byron-uefi`.  The checked-in source of the
result lives in `device/uefi/byron/`; the generated package is intentionally
ignored because it contains the phone's own DTB.
"""
from __future__ import annotations

import argparse
import shutil
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def rename_text(dst: Path) -> None:
    repl = [
        ("myronPkg", "byronPkg"),
        ("myron", "byron"),
        ("Myron", "Byron"),
        ("MYRON", "BYRON"),
        ("Redmi K90 Pro Max", "Xiaomi 17 Max"),
        ("Poco F8 Ultra", "Xiaomi 17 Max"),
        ("25102RKBEC", "2605EPN8EC"),
        ("d22ap", "canoe"),
    ]
    suffixes = {".py", ".c", ".h", ".inf", ".dsc", ".fdf", ".dec", ".inc", ".toml", ".yml", ".yaml", ".md", ".txt"}
    for path in dst.rglob("*"):
        if not (path.is_file() and path.suffix.lower() in suffixes):
            continue
        try:
            text = path.read_text(encoding="utf-8")
        except UnicodeDecodeError:
            continue
        new = text
        for a, b in repl:
            new = new.replace(a, b)
        if new != text:
            path.write_text(new, encoding="utf-8", newline="\n")


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--source", type=Path, default=ROOT / "upstream/myron-uefi", help="myron-uefi checkout")
    p.add_argument("--dtb", type=Path, default=ROOT / "device-dump/byron_live.dtb", help="byron live FDT (private)")
    p.add_argument("--out", type=Path, default=ROOT / "upstream/byron-uefi", help="output package")
    args = p.parse_args()

    if not args.source.is_dir():
        raise SystemExit(f"source not found: {args.source}")
    if not args.dtb.is_file():
        raise SystemExit(f"live DTB not found: {args.dtb} (it is private; keep it in device-dump/)")
    if args.out.exists():
        shutil.rmtree(args.out)
    shutil.copytree(args.source, args.out)

    pkg = args.out / "Platforms/Xiaomi/myronPkg"
    pkg.rename(args.out / "Platforms/Xiaomi/byronPkg")
    for path in sorted(args.out.rglob("*"), key=lambda x: len(x.parts), reverse=True):
        if "myron" in path.name.lower():
            path.rename(path.with_name(path.name.replace("myron", "byron").replace("Myron", "Byron")))

    rename_text(args.out)

    dtb_dir = args.out / "Resources/DTBs"
    dtb_dir.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(args.dtb, dtb_dir / "byron.dtb")

    cfg = args.out / "Resources/Configs/byron.toml"
    text = cfg.read_text(encoding="utf-8").replace("header_version = 0", "header_version = 4")
    cfg.write_text(text, encoding="utf-8", newline="\n")

    print(f"created {args.out}")
    print(f"  package: {args.out / 'Platforms/Xiaomi/byronPkg'}")
    print(f"  DTB:     {dtb_dir / 'byron.dtb'} ({(dtb_dir / 'byron.dtb').stat().st_size} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
