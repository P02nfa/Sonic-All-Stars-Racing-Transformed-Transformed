#!/usr/bin/env python3
"""Compare statically resolved indirect branch targets with the entries seeded for lift.py."""
import csv
import json
import sys

sys.path.insert(0, "tools")
from lift import IMAGE_BASE, Program, lift_function

p = Program()
rows = list(csv.DictReader(open("analysis/indirect_branches.csv", newline="")))
seen = set()
missing = []
checked = 0

for row in rows:
    if row.get("kind") not in ("indirect_call", "indirect_jump"):
        continue
    raw = row.get("targets", "")
    if not raw:
        continue
    mode = "T" if row.get("mode") == "T32" else "A"
    for item in raw.split(";"):
        if not item or item == "...":
            continue
        try:
            target = int(item, 16)
        except ValueError:
            continue
        # CSV target addresses are ELF virtual addresses; Program entries use guest addresses.
        target_mode = "T" if (target & 1) else mode
        guest = (target & ~1) + IMAGE_BASE
        key = (guest, target_mode)
        if key in seen:
            continue
        seen.add(key)
        checked += 1
        if key not in p.entries:
            try:
                _, info = lift_function(p, guest, target_mode)
                status = "liftable" if not info["traps"] else "has_traps"
                traps = info["traps"][:5]
            except Exception as exc:
                status, traps = "lift_error", [str(exc)]
            missing.append({
                "target": f"0x{target:08x}",
                "guest": f"0x{guest:08x}",
                "mode": target_mode,
                "source_branch": row.get("addr", ""),
                "source_function": row.get("func_name", ""),
                "resolution": row.get("resolution", ""),
                "status": status,
                "traps": traps,
            })

print(json.dumps({
    "indirect_targets_checked": checked,
    "targets_missing_from_seed_entries": len(missing),
    "missing": missing,
}, indent=2))
