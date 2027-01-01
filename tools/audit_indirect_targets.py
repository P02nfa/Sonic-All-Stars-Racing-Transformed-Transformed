#!/usr/bin/env python3
"""Audit statically resolved indirect targets and the known runtime crash callback."""
import csv
import json
import sys

sys.path.insert(0, "tools")
from lift import IMAGE_BASE, Program, lift_function

p = Program()
rows = list(csv.DictReader(open("analysis/indirect_branches.csv", newline="")))
seen = set()
checked = []
out_of_text = []
invalid_values = []

def check_target(elf_target, mode, source):
    guest = (elf_target & ~1) + IMAGE_BASE
    key = (guest, mode)
    if key in seen:
        return
    seen.add(key)
    if not p.valid(guest, mode):
        out_of_text.append({
            "elf_target": f"0x{elf_target & 0xffffffff:08x}",
            "guest": f"0x{guest:08x}",
            "mode": mode,
            "source": source,
            "status": "outside_text_or_bad_alignment",
        })
        return
    seeded = key in p.entries
    try:
        _, info = lift_function(p, guest, mode)
        status = "liftable" if not info["traps"] else "has_traps"
        traps = info["traps"][:8]
    except Exception as exc:
        status, traps = "lift_error", [str(exc)]
    checked.append({
        "elf_target": f"0x{elf_target & 0xffffffff:08x}",
        "guest": f"0x{guest:08x}",
        "mode": mode,
        "source": source,
        "already_seeded": seeded,
        "status": status,
        "traps": traps,
    })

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
            invalid_values.append({"value": item, "source_branch": row.get("addr", "")})
            continue
        if target < 0 or target > 0xffffffff:
            invalid_values.append({"value": item, "source_branch": row.get("addr", "")})
            continue
        target_mode = "T" if (target & 1) else mode
        check_target(target, target_mode, {
            "branch": row.get("addr", ""),
            "function": row.get("func_name", ""),
            "resolution": row.get("resolution", ""),
        })

# The guest-fatal report proves this runtime callback target was invoked.
# Convert it back to the ELF vaddr expected by Program's analysis inputs.
crash_guest = 0x007b949c
crash_elf = crash_guest - IMAGE_BASE
check_target(crash_elf, "A", {
    "kind": "observed_runtime_callback",
    "crash_guest_address": f"0x{crash_guest:08x}",
})

print(json.dumps({
    "static_indirect_targets_checked": len(checked),
    "static_or_observed_targets_not_seeded": sum(not x["already_seeded"] for x in checked),
    "targets": checked,
    "out_of_text_or_bad_alignment": out_of_text,
    "invalid_target_values": invalid_values,
    "unresolved_indirect_branches": sum(
        1 for r in rows
        if r.get("kind") in ("indirect_call", "indirect_jump") and r.get("unresolved") == "1"
    ),
}, indent=2))

# Re-run audit after correcting the World Tour disassembly address.

# Trigger audit with corrected ELF disassembly address (0x003e3e84).

# Trigger run after shell block correction.
