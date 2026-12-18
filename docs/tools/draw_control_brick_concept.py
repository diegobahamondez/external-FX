"""Draws docs/control-brick-layout-concept.png: a placement concept for the control brick PCB (95 x 95).

PCB coordinates of docs/stack-interface.md section 1a: mm, origin at the PCB's front-left corner, x to the right,
y towards the rear. Both views are seen from above; the bottom-side view is an x-ray (same coordinates).
CONCEPT for agreement, not the KiCad board.
"""
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Circle, FancyBboxPatch, Rectangle

OUT = Path(__file__).resolve().parents[1] / "control-brick-layout-concept.png"
PCB = 95.0

# --- fixed by section 1a (brick standard) --------------------------------------------------------------------------
MOUNT_HOLES = [(4, 4), (91, 4), (4, 91), (91, 91)]     # M3, 7 mm keep-out, one per corner (ICD-2 1.2)
SOCKET = (83.0, 8.53, 14.2, 33.4)                      # J2 body incl. 2.2 mm overhang into the wall, keep right 12 mm clear
PEG_BOSSES = (88.0, 55.0, 7.0, 35.0)                   # under the PCB, right wall
TAP, SYNC_SW, AUTO_SW = (16, 15), (32, 15), (46, 15)  # one row under the display
LEDS = {"POWER": (6, 25), "BEAT": (16, 25), "SYNC": (32, 25), "AUTO": (46, 25)}   # each above its button
DISPLAY_MODULE = (14.5, 48.0, 63.2, 36.2)              # HS20S010B module PCB: left x, front y, width, depth (ICD-2 5)
DISPLAY_VISIBLE = (22.54, 50.5, 40.86, 30.6)           # its visible area: left x, front y, width, depth
DISPLAY_HEADER_X, DISPLAY_PIN1_Y = 16.5, 54.67          # J8 1 x 10 at 2.54 mm, pin 1 at the front
DISPLAY_STANDOFFS = [(17.5, 51.0), (74.7, 51.0), (17.5, 81.2), (74.7, 81.2)]   # H4-H7, M2.5 x 7 mm
TEMPO = (70, 20)                                       # encoder EC11E with push, front-right (ICD-2 1.2)

# --- proposed here ---------------------------------------------------------------------------------------------------
RCA_X = [35, 49, 64, 78]                               # FX IN L, FX IN R, FX OUT L, FX OUT R (pairs 14 apart, 15 between)
RCA_NAMES = ["IN L", "IN R", "OUT L", "OUT R"]
RCA_COLOURS = ["#f2f2f2", "#d9534f", "#f2f2f2", "#d9534f"]
RCA_LEG_Y = 92.5                                       # leg row 2.5 mm inside the rear edge (pad + edge clearance)
NANO = None                                            # no Nano since 17 Dec 2026 (RP2350B on the board)
DC_JACK = (-2.0, 30.5, 16.0, 9.0)                      # under the PCB, LEFT wall, barrel through the wall (centre y = 35)

TOP_BLOCKS = [
    # x, y, w, h, label, colour
    (3, 33, 23, 16, "POWER\nD1 SS14, U1 L78M05 (tab copper),\nU2 AMS1117-3.3, caps", "#f0ad4e"),
    (3, 51, 20, 38, "", "#9fd5a3"),
    (26, 50, 50, 34, "", "#8ecae6"),
    (60, 30, 22, 16, "BUS\nSEL/SYNC 1k, I2C 4.7k,\nCLK 10k, ladder\nR14/R15, C7/C8, R16", "#cdb4db"),
]


def setup(ax, title):
    ax.set_title(title, fontsize=10)
    ax.add_patch(Rectangle((0, 0), PCB, PCB, fill=True, fc="#e8f3e8", ec="#2e6b2e", lw=1.5))
    ax.add_patch(Rectangle((-2.5, -2.5), PCB + 5, PCB + 5, fill=False, ec="#666", ls="--", lw=0.8))
    for x, y in MOUNT_HOLES:
        ax.add_patch(Circle((x, y), 3.5, fill=False, ec="#444", ls=":"))
        ax.add_patch(Circle((x, y), 1.6, fill=False, ec="#000"))
    ax.set_xlim(-12, 112)
    ax.set_ylim(-12, 110)
    ax.set_aspect("equal")
    ax.grid(True, lw=0.3, alpha=0.5)
    ax.text(PCB / 2, -8, "FRONT (user)", ha="center", fontsize=8)
    ax.text(PCB / 2, 104.5, "REAR wall (towards the mixer)", ha="center", fontsize=8)
    ax.text(-9, PCB / 2, "LEFT wall\n(free: no brick\nconnector)", ha="center", va="center", fontsize=7, rotation=90)
    ax.text(104, PCB / 2 + 25, "RIGHT wall:\nsocket J2 to\nthe first brick", ha="center", fontsize=7)


