# 6 — Check PCB and prepare manufacturing files

Start after: task 5 passed · [Plan/rules](../../schematic-plan.md)
Circuit sources: [BOM](../../bom.md), circuit documents for affected blocks, saved task 4/5 exports

## Starting findings

Use the saved schematic and PCB results. Do not infer electrical performance from ERC/DRC.

## Do

Check schematic/PCB net agreement, DRC, clearances, copper/current paths, ground/return routing, footprint polarity and pin 1, module/cable clearance, enclosure/panel alignment, assembly and 3D view. Resolve each finding. Export fabrication files, BOM, placement files and assembly drawing; inspect their correspondence. Exclude the owner-installed display, nine encoders, pot, push buttons and Seed from JLCPCB BOM/placement using [assembly policy](../../sourcing/assembly-policy.json); retain them in the full hardware BOM and mechanical checks. Check assembly eligibility/stock before final parts release; do not substitute silently.

## Done when

Checks and exports refer to one revision; no unexplained DRC/connectivity/assembly issues; files ready for owner review. Physical bring-up remains after assembly. Do not order or publish manufacturing files as part of this task.

## Result

Status: NOT STARTED
Checkpoint: —
Changed: —
Checked: —
Open: —
