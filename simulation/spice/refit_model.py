# Re-fit the "new" board of the listening-test model to the echo schematic as it is saved now.
#
# Runs inside Vector's kicad_script tool in files mode (it needs `workspace`: kicad-cli and KiCad's ngspice).
#   exec(Path(r"...\simulation\spice\refit_model.py").read_text(encoding="utf-8"), globals())
#
# What it does:
#   1. exports the netlist of SCHEMATIC with kicad-cli,
#   2. writes a SPICE deck of the audio path (R, C, pots, op-amps, PT2399; everything digital is left out),
#   3. runs ngspice AC sweeps for every block the engine uses, on an 11-point grid of each pot,
#   4. fits the same filter forms as engine.js and stores them as designs.new in engine/model.json,
#   5. checks the fitted blocks against SPICE, block by block and with the loop closed.
#
# Assumptions, the same as on 8 Dec: Xone send 100 ohm per channel, return 10 k per channel, PT2399 converter
# gain 1, supply = SUPPLY_VOLTS on SUPPLY_NET (jack voltage less the D1 Schottky drop).

import datetime
import json
import math
import os
import re
import xml.etree.ElementTree as ET
from pathlib import Path

import numpy as np
from scipy.optimize import least_squares

SIMULATION = Path(globals().get("SIMULATION", r"D:\documents\_proyectos\external-FX\kicad\modular\PT2399 Echo Shield\echo\simulation"))
SCHEMATIC = Path(globals().get("SCHEMATIC", r"D:\documents\_proyectos\external-FX\kicad\modular\PT2399 Echo Shield\echo\echo.kicad_sch"))
SUPPLY_NET = "+12V"
SUPPLY_VOLTS = 11.6          # 12 V jack less about 0.4 V in D1 (SS14)
SEND_OHMS = 100.0            # Xone:43 X:FX send, per channel (assumed)
RETURN_OHMS = 10e3           # Xone:43 X:FX return, per channel (assumed)

saved_at = datetime.datetime.fromtimestamp(os.path.getmtime(SCHEMATIC))
TAG = saved_at.strftime("%Y-%m-%d")
SPICE_DIR = SIMULATION / "spice"
ENGINE_DIR = SIMULATION / "engine"

GRID = [round(0.1 * i, 1) for i in range(11)]                    # pot positions, pin 1 towards pin 3
F = 5.0 * (24000.0 / 5.0) ** (np.arange(111) / 110.0)            # 5 Hz ... 24 kHz, as in ac_extract.json
S = 2j * np.pi * F
K1K = int(np.argmin(abs(F - 1000.0)))
BAND = (F >= 20) & (F <= 20000)

# ---------------------------------------------------------------- netlist -> SPICE deck

OPAMP_PARAMS = {
    # en_r: resistance whose thermal noise equals the op-amp's voltage noise; gbw in Hz; sw: volts kept from each rail
    "TL072": {"en_r": 19556.0, "gbw": 3.0e6, "sw": 1.5},
    "OPA1678": {"en_r": 1222.0, "gbw": 16.0e6, "sw": 0.8},
}
GROUND_NETS = {"GND", "A GND", "D GND", "AGND", "DGND"}
SUFFIX = {"p": 1e-12, "n": 1e-9, "u": 1e-6, "µ": 1e-6, "μ": 1e-6, "m": 1e-3, "r": 1.0, "k": 1e3, "meg": 1e6, "g": 1e9}

SUBCIRCUITS = """.subckt OA inp inn out vcc vee params: en_r=1k gbw=3e6 sw=1.5
Rn inp inx {en_r}
Rin inx inn 1e12
G1 0 n1 inx inn 1e-3
R1 n1 0 1e8
C1 n1 0 {1e-3/(6.2832*gbw)}
Bo o 0 V = max(min(V(n1), V(vcc)-sw), V(vee)+sw)
Ro o out 50
.ends
* PT2399, linear small-signal model: VREF divider, the two filter op-amps, and the delay line as a unity path
* from LPF1-OUT (p15) to OP2-OUT (p12) around VREF. V(gctl) switches that path (1 = loop closed with zero
* delay, 0 = open). V(inj) is added at the delay output, so the echo path can be driven on its own.
.subckt PT2399 p1 p2 p3 p4 p5 p6 p7 p8 p9 p10 p11 p12 p13 p14 p15 p16 gctl inj
Rref1 p1 p2 20k
Rref2 p2 0 20k
XL1 p2 p16 p15 p1 0 OA params: en_r=500 gbw=1e6 sw=0.3
XL2 p2 p13 p14 p1 0 OA params: en_r=500 gbw=1e6 sw=0.3
Bc c 0 V = V(p2) + V(gctl)*(V(p15) - V(p2)) + V(inj)
Rc c p12 100
Rb5 p5 p2 10Meg
Rb6 p6 p2 10Meg
Rb7 p7 p2 10Meg
Rb8 p8 p2 10Meg
Rb9 p9 p2 10Meg
Rb10 p10 p2 10Meg
Rb11 p11 p2 10Meg
.ends
"""


