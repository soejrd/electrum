# 6 — Check PCB and prepare manufacturing files

Start after: task 5 passed · [Plan/rules](../../schematic-plan.md)
Circuit sources: [BOM](../../bom.md), circuit documents for affected blocks, saved task 4/5 exports

## Starting findings

Use the saved schematic and PCB results. Do not infer electrical performance from ERC/DRC. Owner clarification, **12 November 2026**: the reported BOM corrections concern **JLCPCB part names only**; no component or package changes are intended. Perform this cleanup at the end. The owner requested a detailed findings record and **no CAD corrections** during this review. Enclosure work will happen later.

## Plan (9 November 2026)

1. **Review the existing revision without CAD corrections.** Record findings below; preserve parts, packages and routing. JLCPCB part-name cleanup is deferred to the end by the owner.
2. **Establish the review baseline:** schematic↔PCB net agreement, native DRC and clearances. Recheck affected results if the design changes later.
3. **Copper and current paths:** resolve the open width finding — confirm the 0.254 mm `PWR_IN`/`5V_MAIN` runs are sense or escape taps rather than the 3 A path — then check the remaining supply and return paths.
4. **Ground and return routing:** pour continuity, stitching and neck review, isolated MIDI sleeve and USB-shield reference.
5. **Footprint polarity and pin 1:** diodes, LEDs, connectors, ICs and the five jacks.
6. **Mechanical clearance:** Seed socket and micro-USB pigtail bend, module/cable clearance, enclosure and panel alignment. Record unavailable enclosure checks as deferred; the owner will do enclosure work later.
7. **Exports:** fabrication files, BOM, placement files and assembly drawing; inspect that all refer to the same revision.
8. **Assembly policy:** exclude the owner-installed display, nine encoders, pot, push buttons and Seed from the JLCPCB BOM/placement using [assembly policy](../../sourcing/assembly-policy.json); retain them in the full hardware BOM and mechanical checks.
9. **JLCPCB part-name cleanup, stock and eligibility** check before final parts release; do not substitute silently. Naming changes do not authorize changing parts or footprints.

## Done when

The owner's JLCPCB naming corrections are reflected in the export; checks and exports refer to one revision; no unexplained DRC/connectivity/assembly issues; files ready for owner review. Unavailable enclosure/physical checks remain explicitly deferred. Physical bring-up remains after assembly. Do not order or publish manufacturing files as part of this task.

## Detailed release review — 12 November 2026

This is a CAD review of **MD-01 / Board1 / PCB1**, UUID `5d6a947680556033`, against **Schematic1 / P1**, UUID `cf41a4c7d7486dde`. Results for PCB1_1 are not reused. No circuit, footprint, routing or drill correction was applied. Inspection scripts create automatic checkpoints; these do not establish a manufacturing release revision or a project-wide backup.

### Connectivity and native DRC

- Fresh native `check_pcb_drc` returned an empty violation list. This check preceded any pour rebuild; it establishes neither current capacity nor fresh filled-plane continuity.
- Captured schematic and PCB pad/net maps agree exactly: **743 netted pads, 166 nets, zero mismatches**. All **279 components** are on Top. The PCB overview contains **568 vias, six standalone pads and two GND pour outlines** on a **208 × 103 mm** rectangular board.
- The exports are sequential observations, not an atomic revision snapshot. No edits were made by this review between them.
- Evidence: [check summary and file hashes](evidence/06_release_checks.json), [schematic snapshot](evidence/06_Schematic1_baseline.json), [PCB snapshot](evidence/06_PCB1_baseline.json).

### Probe dimensions — confirmed discrepancy

Native pad readback, operation `mutation:9cfc56b9`, checkpoint `4xv6vua33zkbi324`:

| Feature | Actual CAD readback | Interpretation |
| --- | --- | --- |
| 18 SMD probe fixtures | Round copper, 39.4 mil = **1.00076 mm**, no hole | Confirms the owner's nominal 1 mm size despite the `Test-Point-0.5mm` footprint name |
| `5V_M` | Round copper, 55.1 mil = **1.39954 mm**; ROUND hole diameter API value 2.756; exported drill **0.70002 mm** | Differs from the nominal 0.5 mm drill in `TESTPOINT-TH_BD1.8-D0.5_PD-1` and from the earlier blanket 1 mm probe claim |
| Six standalone GND pads | Present in the PCB overview | Their dimensions have not been separately verified |

