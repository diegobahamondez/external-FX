"""Draws docs/brick-standard.png from the numbers in docs/stack-interface.md section 1a.

Run:  python docs/tools/draw_brick_standard.py
PCB coordinates in mm, origin at the PCB's front-left corner, x right, y towards the rear.
"""
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Circle, Rectangle

OUT = Path(__file__).resolve().parents[1] / "brick-standard.png"

# Shared standard (section 1a)
PIN_Y0 = 10.00                                         # ICD-2 1.2 (was 3.47): room for the control brick's front-right hole
PITCH = 2.54
POSITIONS = 13
CONN_Y = (8.53, 41.93)
HEADER_ROWS = (2.16, 4.70)          # from the LEFT edge, odd row first (nearer the edge)
SOCKET_ROWS = (7.96, 10.50)         # from the RIGHT edge, odd row first (nearer the edge)
WALL_GAP = 0.5
WALL = 2.0
PEG_Y = (60.0, 85.0)
PEG_LENGTH = 7.5
PIN_LENGTH = 5.7

HEADER_COLOR = "#e88"
SOCKET_COLOR = "#7ab0dd"
PCB_COLOR = "#e6f2e6"


def pin_y(position):
    return PIN_Y0 + PITCH * position


def draw_pcb(ax, width, height, body_margin=WALL_GAP + WALL):
    ax.add_patch(Rectangle((0, 0), width, height, facecolor=PCB_COLOR, edgecolor="#2a6a2a", linewidth=1.5))
    ax.add_patch(Rectangle((-body_margin, -body_margin), width + 2 * body_margin, height + 2 * body_margin,
                           fill=False, linestyle="--", edgecolor="#555"))


def draw_header_left(ax, label=True):
    """Pin header on the PCB's left edge, pins pointing out of the left wall."""
    ax.add_patch(Rectangle((-2.2, CONN_Y[0]), 2.5, CONN_Y[1] - CONN_Y[0], facecolor=HEADER_COLOR, edgecolor="#a33"))
    for position in range(POSITIONS):
        y = pin_y(position)
        ax.plot([-2.2 - 6.0, -2.2], [y, y], color="#a33", linewidth=0.8)
        for x in HEADER_ROWS:
            ax.add_patch(Circle((x, y), 0.55, color="#912"))
    if label:
        ax.text(-1, CONN_Y[1] + 2.0, "pin header C2894993\nrows x = 2.16 / 4.70", fontsize=6.5, ha="left")
    ax.annotate("pin 1 (front, lower row)", xy=(HEADER_ROWS[0], pin_y(0)), xytext=(8, -9),
                fontsize=6.5, arrowprops={"arrowstyle": "->", "linewidth": 0.6})


def draw_socket_right(ax, width, label=True):
    """Socket on the PCB's right edge, opening in the right wall."""
    ax.add_patch(Rectangle((width - 6.3, CONN_Y[0]), 8.5, CONN_Y[1] - CONN_Y[0], facecolor=SOCKET_COLOR, edgecolor="#246"))
    for position in range(POSITIONS):
        y = pin_y(position)
        for x in SOCKET_ROWS:
            ax.add_patch(Circle((width - x, y), 0.55, color="#1a5a9a"))
    if label:
        ax.text(width + 2.5, CONN_Y[1] + 2.0, f"socket C2897433\nrows x = w-7.96 / w-10.50", fontsize=6.5, ha="right")
    ax.annotate("pin 1 (front, lower row)", xy=(width - SOCKET_ROWS[0], pin_y(0)), xytext=(width - 17, -9.5),
                fontsize=6.5, arrowprops={"arrowstyle": "->", "linewidth": 0.6})


def draw_pegs_left(ax):
    outer = -(WALL_GAP + WALL)
    for y in PEG_Y:
        ax.add_patch(Rectangle((outer - PEG_LENGTH, y - 1.5), PEG_LENGTH, 3.0, facecolor="#bbb", edgecolor="#444"))
    ax.text(outer - PEG_LENGTH, PEG_Y[1] + 3, "pegs 3 x 7.5\n(z = 8)", fontsize=6, ha="left")