def top_view(ax):
    setup(ax, "TOP side (panel side): parts 8.5 mm max")
    for x, y, w, h, label, colour in TOP_BLOCKS:
        ax.add_patch(FancyBboxPatch((x, y), w, h, boxstyle="round,pad=0.3", fc=colour, ec="#555", alpha=0.75))
        ax.text(x + w / 2, y + h / 2, label, ha="center", va="center", fontsize=6)
    # display module HS20S010B on 7 mm standoffs (ADR-014): parts under it 6 mm max
    mx, my, mw, mh = DISPLAY_MODULE
    ax.add_patch(Rectangle((mx, my), mw, mh, fc="#1f6f8b", ec="k", alpha=0.25, zorder=4))
    vx, vy, vw, vh = DISPLAY_VISIBLE
    ax.add_patch(Rectangle((vx, vy), vw, vh, fc="#7b2d26", ec="k", alpha=0.35, zorder=4))
    ax.text(vx + vw / 2, vy + vh / 2, "display module HS20S010B on 7 mm standoffs\nvisible area centre (43, 65.8)\n"
            "under it: AUDIO ES8388, 2 x NE5532,\nMCP6002 (SMD < 2 mm); parts 6 mm max",
            color="k", ha="center", va="center", fontsize=6, zorder=6)
    for n in range(10):
        ax.add_patch(Circle((DISPLAY_HEADER_X, DISPLAY_PIN1_Y + 2.54 * n), 0.6, fc="#b08900", ec="k", lw=0.5, zorder=6))
    ax.text(DISPLAY_HEADER_X + 1.5, DISPLAY_PIN1_Y + 11.4, "J8", ha="left", va="center", fontsize=6, zorder=6)
    ax.text(DISPLAY_HEADER_X, DISPLAY_PIN1_Y - 1.4, "pin 1", ha="center", va="top", fontsize=5, zorder=6)
    for x, y in DISPLAY_STANDOFFS:
        ax.add_patch(Circle((x, y), 2.9, fill=False, ec="#1f6f8b", ls=":", zorder=6))
        ax.add_patch(Circle((x, y), 1.35, fill=False, ec="#000", zorder=6))
    ax.text(13, 56, "MCU: RP2350B,\ncore regulator\n(Pico 2 layout),\ncrystal, flash", ha="center", va="center", fontsize=5.5, zorder=6)
    ax.text(13, 82, "optional PSRAM,\nSWD J7 behind", ha="center", va="center", fontsize=5.5, zorder=6)
    ax.add_patch(Circle(TAP, 6, fc="#ddd", ec="k"))
    ax.text(TAP[0], TAP[1], "TAP", ha="center", va="center", fontsize=7)
    for (x, y), name in ((SYNC_SW, "SYNC"), (AUTO_SW, "AUTO")):
        ax.add_patch(Rectangle((x - 2.55, y - 2.55), 5.1, 5.1, fc="#ddd", ec="k"))
        ax.text(x, y - 5, name, ha="center", fontsize=6)
    for name, (x, y) in LEDS.items():
        ax.add_patch(Circle((x, y), 1.4, fc="#e63946", ec="k"))
        ax.text(x, y + 2.2, name, ha="center", fontsize=5.5)
    ax.add_patch(Circle(TEMPO, 7.5, fill=False, ec="k", ls="--"))
    ax.add_patch(Rectangle((TEMPO[0] - 5, TEMPO[1] - 5.5), 10, 11, fc="#f5d5a5", ec="k"))
    ax.text(TEMPO[0], TEMPO[1], "ENC", ha="center", va="center", fontsize=6)
    x, y, w, h = SOCKET
    ax.add_patch(Rectangle((x, y), w, h, fc="#7fb2e0", ec="k", alpha=0.8))
    ax.text(x + w / 2, y + h / 2, "J2\nsocket\n(keep\nx 83-95)", ha="center", va="center", fontsize=6)
    # RCA leads come through: show their pads
    for cx in RCA_X:
        for px, py in ((cx - 5, RCA_LEG_Y), (cx + 5, RCA_LEG_Y), (cx, RCA_LEG_Y), (cx, RCA_LEG_Y - 4.5)):
            ax.add_patch(Circle((px, py), 1.9 if (px, py) != (cx, RCA_LEG_Y) else 1.35, fc="#c9a227", ec="k", lw=0.5))
    ax.text(58, 88.5, "RCA pads (jacks are under the board)", ha="center", fontsize=6)