The initial review incorrectly converted the API hole value as ordinary mil, producing a false 0.07 mm finding. After reconnect, the fabrication drill file independently identifies `5V_M` at placement coordinate **X-96.667 Y-29.618**, tool **T08C0.70002**. Thus the actual exported drill is **0.70002 mm**, differing from the footprint name's 0.5 mm. No correction was applied. Native readback was unchanged (`mutation:47a3995d`); fabrication evidence supersedes the earlier unit interpretation. Evidence: [review fabrication ZIP](evidence/06_PCB1_REVIEW_ONLY.zip), `Drill_PTH_Through.DRL`; [raw placement](evidence/06_PCB1_placement_raw.tsv).

### Power copper — width finding remains open

Native geometry was captured in operation `mutation:d9dc1ca9`, checkpoint `jldjc3prmhecbtey`. Lengths below are sums by width, **not source-to-load path lengths**:

| Net | Width → summed track length |
| --- | --- |
| `VBUS_PORT` | 0.254 mm → 2.43 mm; 0.762 mm → 4.08 mm; 1.0 mm → 32.51 mm |
| `PWR_IN` | 0.254 mm → 52.38 mm; 0.762 mm → 69.87 mm; 1.0 mm → 28.33 mm; 2.0 mm → 53.57 mm |
| `5V_MAIN` | 0.254 mm → 36.34 mm; 0.5 mm → 12.02 mm; 0.72 mm → 514.76 mm; 2.0 mm → 26.21 mm |

- The two 0.254 mm `VBUS_PORT` segments form a **2.43 mm branch from J1 A4B9 to probe VBUS**. That identifies the narrow branch as a probe connection, rather than proving the entire incoming power path adequate.
- At **U2 IN pin 5**, the readback shows two 0.254 mm tracks terminating at the pad, toward the C54/R30 side and the R34 side. At **U2 OUT pin 6**, the terminating tracks are also 0.254 mm. These cannot yet be dismissed as sense-only taps: U2 carries the protected load. The focused top-layer preview shows narrow connections around the IC. A complete pad/via/copper-path review and current/drop calculation are still required before accepting these escapes.
- The SW29 contacts have local **1.0 mm bottom-layer** tracks. J2 pin 1 has a local **0.72 mm top-layer** feed. Neither local width establishes full-path capacity.
- No temperature-rise, voltage-drop or 3 A rating has been verified. No track was widened.

Evidence: [power geometry](evidence/06_PCB1_power_geometry.json), [U2 top-layer preview](evidence/06_PCB1_U2_top.png). The owning circuit remains [power connections](../../power-connections.md); these observations are release findings, not revised electrical specifications.

### Ground, isolated interfaces and polarity

The PCB pad map preserves **CN4 pad 5 = MIDI_IN_SLEEVE_ISO**, CN4 pad 4 = MIDI_IN_CATHODE and pad 2 = MIDI_IN_RING. J1 shield tabs remain on `USB_SHIELD`. Net agreement and clean DRC do not establish an adequate return corridor or physical jack-contact identity.

Two GND pour outlines are present, one per copper layer. A fresh rebuild and filled-copper review were planned but **not executed**: EasyEDA disconnected before the explicit checkpoint/refill step. The prepared [guarded refill/check script](evidence/06_PCB1_refill_check.js) is unexecuted evidence of the intended next check, not a pass. Stitching, narrow necks, return continuity under USB, and separation of noisy supply returns from audio remain unverified on this board revision.

Diode/LED/capacitor polarity, IC pin-1 orientation and physical connector contact mapping still require their release checks. Previous PCB1_1 USB routing observations in io.md do not establish PCB1 return continuity. The accepted two-layer USB impedance exception remains in effect; no signal-integrity or hardware measurement is claimed here.

### Mechanical review boundary

The repository search located an old board-only STEP (`hardware/PCB/3D_PCB1_2026-11-02.step`), but no enclosure/panel model or dimensioned drawing establishing current fit. The owner confirmed enclosure work will happen later. Record enclosure alignment/clearance as **deferred**, not passed. Seed socket insertion height, module underside clearance, micro-USB plug/bend/strain relief, OLED standoffs, C73 height and physical PJ-320A continuity remain unverified; no confirmation of those physical checks was received.

### BOM and assembly preparation

The fresh Schematic1 BOM was exported in operation `mutation:3d90d6ce`, checkpoint `bu1kjy15lqkz5n1k`. EasyEDA returned UTF-16 tab-separated text despite the CSV export option. The [unaltered raw export](evidence/06_Schematic1_full_bom_raw.tsv) contains **278 instances in 59 groups**; the PCB has 279 components, with **R27** absent from the export, consistent with its documented DNP status.