def parse_value(value_text, is_resistor):
    cleaned = value_text.strip().lower().split(" ")[0].replace("ω", "").replace("ohm", "")
    if not is_resistor:
        cleaned = re.sub(r"f$", "", cleaned)
    match = re.fullmatch(r"(\d+(?:\.\d+)?)(meg|[pnuµμmrkg])?(\d+)?", cleaned)
    if not match:
        raise ValueError(f"cannot read the value {value_text!r}")
    whole, suffix, trailing = match.groups()
    number = float(whole + ("." + trailing if trailing else ""))
    if suffix is None:
        return number
    if suffix == "m" and is_resistor:
        return number * 1e6
    return number * SUFFIX[suffix]


def natural_key(reference):
    match = re.match(r"([A-Za-z]+)(\d+)", reference)
    return (match.group(1), int(match.group(2))) if match else (reference, 0)


class Netlist:
    def __init__(self, path):
        root = ET.parse(path).getroot()
        self.parts = {comp.get("ref"): comp.findtext("value") for comp in root.find("components")}
        self.pin_net = {}
        self.code = {}
        for net in root.find("nets"):
            self.code[net.get("name")] = net.get("code")
            for pin in net:
                self.pin_net[(pin.get("ref"), pin.get("pin"))] = net.get("name")

    def node(self, net):
        """Both grounds are node 0 (they meet at NT1); every other net keeps its KiCad net code."""
        if net in GROUND_NETS:
            return "0"
        return f"n{self.code[net]}_" + re.sub(r"[^A-Za-z0-9]+", "_", net).strip("_")

    def pin(self, reference, pin):
        return self.node(self.pin_net[(reference, str(pin))])


def build_deck(netlist, *, title, pots, left=1.0, right=0.0, inject=0.0, loop=0.0):
    """Audio-path deck. pots: {"RV2": 0..1, ...}. left/right/inject: AC amplitudes. loop: 1 closes the delay path."""
    lines = [f"* {title}"]
    used, left_out = set(), []

    def emit(line, *nodes):
        lines.append(line)
        used.update(n for n in nodes if n != "0")

    for reference in sorted(netlist.parts, key=natural_key):
        value = netlist.parts[reference]
        if re.fullmatch(r"[RC]\d+", reference):
            a, b = netlist.pin(reference, 1), netlist.pin(reference, 2)
            emit(f"{reference} {a} {b} {parse_value(value, reference[0] == 'R'):.6g}", a, b)
        elif re.fullmatch(r"RV\d+", reference):
            total = parse_value(value, True)
            position = pots.get(reference, 0.5)
            p1, p2, p3 = (netlist.pin(reference, n) for n in (1, 2, 3))
            emit(f"R{reference}a {p1} {p2} {max(position * total, 1.0):.9g}", p1, p2)
            emit(f"R{reference}b {p2} {p3} {max((1 - position) * total, 1.0):.9g}", p2, p3)
        elif value == "PT2399":
            pins = [netlist.pin(reference, n) for n in range(1, 17)]
            emit(f"X{reference} {' '.join(pins)} gctl inj PT2399", *pins)
        elif value in OPAMP_PARAMS:
            p = OPAMP_PARAMS[value]
            vcc, vee = netlist.pin(reference, 8), netlist.pin(reference, 4)
            for unit, (plus, minus, out) in (("A", (3, 2, 1)), ("B", (5, 6, 7))):
                a, b, c = netlist.pin(reference, plus), netlist.pin(reference, minus), netlist.pin(reference, out)
                emit(f"X{reference}{unit} {a} {b} {c} {vcc} {vee} OA params: en_r={p['en_r']} gbw={p['gbw']} sw={p['sw']}", a, b, c, vcc)
        else:
            left_out.append(f"{reference} ({value})")

    in_l, in_r = netlist.node("/IN_L"), netlist.node("/IN_R")
    out_l, out_r = netlist.node("/OUT_L"), netlist.node("/OUT_R")
    emit(f"Vsup {netlist.node(SUPPLY_NET)} 0 DC {SUPPLY_VOLTS}", netlist.node(SUPPLY_NET))
    emit(f"Vreg {netlist.node('+5V')} 0 DC 5", netlist.node("+5V"))
    emit(f"Vg gctl 0 DC {loop}")
    emit(f"Vinj inj 0 DC 0 AC {inject}")
    emit(f"VSL sl 0 DC 0 AC {left}")
    emit(f"RSL sl {in_l} {SEND_OHMS:g}", in_l)
    emit(f"VSR sr 0 DC 0 AC {right}")
    emit(f"RSR sr {in_r} {SEND_OHMS:g}", in_r)
    emit(f"RRL {out_l} 0 {RETURN_OHMS:g}", out_l)
    emit(f"RRR {out_r} 0 {RETURN_OHMS:g}", out_r)
    for index, node in enumerate(sorted(used)):
        lines.append(f"Rbl{index} {node} 0 1G")
    lines.append(SUBCIRCUITS)
    lines.append(".end")
    return "\n".join(lines) + "\n", left_out