def draw_peg_holes_right(ax, width):
    outer = width + WALL_GAP + WALL
    for y in PEG_Y:
        ax.add_patch(Rectangle((outer - 9.0, y - 1.65), 9.0, 3.3, facecolor="white", edgecolor="#444", linestyle=":"))
    ax.text(outer, PEG_Y[0] + 3, "peg holes 3.3 x 9\n(under PCB)", fontsize=6, ha="right")


def knob(ax, x, y, name):
    ax.add_patch(Rectangle((x - 5.75, y - 7.0), 11.5, 13.5, facecolor="#f6d4a8", edgecolor="#a65"))
    ax.add_patch(Circle((x, y), 7.5, fill=False, linestyle="--", edgecolor="#444"))
    ax.plot(x, y, "k+", markersize=8)
    for dx in (-2.5, 0, 2.5):
        ax.add_patch(Circle((x + dx, y - 7.0), 0.5, color="#333"))
    ax.text(x, y + 9.5, name, fontsize=7, ha="center")
    ax.text(x + 0.6, y - 4.5, f"({x:g}, {y:g})", fontsize=6)


def button(ax, x, y, name):
    ax.add_patch(Circle((x, y), 4.0, fill=False, linestyle=":", edgecolor="#444"))
    ax.add_patch(Rectangle((x - 2.55, y - 2.55), 5.1, 5.1, facecolor="#ddd", edgecolor="#333"))
    ax.text(x, y - 6.5, f"{name}\n({x:g}, {y:g})", fontsize=6, ha="center")


def hole(ax, x, y):
    ax.add_patch(Circle((x, y), 3.5, fill=False, linestyle=":", edgecolor="#444"))
    ax.add_patch(Circle((x, y), 1.6, fill=False, edgecolor="black", linewidth=1.2))
    ax.text(x, y - 5.2, f"M3 ({x:g}, {y:g})", fontsize=6, ha="center")


def standalone_parts(ax):
    """Optional standalone parts (section 1b): two PJ-307 jacks on top, DC jack under the PCB."""
    for x, name in [(18, "FX IN"), (31, "FX OUT")]:
        ax.add_patch(Rectangle((x - 6, 95 - 14.2 + 1.5), 12, 14.2, fill=False, edgecolor="#7a3e9d", linestyle="--"))
        ax.text(x, 88, name, fontsize=6, ha="center", color="#7a3e9d")
    ax.add_patch(Rectangle((44 - 5.5, 95 - 14), 11, 14, fill=False, edgecolor="#7a3e9d", linestyle=":"))
    ax.text(44, 88, "DC\n(under)", fontsize=6, ha="center", color="#7a3e9d")
    ax.text(29.5, 99, "standalone option (1b): jacks x 18 / 31, DC x 44", fontsize=6, ha="center", color="#7a3e9d")


def effect_brick(ax):
    width, height = 59, 95
    draw_pcb(ax, width, height)
    for (x, y), name in zip([(16, 73.5), (43, 73.5), (16, 45.5), (43, 45.5)], ["knob 1", "knob 2", "knob 3", "knob 4"]):
        knob(ax, x, y, name)
    button(ax, 16, 15.5, "DIV-")
    button(ax, 43, 15.5, "DIV+")
    ax.add_patch(Circle((29.5, 15.5), 1.2, color="#e33"))
    ax.text(29.5, 18, "LED (29.5, 15.5)", fontsize=6, ha="center")
    for x, y in [(29.5, 5), (4, 91), (55, 91)]:
        hole(ax, x, y)
    draw_header_left(ax)
    draw_socket_right(ax, width)
    draw_pegs_left(ax)
    draw_peg_holes_right(ax, width)
    standalone_parts(ax)
    ax.text(29.5, 60, "free area for the circuit\n(parts 8.5 mm max above the PCB,\n2 mm of leads below)",
            fontsize=6.5, ha="center", color="#2a6a2a")
    ax.text(29.5, -5, "FRONT (user)", fontsize=7, ha="center")
    ax.set_xlim(-14, 68)
    ax.set_ylim(-11, 101)
    ax.set_title("EFFECT BRICK PCB 59 x 95  (body 64 x 100 x 28)", fontsize=9)


