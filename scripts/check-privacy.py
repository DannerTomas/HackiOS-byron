#!/usr/bin/env python3
"""Refuse to commit device-identifying material.

Run from the repository root. It checks the staged file list and the staged
contents (not the working tree) so a pre-commit hook sees exactly what would
be committed.

Exit status: 0 = clean, 1 = private material found.
"""
from __future__ import annotations

import re
import subprocess
import sys

PRIVATE_PATH = [
    r"(^|/)device-dump(/|$)",
    r"(^|/)upstream(/|$)",
    r"(^|/)notes(/|$)",
    r"(^|/)private(/|$)",
    r"(^|/)local(/|$)",
    r"(^|/)firmware(/|$)",
    r"(^|/)fw-[^/]*(/|$)",
    r"(^|/)tools/aosp(/|$)",
    r"(^|/)out(/|$)",
    r"(^|/)build(/|$)",
    r"(^|/)artifacts(/|$)",
    r"(^|/)dist(/|$)",
    r"(^|/)\.venv(/|$)",
    r"(^|/)venv(/|$)",
    r"(^|/)__pycache__(/|$)",
    r"\.(dtb|dtbo|img|bin|mbn|elf|fw|tlv|msc|apfs|ipsw|aea|dmg|tar|gz|tgz|zip|7z|"
    r"pem|key|p12|pfx|mobileprovision|log|tmp|bak|orig|rej|pyc|o|obj|efi|fd)$",
    r"(^|/)(wifi-mac|wlan_mac[^/]*|authorized_keys|known_hosts|id_rsa|id_ed25519)$",
]

# Property names / literal markers.  The *values* are deliberately not written
# here: the script must not contain the fingerprint it is trying to protect.
CONTENT = [
    ("MAC address", r"(?i)\b(?:[0-9a-f]{2}:){5}[0-9a-f]{2}\b"),
    ("serial property", r"ro\.(?:boot\.)?serialno|androidboot\.serialno|ro\.serialno"),
    ("IMEI/MEID property", r"persist\.radio\.imei|ro\.boot\.imei|persist\.radio\.meid"),
    ("panel cell ID", r"msm_drm\.panel_cell_id|\bpanel_cell_id\b"),
    ("OLED write-protection", r"msm_drm\.oled_wp|\boled_wp\b"),
    ("build fingerprint", r"swinfo\.fingerprint|ro\.build\.fingerprint"),
    ("Wi-Fi MAC file", r"(?i)\bwifi-mac\b|Intf\d+MacAddress=[0-9a-f]{12}"),
]

SKIP_CONTENT = {"scripts/check-privacy.py", ".gitignore"}


def git_text(*args: str) -> str:
    return subprocess.run(
        ["git", *args], check=True, capture_output=True, encoding="utf-8", errors="replace"
    ).stdout


def git_bytes(*args: str) -> bytes:
    return subprocess.run(["git", *args], check=True, capture_output=True).stdout


def main() -> int:
    staged = [line for line in git_text("diff", "--cached", "--name-only", "--diff-filter=ACMR").splitlines() if line]
    if not staged:
        print("privacy: nothing staged")
        return 0

    problems: list[str] = []
    for path in staged:
        for pattern in PRIVATE_PATH:
            if re.search(pattern, path, re.IGNORECASE):
                problems.append(f"private path staged: {path} (matched {pattern})")
                break

        if path in SKIP_CONTENT:
            continue
        content = git_bytes("show", f":{path}")
        if b"\x00" in content:
            problems.append(f"binary file staged: {path}")
            continue
        text = content.decode("utf-8", "replace")
        for label, pattern in CONTENT:
            for match in re.finditer(pattern, text):
                line = text.count("\n", 0, match.start()) + 1
                problems.append(f"{path}:{line}: {label} in staged content")

    if problems:
        print("privacy check FAILED:\n", file=sys.stderr)
        for p in problems:
            print("  " + p, file=sys.stderr)
        print("\nRemove the file (git restore --staged <path>) or add it to .gitignore.", file=sys.stderr)
        return 1
    print(f"privacy: {len(staged)} staged file(s), no device-identifying material found")
    return 0


if __name__ == "__main__":
    sys.exit(main())