# ---------------------------------------------------------------- ngspice runs

def vector_as_complex(vector):
    out = np.empty(len(vector.values), dtype=complex)
    for i, value in enumerate(vector.values):
        out[i] = complex(*value) if isinstance(value, (list, tuple)) else complex(value)
    return out


def ac_run(simulator, deck, nodes):
    loaded = simulator.circuit(deck)
    if loaded.get("returncode", 0) != 0:
        raise RuntimeError(str(loaded))
    simulator.command("ac dec 100 4 30k")
    log_f = np.log(vector_as_complex(simulator.vector("frequency")).real)
    out = {}
    for key, node in nodes.items():
        raw = vector_as_complex(simulator.vector(f"v({node.lower()})"))
        out[key] = np.interp(np.log(F), log_f, raw.real) + 1j * np.interp(np.log(F), log_f, raw.imag)
    return out


def dc_run(simulator, deck, nodes):
    simulator.circuit(deck)
    simulator.command("op")
    return {key: float(simulator.vector(f"v({node.lower()})").values[0]) for key, node in nodes.items()}


# ---------------------------------------------------------------- filter forms, as in engine.js

def hp1(fc):
    return (S / (2 * np.pi * fc)) / (1 + S / (2 * np.pi * fc))

def lp1(fc):
    return 1 / (1 + S / (2 * np.pi * fc))

def lp2(f0, q):
    w = 2 * np.pi * f0
    return 1 / (1 + S / (q * w) + (S / w) ** 2)

def shelf(fz, fp):
    return (1 + S / (2 * np.pi * fz)) / (1 + S / (2 * np.pi * fp))

def bass_cut(fraction):
    # C30 100n into R26 1M || (R25 1k5 + RV5 + C31 10u): exact, the engine uses the same expression
    ca, cb, ra = 100e-9, 10e-6, 1e6
    rb = 1.5e3 + max(fraction * 100e3, 1)
    return (S * ca * ra + S**2 * ca * ra * rb * cb) / (1 + S * ((ra + rb) * cb + ca * ra) + S**2 * ca * ra * rb * cb)

def interp_table(table, position):
    n = len(table) - 1
    x = min(max(position, 0), 1) * n
    i = min(int(math.floor(x)), n - 1)
    return table[i] * (1 - (x - i)) + table[i + 1] * (x - i)

def interp_rows(rows, position):
    n = len(rows) - 1
    x = min(max(position, 0), 1) * n
    i = min(int(math.floor(x)), n - 1)
    t = x - i
    return [rows[i][k] * (1 - t) + rows[i + 1][k] * t if k == 0
            else math.exp(math.log(rows[i][k]) * (1 - t) + math.log(rows[i + 1][k]) * t) for k in range(len(rows[i]))]


# ---------------------------------------------------------------- fitting

def residual(model, data):
    ratio = np.log(model / data)                  # gain error in nepers, phase error in radians
    return np.concatenate([ratio.real, ratio.imag])

def gain_at_1k(shape, data_row):
    """Real gain that makes |gain * shape| equal |data| at 1 kHz, signed like the data."""
    ratio = data_row[K1K] / shape[K1K]
    return float(np.sign(ratio.real) * abs(ratio))

