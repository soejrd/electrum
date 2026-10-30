# Repository guide

- Read [README.md](README.md) for project status and [FILEMAP.md](FILEMAP.md) to locate work. Preserve existing uncommitted work outside the task.
- For hardware changes, start at [hardware.md](hardware.md). For EasyEDA drawing/review, follow [schematic-plan.md](docs/hardware/schematic-plan.md) and the circuit documents it names; reconcile the BOM and pin maps when changing connections.
- Keep each decision in its owning circuit document. Indexes link to details; avoid adding parallel proposal/status documents. Archive files are historical evidence, not current specifications.
- Preserve the fixed panel and selected architecture. Clearly distinguish specified circuits, CAD checks and measured hardware results. Record actual checks; list unresolved discrepancies where they block work.
- For software work, use [software.md](software.md), the relevant subtree README and [TASKS.md](TASKS.md). Read local build/test scripts before running the checks appropriate to the change.
