# ADR-002: Brick connector: HCTL 2x13 2.54 mm, header left, socket right

| Status | Date |
| --- | --- |
| Accepted | 16 Dec 2026 |

## Context

Line-level audio, 12 V and a 5 V bus cross every brick joint. The first plan had a 2x10 header on the right wall,
which left bare +12 V pins at the open end of a stack, and mating depended only on printed walls.

## Options considered

| Option | Verdict |
| --- | --- |
| **2x13 2.54 mm right-angle header / socket, genders swapped (socket right, header left)** | same parts and cost, hand-solderable; the open end is a touch-safe socket |
| Shrouded box header + IDC | rejected: right-angle box headers only mate with a cable |
| USB-C plug / receptacle as board-to-board | maybe v2: 10,000 cycles, but fine-pitch Extended SMD, scarce plugs, users could plug real USB into 12 V |
| Magnetic pogo connectors | only if the bus shrinks: 8 positions max off the shelf, 1-3 USD per pair |
| PCB card edge | rejected: gold fingers about +20 USD per order |

## Decision

HCTL PZ254-2-13-W-8.5 header (C2894993) on the LEFT edge, PM254-2-13-W-8.5 socket (C2897433) on the RIGHT edge.
Two printed pegs 1.8 mm longer than the pins centre the brick before any pin touches. Gold-plated contacts where
offered. No hot-plugging.

## Consequences

- Electrically fine for audio: about 20 mOhm per contact, crosstalk from CLK_COUNT about 0.5 mV
  ([analyses](../verification/analyses.md#1-brick-connector-electrical)).
- Risks are mechanical: alignment (OI-2), mating life (30-100 cycles for cheap contacts), socket stock (OI-8, second
  source OI-11).
- Suggested and not yet decided: a PTC fuse on VIN in the control brick against a mis-mate (OI-27).

## Records

`attachments/connector-research_2026-12-16.md`