def fit_rows(data, form, first_guess):
    """One parameter row per pot position; each row starts from the one before, so the table stays smooth."""
    if form == "hp_shelf":
        model = lambda p: p[0] * hp1(p[1]) * shelf(p[2], p[3])
        lower, upper = [-10, 0.01, 2e3, 2e3], [10, 100, 2e6, 2e6]
    else:
        model = lambda p: p[0] * hp1(p[1]) * hp1(p[2]) * shelf(p[3], p[4])
        lower, upper = [-10, 0.01, 0.01, 2e3, 2e3], [10, 100, 100, 2e6, 2e6]
    rows, guess = [], list(first_guess)
    for i in range(len(GRID)):
        if np.max(np.abs(data[i])) < 1e-6:
            rows.append(None)
            continue
        fit = least_squares(lambda p: residual(model(p), data[i]), guess, bounds=(lower, upper),
                            x_scale=[1] + [abs(g) for g in guess[1:]])
        row = [float(v) for v in fit.x]
        row[0] = gain_at_1k(model([1.0] + row[1:]), data[i])
        rows.append(row)
        guess = list(fit.x)
    return rows

def fit_blocks(spice):
    # T1, mono input -> delay line input: K * hp(fa) * bassCut(RV5) * lp2(f1, q1), one set for all RV5 positions
    def t1_model(p, fraction):
        return p[0] * hp1(p[1]) * bass_cut(fraction) * lp2(p[2], p[3])
    fit = least_squares(lambda p: np.concatenate([residual(t1_model(p, GRID[i]), spice["T1"][i]) for i in range(11)]),
                        [-0.6, 4.0, 10000.0, 0.7], x_scale=[1, 1, 1e4, 1])
    _, fa, f1, q1 = (float(v) for v in fit.x)
    T1 = {"K": gain_at_1k(t1_model([1.0, fa, f1, q1], 1.0), spice["T1"][10]), "fa": fa, "f1": f1, "q1": q1}

    # T2, delay line output -> wet node (FEEDBACK_14): K * scale(RV2) * lp2(f2, q2) * lp1(fp) * hp(fh), shape at RV2 = 50 %
    t2_shape = lambda p: lp2(p[0], p[1]) * lp1(p[2]) * hp1(p[3])
    fit = least_squares(lambda p: residual(p[0] * t2_shape(p[1:]), spice["T2"][5]), [-1.15, 7900.0, 0.9, 3650.0, 0.5],
                        x_scale=[1, 1e4, 1, 1e3, 1])
    f2, q2, fp, fh = (float(v) for v in fit.x[1:])
    T2 = {"K": gain_at_1k(t2_shape([f2, q2, fp, fh]), spice["T2"][5]), "f2": f2, "q2": q2, "fp": fp, "fh": fh,
          "scale_vs_rv2": [float(abs(spice["T2"][i][K1K]) / abs(spice["T2"][5][K1K])) for i in range(11)]}

    # T3, wet node -> delay line input through the FEEDBACK pot: K(RV2) * hp(fh) * the same lp2(f1, q1)
    lowpass = lp2(f1, q1)
    fit = least_squares(lambda p: residual(p[0] * hp1(p[1]) * lowpass, spice["T3"][10]), [-1.0, 3.3])
    fh3 = float(fit.x[1])
    T3 = {"fh": fh3, "K_vs_rv2": [gain_at_1k(hp1(fh3) * lowpass, spice["T3"][i]) for i in range(11)]}

    # T4, wet node -> output, and the dry path input -> output: one row per ECHO LVL position
    rows4 = fit_rows(spice["T4"], "hp_shelf", [0.1, 5.3, 95000.0, 85000.0])
    rows4[0] = [0.0, 1.0, 100000.0, 100000.0]
    rows_dry = fit_rows(spice["dry_direct"], "hp_hp_shelf", [1.0, 3.5, 3.55, 116000.0, 99000.0])
    for row in rows_dry:
        row[1], row[2] = sorted((row[1], row[2]))
    # the other channel's dry signal reaches this output through the ECHO LVL wiper: a plain gain at 1 kHz
    cross = [float(abs(spice["dry_cross"][i][K1K]) / abs(spice["dry_direct"][i][K1K]) * rows_dry[i][0]) for i in range(11)]
    return {
        "T1": T1, "T2": T2, "T3": T3,
        "T4": {"model": "K*hp(fh)*shelf(fz,fp)", "params_vs_rv4": rows4},
        "dry": {"model": "K*hp(f1)*hp(f2)*shelf(fz,fp)", "source": "inputs", "params_vs_rv4": rows_dry, "cross_vs_rv4": cross},
    }