def control_brick(ax):
    width, height = 95, 95
    draw_pcb(ax, width, height)
    ax.add_patch(Rectangle((9, 50), 18, 45, facecolor="#a9c8e0", alpha=0.7))
    ax.text(18, 74, "Nano\n(under the\nPCB)\nUSB-C at\nthe rear", fontsize=6, ha="center")
    ax.add_patch(Rectangle((53 - 25.2, 66 - 9.5), 50.4, 19, facecolor="#944", edgecolor="#622"))
    ax.text(53, 66, "display 0.56 in (53, 66)", fontsize=6.5, ha="center", color="white")
    # four RCA jacks under the PCB at the rear wall (17 Dec 2026): body 11 x 7 behind the leg row at y 92.5
    for x, name, colour in [(35, "IN L", "#eee"), (49, "IN R", "#e88"), (64, "OUT L", "#eee"), (78, "OUT R", "#e88")]:
        ax.add_patch(Rectangle((x - 5.5, 85.5), 11, 7, facecolor=colour, edgecolor="#333", linestyle="--"))
        ax.add_patch(Rectangle((x - 4.15, 92.5), 8.3, 7.5, facecolor="#bbb", edgecolor="#333", linestyle="--"))
        ax.text(x, 88.2, name, fontsize=5.5, ha="center")
    ax.text(56.5, 80.5, "RCA FX IN / FX OUT (under), x 35 / 49 / 64 / 78", fontsize=5.5, ha="center")
    # DC jack under the PCB at the LEFT wall (17 Dec 2026)
    ax.add_patch(Rectangle((-2, 30.5), 16, 9, facecolor="#ddd", edgecolor="#333", linestyle="--"))
    ax.text(6, 41, "DC (under,\nleft wall)", fontsize=5.5, ha="center")
    knob(ax, 70, 20, "ENC")
    ax.add_patch(Rectangle((16 - 6, 15 - 6), 12, 12, facecolor="#ddd", edgecolor="#333"))
    ax.add_patch(Circle((16, 15), 6, fill=False))
    ax.text(16, 5.5, "TAP\n(16, 15)", fontsize=6, ha="center")
    button(ax, 32, 15, "SYNC")
    button(ax, 46, 15, "AUTO")
    for (x, y), name in [((6, 25), "POWER"), ((16, 25), "BEAT"), ((32, 25), "SYNC"), ((46, 25), "AUTO")]:
        ax.add_patch(Circle((x, y), 1.2, color="#e33"))
        ax.text(x, y + 2.2, f"{name} ({x}, {y})", fontsize=5.5, ha="center")
    for x, y in [(4, 4), (91, 4), (4, 91), (91, 91)]:
        hole(ax, x, y)
    draw_socket_right(ax, width)
    draw_peg_holes_right(ax, width)
    ax.text(47.5, -7, "FRONT (user)", fontsize=7, ha="center")
    ax.set_xlim(-6, 104)
    ax.set_ylim(-11, 101)
    ax.set_title("CONTROL BRICK PCB 95 x 95  (body 100 x 100 x 28): zones, +/- 5 mm until its layout", fontsize=9)


def end_cap(ax):
    width, height = 13, 46
    ax.add_patch(Rectangle((0, 0), width, height, facecolor=PCB_COLOR, edgecolor="#2a6a2a", linewidth=1.5))
    draw_header_left(ax, label=False)
    ax.text(6.5, 48, "pin header C2894993\nrows x = 2.16 / 4.70", fontsize=6.5, ha="center")
    ax.text(6.5, -6, "links CHAIN -> RET, LADDER -> D GND\npegs at y 60 / 85 on its 100 mm deep body",
            fontsize=6, ha="center")
    ax.set_xlim(-12, 22)
    ax.set_ylim(-9, 53)
    ax.set_title("END CAP PCB 13 x 46\n(body 18 x 100 x 28)", fontsize=9)