Applying the existing [assembly policy](../../sourcing/assembly-policy.json), while separately removing non-populated probe fixtures, yields:

| Population | Instances | Artifact |
| --- | ---: | --- |
| JLCPCB draft | **205** in **49 groups** | [Draft assembly BOM](evidence/06_JLCPCB_bom_DRAFT.csv) |
| Owner-installed | **54** | [Owner population](evidence/06_owner_population.csv) |
| Test fixtures, no fitted part | **19** | [Probe fixtures](evidence/06_probe_fixtures.csv) |

The owner population includes five jacks, nine encoders, OLED, pot, Seed, 36 tactile switches and SW29. The older `jlc-assembly.md` total of 53 owner-installed instances is stale; this captured revision totals 54. The raw complete export is preserved and no part substitution was made. Every draft JLCPCB row has a Supplier Part value, but exact catalogue identity, current stock and service eligibility have **not** been revalidated. JLCPCB names remain as exported, pending the owner's requested final cleanup.

**The assembly BOM is a draft, not an order-ready package.** Initial review stopped before these exports. After reconnect, review fabrication ZIP and raw placement were exported from PCB1 without CAD corrections (operations `mutation:3ffcbc82`, `mutation:5957db77`; checkpoints `1nzra30whopzgm7h`, `t8nq6o3qgfz50ofa`). Placement contains all 279 references; the ZIP includes top/bottom copper, masks, top paste, silkscreens, outline, top assembly and plated/non-plated drill files. These are review artifacts; full layer/rotation/filled-copper inspection remains open.

### Interruption and continuation

EasyEDA disconnected on `save_checkpoint_for_current_page` (`06 PCB1 release review 12Nov before refill`); no successful checkpoint ID was returned and the call was not replayed. Diagnostic attempt 1, `list_operations`, showed all preceding scripts terminal; attempt 2, `list_easyeda_instances`, returned no connected instances. The owner then confirmed EasyEDA had crashed and would restart it. No refill, restore, relaunch, CAD correction or follow-on editor script was issued after disconnect.

After the owner reconnects, re-establish instance/document identity and inspect saved state before continuing. Preserve the owner's no-correction instruction. Remaining review: fabrication drill confirmation, full power/return paths, polarity and pin 1, fresh-fill inspection, export correspondence/assembly rotation, and final JLCPCB naming/stock checks. Enclosure fit remains deferred to the owner.

### Continuation after restart

Reconnected to MD-01 / Board1 / PCB1. Native DRC again returned no violations. Review exports: [fabrication ZIP](evidence/06_PCB1_REVIEW_ONLY.zip), [raw placement](evidence/06_PCB1_placement_raw.tsv), [filtered JLCPCB placement](evidence/06_JLCPCB_placement_DRAFT.csv), [bottom copper preview](evidence/06_PCB1_bottom.png). The ZIP includes top assembly Gerber, copper, masks, paste, outline and drill files. These remain review artifacts.

Raw placement contains all 279 references; the filtered draft contains exactly the 205 assembly-BOM references with none missing. Export-origin offsets are approximately -112.522 mm X / -51.308 mm Y relative to the overview. Rotation/vision conventions and detailed fabrication-layer inspection remain unverified. Bottom ground coverage is broad but interrupted by routed slots, especially around the left electronics region; fill freshness and USB return continuity are not passed. No CAD corrections or refill were made.

Fabrication drill confirms `5V_M` at X-96.667 Y-29.618, tool T08C0.70002: **0.70002 mm**, superseding the erroneous initial 0.07 mm API conversion. Release remains provisional pending power/return, polarity/orientation, physical checks and final JLCPCB names/stock.

### Further checks and release blockers — 12 November 2026

**Electrical blocker: LED ground is isolated.** The saved schematic names LED1–LED26 pin 2 `GND`, but connects every one to **`$1N159`**, not board `GND`. The live `inspect_net` independently confirms this net contains exactly the 26 LED pin-2 pads, 425.1444 mm of 0.254 mm track and six vias, with no pour. No other component pad belongs to it. C1–C26 ground pads instead belong to `GND`. Therefore the captured design has no intended LED-ground connection to board ground; clean DRC only confirms connectivity within the erroneous net. This disagrees with leds.md's common-ground requirement. Correct the schematic and propagate/review the PCB connection before release; no correction was applied under the owner's findings-only instruction.