def evaluate(design):
    """The fitted design on the grid, with the formulas of engine.js."""
    T1, T2, T3 = design["T1"], design["T2"], design["T3"]
    lowpass = lp2(T1["f1"], T1["q1"])
    t2_shape = lp2(T2["f2"], T2["q2"]) * lp1(T2["fp"]) * hp1(T2["fh"])
    dry_rows = design["dry"]["params_vs_rv4"]
    dry_shapes = [hp1(r[1]) * hp1(r[2]) * shelf(r[3], r[4]) for r in dry_rows]
    return {
        "T1": np.array([T1["K"] * hp1(T1["fa"]) * bass_cut(g) * lowpass for g in GRID]),
        "T2": np.array([T2["K"] * T2["scale_vs_rv2"][i] * t2_shape for i in range(11)]),
        "T3": np.array([T3["K_vs_rv2"][i] * hp1(T3["fh"]) * lowpass for i in range(11)]),
        "T4": np.array([r[0] * hp1(r[1]) * shelf(r[2], r[3]) for r in design["T4"]["params_vs_rv4"]]),
        "dry_direct": np.array([dry_rows[i][0] * dry_shapes[i] for i in range(11)]),
        "dry_cross": np.array([design["dry"]["cross_vs_rv4"][i] * dry_shapes[i] for i in range(11)]),
    }

def closed_loop(design, feedback, echo, bass_fraction):
    """Mono drive (L = R = 1), loop closed with zero delay: what engine.js computes when the delay is removed."""
    T1, T2, T3 = design["T1"], design["T2"], design["T3"]
    lowpass = lp2(T1["f1"], T1["q1"])
    t1 = T1["K"] * hp1(T1["fa"]) * bass_cut(bass_fraction) * lowpass
    t2 = T2["K"] * interp_table(T2["scale_vs_rv2"], feedback) * lp2(T2["f2"], T2["q2"]) * lp1(T2["fp"]) * hp1(T2["fh"])
    t3 = interp_table(T3["K_vs_rv2"], feedback) * hp1(T3["fh"]) * lowpass
    r4 = interp_rows(design["T4"]["params_vs_rv4"], echo)
    rd = interp_rows(design["dry"]["params_vs_rv4"], echo)
    dry_shape = hp1(rd[1]) * hp1(rd[2]) * shelf(rd[3], rd[4])
    dry = (rd[0] + interp_table(design["dry"]["cross_vs_rv4"], echo)) * dry_shape
    return dry + r4[0] * hp1(r4[1]) * shelf(r4[2], r4[3]) * t2 * t1 / (1 - t2 * t3)

def worst_db(model, data, band=BAND):
    return float(np.max(np.abs(20 * np.log10(np.abs(model[..., band]) / np.abs(data[..., band])))))

def pairs(array):
    array = np.asarray(array)
    return np.stack([array.real, array.imag], axis=-1).tolist()


# ---------------------------------------------------------------- run

SPICE_DIR.mkdir(parents=True, exist_ok=True)
netlist_path = SPICE_DIR / f"echo_{TAG}_netlist.xml"
workspace.cli("sch", "export", "netlist", "--format", "kicadxml", "--output", str(netlist_path), str(SCHEMATIC))
netlist = Netlist(netlist_path)
title = f"echo, schematic saved {saved_at:%Y-%m-%d %H:%M} - audio path, generated from the KiCad netlist"
probe = {
    "out_l": netlist.node("/OUT_L"), "out_r": netlist.node("/OUT_R"), "wet": netlist.node("/FEEDBACK_14"),
    "lpf1": netlist.node("Net-(U1-LPF1-OUT)"), "ref": netlist.node("Net-(U1-REF)"),
}
REFERENCES = [(0.0, 1.0, 1.0), (0.5, 0.5, 0.5), (0.8, 1.0, 0.2), (0.3, 0.7, 0.05), (0.9, 0.3, 1.0)]   # FEEDBACK, ECHO LVL, RV5 fraction

