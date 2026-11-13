# Repository guide

- Read [README.md](README.md) for project status and [FILEMAP.md](FILEMAP.md) to locate work. Preserve existing uncommitted work outside the task.
- For hardware changes, start at [hardware.md](hardware.md). For EasyEDA drawing/review, follow [schematic-plan.md](docs/hardware/schematic-plan.md) and the circuit documents it names; reconcile the BOM and pin maps when changing connections.
- Before EasyEDA Copilot/MCP/CLI work, read [agent operating rules](docs/easyeda.md#agent-operating-rules). Serialize editor commands; a timeout/disconnect has an unknown outcome, so never replay it automatically.
- Schematic tasks stay on the existing single sheet; keep PCB/panel inspection and footprint/mechanical work for a separately requested PCB task. Execute only the requested block-level task; update its short Result section instead of adding findings files.
- If something is unclear, make at most two targeted attempts to resolve it from project evidence, documentation or tools. If still unresolved, ask the user a concise question stating what you tried and what is needed. Stop dependent work; continue only independent work. Do not guess or keep retrying.
- Keep each decision in its owning circuit document. Indexes link to details; avoid adding parallel proposal/status documents. Archive files are historical evidence, not current specifications.
- Preserve the fixed panel and selected architecture. Clearly distinguish specified circuits, CAD checks and measured hardware results. Record actual checks; list unresolved discrepancies where they block work.
- For firmware work, use [firmware/README.md](firmware/README.md), [requirements](firmware/requirements.md), the relevant subtree README and [TASKS.md](TASKS.md). Read local build/test scripts before running the checks appropriate to the change.
