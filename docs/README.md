# Documentation

How the external-FX documents are organised, and the rules for changing them.

## Map

| Question | Document |
| --- | --- |
| What is it for, for whom, within which limits? | [product-requirements.md](product-requirements.md) |
| What exactly must it do (testable)? | [requirements.md](requirements.md) |
| How do the boards share the work? | [system-architecture.md](system-architecture.md) |
| **How do the boards connect? (the contract)** | [interfaces/](interfaces/): [ICD-1 brick connector](interfaces/ICD-1-brick-connector.md), [ICD-2 brick mechanics](interfaces/ICD-2-brick-mechanics.md), [ICD-3 DSP brick I2C](interfaces/ICD-3-dsp-brick-i2c.md), [ICD-4 mixer](interfaces/ICD-4-mixer.md) |
| How is each board built? | [design/](design/): [control brick](design/control-brick.md) and [its firmware](design/control-firmware.md), [DSP brick](design/dsp-brick.md), [echo / delay bricks](design/pt2399-bricks.md), [end cap](design/end-cap.md) |
| Why was it decided this way? | [decisions/](decisions/README.md) (ADRs) |
| How do we know it works? | [verification/analyses.md](verification/analyses.md), [verification/test-plan.md](verification/test-plan.md) |
| How is it ordered and what does it cost? | [manufacturing.md](manufacturing.md) |
| What is still open? | [open-items.md](open-items.md) |
| What changed, when? | [CHANGELOG.md](CHANGELOG.md) |
| Terms | [glossary.md](glossary.md) |
| Datasheets and saved pages | `reference/` (not in git) |

`stack-interface.md` is the old single contract, kept as a map from its section numbers to the new files.

## Rules

1. **One fact, one place.** Interface facts live in `interfaces/`, board internals in `design/`, reasons in
   `decisions/`, numbers that support a requirement in `verification/`. Other documents link; they do not copy.
2. **The schematic is the master** for designators and component values. A design document explains them; if the
   two disagree, that is a bug: fix one of them and note it in the changelog.
3. **Change order:** interface (ICD) first, then the requirements and the board designs, then the schematics and
   layouts. Log each change in the changelog.
4. **Documents state the current design only.** No "was ... changed on ..." in the text: history goes to the
   changelog and git, alternatives and reasons to an ADR.
5. **Requirements** are one testable "shall" sentence each, with an ID (never reused), a verification method and a
   status (Agreed, Proposed, Met by analysis, Verified). Numbers that are a guess are marked *Proposed*.
6. **Decisions** get an ADR when there were real alternatives. An accepted ADR is not edited; a new ADR supersedes
   it.
7. **Open items** list only what is open, with what they block (layout, order, bring-up). Closing one means
   recording its outcome in the right document and deleting it from the list.
8. **Header** on every document: ID or name, revision, status (Draft, Proposed, Agreed, Released), date.
   *Released* = frozen for a board order; tag the repository then (`control-revA`).
9. **Units and coordinates:** mm, PCB coordinates from the front-left corner (ICD-2). Prices with their date and
   source. Paths with forward slashes, relative to the repository.