spice = {name: [] for name in ("T1", "T2", "T3", "T4", "dry_direct", "dry_cross")}
closed = {}
with workspace.simulator(cwd=str(SPICE_DIR), timeout=120) as simulator:
    def run(pots, **drive):
        deck, _ = build_deck(netlist, title=title, pots=pots, **{"left": 0.0, **drive})
        return ac_run(simulator, deck, probe)

    rest_deck, left_out = build_deck(netlist, title=title, pots={"RV2": 0.5, "RV4": 0.5, "RV5": 1.0})
    operating_point = dc_run(simulator, rest_deck, {
        "bias": netlist.node("VBIAS"), "pt2399_ref": probe["ref"], "u3a_out": netlist.pin("U3", 1),
        "u3b_out": netlist.pin("U3", 7), "u6a_out": netlist.pin("U6", 1), "u6b_out": netlist.pin("U6", 7)})
    for position in GRID:
        r = run({"RV2": 0.0, "RV4": 0.5, "RV5": position}, left=1.0, right=1.0)          # both inputs, loop open
        spice["T1"].append(r["lpf1"] - r["ref"])
        r = run({"RV2": 0.0, "RV4": position, "RV5": 1.0}, left=1.0)                     # left input only
        spice["dry_direct"].append(r["out_l"])
        spice["dry_cross"].append(r["out_r"])
        r = run({"RV2": position, "RV4": 0.5, "RV5": 1.0}, inject=1.0)                   # echo path driven
        spice["T2"].append(r["wet"])
        spice["T3"].append((r["lpf1"] - r["ref"]) / r["wet"])
        r = run({"RV2": 0.0, "RV4": position, "RV5": 1.0}, inject=1.0)
        spice["T4"].append(r["out_l"] / r["wet"])
    for feedback, echo, bass in REFERENCES:
        r = run({"RV2": feedback, "RV4": echo, "RV5": bass}, left=1.0, right=1.0, loop=1.0)
        closed[f"{feedback}|{echo}|{bass}"] = r["out_l"]
spice = {name: np.array(block) for name, block in spice.items()}

design = fit_blocks(spice)
design["rail"] = SUPPLY_VOLTS
design["source"] = f"{SCHEMATIC.name} saved {saved_at:%Y-%m-%d %H:%M}"

fitted = evaluate(design)
report = {
    "schematic": str(SCHEMATIC), "schematic_saved": saved_at.isoformat(timespec="seconds"),
    "supply_volts": SUPPLY_VOLTS, "operating_point": {k: round(v, 3) for k, v in operating_point.items()},
    "not_in_deck": left_out,
    "worst_error_db_20Hz_20kHz": {
        "T1 (all RV5 positions)": round(worst_db(fitted["T1"], spice["T1"]), 3),
        "T2, FEEDBACK 0-70 %": round(worst_db(fitted["T2"][:8], spice["T2"][:8]), 3),
        "T2, FEEDBACK 80-100 %": round(worst_db(fitted["T2"][8:], spice["T2"][8:]), 3),
        "T3, FEEDBACK 10-100 %": round(worst_db(fitted["T3"][1:], spice["T3"][1:]), 3),
        "T4, ECHO LVL 10-100 %": round(worst_db(fitted["T4"][1:], spice["T4"][1:]), 3),
        "dry, own channel": round(worst_db(fitted["dry_direct"], spice["dry_direct"]), 3),
    },
    "closed_loop_mono_error_db": {key: round(worst_db(closed_loop(design, *(float(v) for v in key.split("|"))), curve), 3)
                                  for key, curve in closed.items()},
    "dry_cross_feed_db_at_1k": [round(float(20 * np.log10(abs(spice["dry_cross"][i][K1K]) / abs(spice["dry_direct"][i][K1K]))), 1) for i in range(11)],
}

(SPICE_DIR / f"echo_{TAG}.cir").write_text(rest_deck, encoding="utf-8")
(SPICE_DIR / f"ac_extract_{TAG}.json").write_text(json.dumps({
    "f": F.tolist(), "grid": GRID,
    "blocks": {name: pairs(block) for name, block in spice.items()},
    "closed_loop_mono_out_L": {key: pairs(curve) for key, curve in closed.items()},
    "note": "T1 over RV5, T2 and T3 over RV2 (FEEDBACK), T4 and dry over RV4 (ECHO LVL); complex values as [re, im]",
}), encoding="utf-8")
(SPICE_DIR / f"refit_report_{TAG}.json").write_text(json.dumps(report, indent=1), encoding="utf-8")

model_path = ENGINE_DIR / "model.json"
model = json.loads(model_path.read_text(encoding="utf-8"))
model["designs"]["old"].setdefault("rail", 8.6)
model["designs"]["new"] = design
model["notes"] = ("designs.old and the top-level T1: original echo board, fitted 8 Dec 2026. "
                  f"designs.new: {design['source']}, fitted by spice/refit_model.py. All from ngspice AC runs of the KiCad netlists.")
model_path.write_text(json.dumps(model), encoding="utf-8")

text(json.dumps(report, indent=1))