**Power escape finding confirmed, current rating still unproven.** Native touching-object inspection (`mutation:ab5e6164`, checkpoint `qqy1g8lkeik84jbn`) returns only 10 mil / 0.254 mm lines at U2 IN pin 5 and OUT pin 6, no directly touching fill or via. These are load-current connections, not merely sense taps. Width alone does not prove overheating or establish a safe current; the complete branch geometry, copper thickness, load allocation, voltage drop and thermal allowance need assessment. The isolated LED return itself also uses 0.254 mm tracks and requires review when its ground connection is resolved.

**Assembly-service constraint confirmed.** The official [C52917434 WS2812B-2020-V6 page](https://jlcpcb.com/partdetail/C52917434), checked 12 November, identifies the selected LEDs as **Standard Only**, high assembly difficulty, MSL 5. Economic PCBA cannot be assumed for the present BOM. No substitution is proposed. The official [U2 listing](https://jlcpcb.com/partdetail/TexasInstruments-TPS259470ARPWR/C3662799) identifies Economic and Standard eligibility. Exact available quantity was not exposed in the checked pages; final stock and service eligibility for all 49 BOM groups still require a current quote/catalogue check. Two attempts for U4 (direct page and exact-code search) did not establish a current JLCPCB stock figure.

**Ground-fill evidence:** native readback reports two poured objects with 138 and 374 fill primitives. These are not island counts and do not prove freshness, continuity or useful return width. Rebuilding was not performed under the no-CAD-change instruction. USB reference continuity and the repaired LED return need a fresh-fill check after any authorized correction.

**Placement rotation correspondence:** all 279 native component rotations were captured and compared modulo 360 degrees with the raw placement export; 0 differ by more than 0.01 degrees. This verifies export correspondence only. Manufacturer pin-1/polarity and JLCPCB camera/library zero-angle conventions still need visual verification; matching CAD/export angles cannot establish correct assembly orientation. Evidence: [critical pads/fill counts](evidence/06_PCB1_critical_pad_readback.json), [native placement](evidence/06_PCB1_placement_native.json).

**Needed to finish:** resolve the LED common-ground error; assess/correct load-current copper as required; then refresh connectivity/DRC/fills and regenerate the affected release files. Finish component polarity/pin-1 and assembly-preview review, final JLCPCB name/stock checks and service selection. Physical jack continuity, Seed/socket/pigtail fit remain physical checks. Enclosure checks remain deferred as requested. No CAD corrections were made.

### Owner corrections reported; verification interrupted

The owner reports completing the LED ground/return corrections and widening the power tracks. Target identity was confirmed as Board1/PCB1. The subsequent read-only inspection disconnected during checkpoint/execution (`mutation:a780b04b`), returned no measurements or checkpoint ID, and was not replayed. Operation status reports failed; the following native DRC could not connect. These owner corrections are **reported, not yet CAD-verified**. Earlier exports and measurements predate them and must not be used to release the corrected board. No agent CAD corrections were made.

### Verification of owner fixes — current state

Board1/PCB1 reconnected as instance `9670a712-f688-4505-b001-22f0a39b9b71`. **Verified:** all 26 LED pin-2 pads now belong to GND; fresh schematic and PCB agree exactly on 743 netted pads / 165 nets, zero mismatches; native DRC returned no violations. Evidence: [updated PCB](evidence/06_PCB1_after_owner_fixes.json), [updated schematic](evidence/06_Schematic1_after_owner_fixes.json).

U2 local readback completed (`mutation:7d5f6286`, checkpoint `bdmjiicbpzl9jjvq`) and showed 0.254 mm pad connections. **Owner confirms these widen immediately into 2 mm tracks.** Narrow pad connections alone do not invalidate this arrangement; do not treat the earlier width finding as proof that the widened trunk is still wrong. Full path/thermal verification was not completed. A subsequent read-only geometry inspection (`mutation:07b3c36d`) disconnected; operation status reports failed. The owner confirmed another crash and immediate 2 mm widening. Stop editor calls; no automatic replay or recovery. No agent CAD changes were made. Earlier manufacturing exports predate the owner fixes.

### Offline datasheet/polarity review and factory jack assembly

Scope: saved **Board1/PCB1** snapshots, manufacturing ZIP and placement export only. **No EasyEDA/MCP/editor connection was used.** The owner confirms physical fit is good. Saved manufacturing outputs still predate the last copper fixes, so this review does not approve final Gerbers or assembly placement.

| Item | Offline finding | Status / limitation |
| --- | --- | --- |
| U1 SN74AHCT1G125 DBV | Pins 1 OE/GND, 2 A/MCU_LED, 3 GND, 4 Y/series-data node, 5 VCC/5V_MAIN agree with TI pin table and top view | Pin-function mapping checked; machine orientation not approved |
| U2 TPS259470A RPW | IN5=PWR_IN, OUT6=5V_MAIN, GND8, EN1, OVLO2, FLT4, dVdt7, ILM9 agree with TI | Pin-function mapping checked; saved pad geometry has the distinct long IN/OUT lands and pin-1 corner pattern |
| U4 TLV70433 DBV | GND1, IN2=PWR_IN, OUT3=3V3_PANEL; 4/5 NC agree with TI | Pin-function mapping checked; physical instance pad/marker not sufficiently captured for final orientation approval |
| U6 TUSB320LA RWB | CC1/2, PORT3, VBUS_DET4, ADDR5, INT6, SDA7, SCL8, ID9, GND10, EN_N11, VDD12 match TI top-view/pin table | Pin-function mapping checked |
| U7 PAM8908 | INL-/+1/2, INR+/-3/4, OUTR5, G0/1=6/7, HPVSS8, CAP-9, PGND10, CAP+11, HPVDD12, EN13, PVDD14, SGND15, OUTL16 match manufacturer PDF | Pin-function mapping checked from primary PDF; downloaded copy failed, online PDF read succeeded. Exposed pad is exported as grounded pad17; solder/assembly orientation remains open |
| Q1 AO3400A | Gate1=MIDI_TX_GATE, source2=GND, drain3=MIDI_OUT_DRAIN agree with AOS top-view pinout | Pin-function mapping checked |
| U3 / U8 | Retain A2's earlier manufacturer pin-table review; U3 current export and pin-map CSV are available; U8 export is 1 anode,2 cathode,3 NC,4 output,5 GND,6 VCC | No new complete package-marker approval claimed; Everlight primary URL timed out |
| D1–D44 | All 44 export cathodes pin1 connect to MATRIX_ROW1–5; anodes pin2 connect to the switch-side nodes | Automated electrical polarity check matches the previously verified C81598 mapping; physical cathode-band/feeder orientation still open |
| D52 MIDI protection | K1=MIDI_IN_ANODE; A2=MIDI_IN_CATHODE | Correct antiparallel electrical connection relative to U8 input LED; physical orientation not approved |
| D46 | Cathode1=VBUS_PORT, anode2=GND | Correct specified unidirectional TVS electrical polarity; exact JSMSEMI band/assembly orientation not newly proven |
| D47/48, D49, D51/54–57 | Exported pin functions agree with circuit documents | Exact selected-maker package orientation remains open; do not substitute TI/ST/Nexperia drawings for the TECH PUBLIC/HXY selected devices |
| LED1–26 | VDD4=5V_MAIN; GND2=GND in corrected snapshot; DIN3/DOUT1 chain retained | Electrical allocation checked against existing reviewed baseline; exact V6 physical marker/feeder rotation remains open |
| D50 KT-0603R | Export assigns pad1 anode=POWER_RED_A and pad2 cathode=GND | Exact manufacturer polarity mark versus the generic LED0603_RED footprint remains unverified; do not infer polarity from pad numbers alone |
| C73 | Pad1=5V_MAIN, pad2=GND | Electrical positive/negative allocation consistent with intended electrolytic; exact selected-part negative stripe versus assembly drawing not signed off |
| Other capacitors/resistors | Selected ceramic MLCCs and ordinary resistors are non-polar | No polarity requirement; values/ratings are separate checks |

Primary pinout references: [U1 TI](https://www.ti.com/lit/ds/symlink/sn74ahct1g125.pdf), [U2 TI](https://www.ti.com/lit/ds/symlink/tps25947.pdf), [U4 TI](https://www.ti.com/lit/ds/symlink/tlv704.pdf), [U6 TI](https://www.ti.com/lit/ds/symlink/tusb320lai.pdf), [U7 Diodes](https://www.diodes.com/datasheet/download/PAM8908.pdf), [Q1 AOS](https://www.aosmd.com/res/data_sheets/AO3400A.pdf). Downloaded primary PDFs and rendered pin pages are in this task's evidence folder. [Machine-readable matrix check](evidence/06_offline_polarity_checks.json). Pin-function agreement is distinct from a complete footprint/feeder orientation pass.

#### PJ-320A: factory installation requested; revision/contact gate still open

The owner requests all five jacks **factory-soldered**, superseding owner installation. Exact [JLCPCB C2884926 / XKB PJ-320A](https://jlcpcb.com/partdetail/XKBConnection-PJ320A/C2884926) lists **Wave Soldering; Economic and Standard**. Keep that exact XKB code, not generic `PJ-320A` or C9900002947. The build still needs Standard because of the selected LEDs. A catalogue listing establishes assembly capability, not available quote quantity or acceptance of this layout.

Two manufacturer drawing versions were compared visually:

- [Older XKB A0 drawing](evidence/06_PJ320A_XKB_A0.pdf), obtained from [manufacturer-authored distributor mirror](https://uploadcdn.oneyac.com/attachments/files/brand_pdf/xkbconnectivity/PJ-320A.pdf): terminals **2/3/4/5**, 4.8 mm transverse spacing, 3.0/4.0 mm inline spacing, 7.0 mm locating-peg spacing, 1.2 mm locating holes, nominal 13.2 mm overall length.
- [Repository XKB A1 drawing](../../../../reference/XKB_PJ-320A_datasheet_C2884926.pdf), dated **2025-03-03**, explicitly notes changes to product dimensions/appearance: circuit numbers **1/2/4/3**, transverse spacing **4.6 mm**, locating holes **1.4 mm**, body width **6.2 mm**, overall length **14.4 mm** (11.4 + 3.2). [Rendered A1](evidence/06_PJ320A_datasheet.png), [rendered A0](evidence/06_PJ320A_A0_drawing.png).

The saved **Board1 CN4** pad positions measure **4.8006 mm** transverse, **2.99974 / 4.0005 mm** inline. Thus it follows **A0 geometry**, not an independently verified A1-compatible footprint. This is evidence of a revision discrepancy, not proof that A1 cannot physically fit; tolerances, slot dimensions and locating holes must be checked against the actual supplied revision.

The circuit sketches do not textually identify tip/ring/sleeve or explicitly establish the project's claim that pad3 is an unused switch. Geometry correspondence alone does not prove those contact functions. Existing audio.md's confident cross-version contact remapping is therefore **provisional**, not a completed datasheet verification. Do not order assembled boards relying solely on it.

**Before ordering PCBA, obtain supplier confirmation** for the actual **C2884926** supplied: (1) drawing revision and mounting-hole/slot compatibility with this footprint; (2) for the A0-numbered footprint, pad4=tip, pad2=ring, pad5=sleeve, pad3=unused switch/contact. If the answer differs, fix the mapping/footprint and regenerate the release files. A physical sample is one route, but a supplier-confirmed contact map and dimensional drawing can resolve the question without one. No supplier message has been sent.

Assembly policy and draft filters now include **CN1–CN5**: **210 JLCPCB instances in 50 groups**, **49 owner-installed**, **19 probe fixtures**. Draft placement contains the same 210 assembly references. These drafts retain existing exported coordinates and cannot replace regenerated final files after the copper fixes. Jack assembly inclusion is not jack electrical/footprint approval.

Supplier enquiry prepared (not sent): [message and drawing bundle](evidence/06_JLCPCB_jack_confirmation.zip). Includes ready-to-send text, a visually checked one-page top-side footprint drawing, exact drill coordinates, and unaltered XKB A0/A1 manufacturer PDFs. Footprint reconstructed from saved Board1 evidence only; no EasyEDA access and no CAD edits. Contact mapping is explicitly unconfirmed.

## Result

Status: PROVISIONAL — 20 November 2026; owner selected XKB PJ-3200 / C2689690 for all five jacks, factory-soldered. This supersedes the historical PJ-320A supplier-mapping gate above.

Changed: documentation, assembly policy and pin tables specify pad 4 tip, 2 ring, 3 sleeve; no switch contact/pad 5. Manufacturer drawing saved in reference/. No CAD edits or new CAD/export checks; owner will replace schematic/PCB jacks.

Retained baseline: 19 November owner confirmations for ground pours/returns, assembly orientation, final assembly contents, programming access and final-file consistency, plus power-trace/via review, remain valid for unchanged work.

Open before ordering: complete jack replacement, verify new footprint/plug fit and changed pad nets including CN4 sleeve isolation, recheck affected orientation/routing/pours/DRC, exact assembly part/quote and regenerated exports. Firmware/bench validation follows assembly; enclosure remains deferred. [Audio](../../audio.md#jacks) and [I/O](../../io.md#trs-midi-circuit) own wiring requirements.