def bottom_view(ax):
    setup(ax, "BOTTOM side, x-ray from above: parts 12 mm max (12.9 free)")
    ax.add_patch(Rectangle((12, PCB - 3), 8, 3, fc="#555"))
    ax.text(16, PCB - 6, "J7 SWD\n(slot)", ha="center", va="top", fontsize=6)
    for cx, name, colour in zip(RCA_X, RCA_NAMES, RCA_COLOURS):
        ax.add_patch(Rectangle((cx - 5.5, RCA_LEG_Y - 7.0), 11.0, 7.0, fc=colour, ec="k"))
        ax.add_patch(Rectangle((cx - 4.15, RCA_LEG_Y), 8.3, 7.5, fc="#bbb", ec="k", hatch="///"))
        ax.text(cx, RCA_LEG_Y - 3.5, name, ha="center", va="center", fontsize=6)
        ax.text(cx, 101.5, f"x {cx}", ha="center", fontsize=5.5)
    ax.text(52, 82, "4 x RCA RCJ-01x, 12.0 mm tall; leg rows 2.5 mm inside the edge;\n"
                      "barrels 5 mm past the PCB edge: recess the rear wall for the plug", ha="center", va="bottom", fontsize=5.5)
    x, y, w, h = DC_JACK
    ax.add_patch(Rectangle((x, y), w, h, fc="#bbb", ec="k"))
    ax.text(x + w / 2 + 1, y + h / 2, "DC 12 V\n(left wall)", ha="center", va="center", fontsize=6)
    x, y, w, h = PEG_BOSSES
    ax.add_patch(Rectangle((x, y), w, h, fc="#fff", ec="k", ls="--"))
    ax.text(x + w / 2, y + h / 2, "peg\nhole\nbosses", ha="center", va="center", fontsize=6)
    # audio route, bottom layer, from the jacks to J2 pins 1-8 (x 84.5 / 87.0, y 10 - 19), right of the encoder pins
    path_x = [78, 80, 80, 85.5]
    path_y = [RCA_LEG_Y - 7, 80, 22, 16]
    ax.plot(path_x, path_y, color="#1f77b4", lw=4, alpha=0.5)
    ax.plot([35, 35, 77], [RCA_LEG_Y - 7, 80, 80], color="#1f77b4", lw=4, alpha=0.5)
    for cx in RCA_X[1:3]:
        ax.plot([cx, cx], [RCA_LEG_Y - 7, 80], color="#1f77b4", lw=4, alpha=0.5)
    ax.text(73, 40, "CHAIN / RET\n4 audio tracks\nwith GNDA guard,\nbottom layer", ha="center", fontsize=6,
            color="#1f4e79")
    ax.text(33, 66, "RET -> master effect (top side,\nunder the display) -> FX OUT;\nFX IN tap -> BPM detector", ha="left", fontsize=6, color="#1d6f65")


def main():
    fig, axes = plt.subplots(1, 2, figsize=(17, 9))
    top_view(axes[0])
    bottom_view(axes[1])
    fig.suptitle("Control brick PCB 95 x 95: placement CONCEPT (RP2350B version, 18 Dec 2026, ICD-2 1.2). PCB coordinates of stack-interface.md 1a, "
                 "origin front-left, y to the rear", fontsize=11)
    fig.text(0.5, 0.012,
             "Rear wall: 4 RCA (FX IN L/R, FX OUT L/R) + SWD slot. Left wall: DC jack. Right wall: J2. "
             "Audio under the display, near the jacks; MCU and its switching regulator on the left, away from the codec.",
             ha="center", fontsize=8.5)
    fig.tight_layout(rect=(0, 0.05, 1, 0.96))
    fig.savefig(OUT, dpi=130)
    plt.close(fig)
    return OUT


if __name__ == "__main__":
    print(main())