def section(ax):
    ax.add_patch(Rectangle((0, 0), 64, 2, color="#aaa"))
    ax.add_patch(Rectangle((0, 0), 2, 28, color="#aaa"))
    ax.add_patch(Rectangle((62, 0), 2, 28, color="#aaa"))
    ax.add_patch(Rectangle((0, 26), 64, 2, color="#aaa"))
    ax.add_patch(Rectangle((2.5, 14.9), 59, 1.6, color="#2a6a2a"))
    ax.add_patch(Rectangle((28, 16.5), 6, 9.5 - 1, color="#f6d4a8", ec="#a65"))
    ax.add_patch(Rectangle((29.5, 26), 3, 10.5, color="#999"))
    ax.text(40, 22, "parts 8.5 mm max", fontsize=6)
    # header on the left: pins out of the left wall
    ax.add_patch(Rectangle((0.3, 16.5), 2.5, 5.08, color=HEADER_COLOR, ec="#a33"))
    for z in (17.77, 20.31):
        ax.plot([0.3 - PIN_LENGTH, 0.3], [z, z], color="#a33")
    # peg on the left at z = 8
    ax.add_patch(Rectangle((-PEG_LENGTH, 6.5), PEG_LENGTH, 3.0, facecolor="#bbb", edgecolor="#444"))
    # socket on the right
    ax.add_patch(Rectangle((61.5 - 8.5 + 0.3, 16.5), 8.5, 5.08, color=SOCKET_COLOR, ec="#246"))
    ax.add_patch(Rectangle((64 - 9, 6.35), 9, 3.3, facecolor="white", edgecolor="#444", linestyle=":"))
    labels = [(36.5, "shaft tip 36.5"), (28, "panel top 28"), (26, "panel underside 26"), (16.5, "PCB top 16.5"),
              (14.9, "PCB bottom 14.9"), (8, "pegs z = 8"), (2, "floor 2")]
    for z, label in labels:
        ax.annotate(label, xy=(-PEG_LENGTH - 0.5, z), xytext=(-36, z), fontsize=6, va="center",
                    arrowprops={"arrowstyle": "-", "linewidth": 0.5})
    ax.text(-8, 23.5, "header pins\nz 17.77 / 20.31", fontsize=6, ha="right")
    ax.text(66, 18, "socket", fontsize=6)
    ax.text(32, 10.5, "12.9 mm under the PCB", fontsize=6, ha="center")
    ax.set_xlim(-38, 80)
    ax.set_ylim(-2, 40)
    ax.set_aspect("equal")
    ax.axis("off")
    ax.set_title("SECTION through a brick (z from the bottom of the body), front view", fontsize=9)


NOTES = """Same in every brick (changed 16 Dec 2026: header LEFT, socket RIGHT):
- PCB bottom z = 14.9, top z = 16.5 (connectors line up)
- brick connector y = 8.5 ... 41.9, pin 1 centre y = 10.00 (ICD-2 1.2)
- pin HEADER on the LEFT edge, SOCKET on the RIGHT edge:
  the open end of a stack is a socket, header pins are
  only live once mated (power flows left to right)
- odd pins = lower row = hole row nearer the edge
- body faces 0.3 mm behind the outer wall: walls touch first
- alignment: 2 pegs 3 x 7.5 mm on the LEFT wall (longer than
  the 5.7 mm pins), 2 holes on the RIGHT wall, y 60 / 85, z 8
- parts on top 8.5 mm max (panel underside 9.5 above PCB)
- pot bushing (11.5 above PCB) fills the panel hole
- buttons: SMD tact switch TS-1187A (Basic) + printed cap
- LED: SMD (Basic) + clear printed light pipe
- 3 x M3 holes, printed bosses with heat-set inserts
- no hot-plugging
- every board also works standalone (1b): jacks + DC jack

Effect brick: 4 knobs max, DIV-/DIV+ and one LED,
at the positions drawn. Knob pitch 27 x 28 mm."""


def main():
    fig = plt.figure(figsize=(18.7, 12.1), dpi=100)
    fig.suptitle("Brick standard v0.2 (16 Dec 2026): PCB coordinates in mm, origin = PCB front-left corner, "
                 "x to the right, y towards the rear", fontsize=11)
    effect_axes = fig.add_axes([0.02, 0.08, 0.37, 0.80])
    section_axes = fig.add_axes([0.39, 0.62, 0.33, 0.26])
    control_axes = fig.add_axes([0.40, 0.06, 0.36, 0.52])
    cap_axes = fig.add_axes([0.79, 0.06, 0.19, 0.48])
    for ax in (effect_axes, control_axes, cap_axes):
        ax.set_aspect("equal")
        ax.grid(alpha=0.25)
        ax.tick_params(labelsize=8)
    effect_brick(effect_axes)
    section(section_axes)
    control_brick(control_axes)
    end_cap(cap_axes)
    fig.text(0.735, 0.88, NOTES, fontsize=8, family="monospace", va="top")
    fig.savefig(OUT, dpi=100)
    print(OUT)


if __name__ == "__main__":
    main()
