#!/usr/bin/env python3
# crta grafikone iz rezultata eksperimenta

import csv
import statistics
import sys
from collections import defaultdict
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

BLUE = "#257de0"
ORANGE = "#f47230"
AQUA = "#00b894"
GRAY = "#666666"

SERIES = [
    ("zamena", "sekvencijalan", "LSB zamena, sekvencijalno", BLUE, "o", "-"),
    ("zamena", "lozinka", "LSB zamena, raspored iz lozinke", ORANGE, "s", "--"),
    ("matching", "lozinka", "LSB matching, raspored iz lozinke", AQUA, "^", "-."),
]


def load_rows(path):
    with open(path, newline="") as source:
        return list(csv.DictReader(source))


def group_by_fill(rows, method, order, column):
    groups = defaultdict(list)
    for row in rows:
        if row["tehnika"] == method and row["raspored"] == order and row["bita"] == "1":
            groups[float(row["popunjenost"])].append(float(row[column]))
    return dict(sorted(groups.items()))


def style_axes(axes):
    axes.spines["top"].set_visible(False)
    axes.spines["right"].set_visible(False)
    axes.grid(True, color="#dddddd", linewidth=0.6)
    axes.set_axisbelow(True)


def save_figure(figure, folder, name):
    figure.tight_layout()
    figure.savefig(folder / name, dpi=200)
    plt.close(figure)
    print("sacuvano", folder / name)


# procena naspram stvarne popunjenosti
def plot_estimates(rows, column, title, folder, name):
    figure, axes = plt.subplots(figsize=(7.2, 4.4))
    axes.plot([0, 100], [0, 100], color=GRAY, linewidth=1, linestyle=":", label="tačna procena")
    for method, order, label, color, marker, line in SERIES:
        groups = group_by_fill(rows, method, order, column)
        fills = [100 * fill for fill in groups]
        means = [100 * statistics.mean(values) for values in groups.values()]
        deviations = [100 * statistics.pstdev(values) for values in groups.values()]
        axes.errorbar(fills, means, yerr=deviations, color=color, marker=marker, linestyle=line, linewidth=2, markersize=7, capsize=3, label=label)
    axes.set_xlabel("stvarna popunjenost kapaciteta (%)")
    axes.set_ylabel("procenjena popunjenost (%)")
    axes.set_title(title)
    axes.set_xlim(0, 104)
    axes.set_ylim(-4, 108)
    axes.legend(frameon=False, fontsize=9)
    style_axes(axes)
    save_figure(figure, folder, name)


# povrsina ispod ROC krive
def area_under_curve(clean, stego):
    wins = 0.0
    for stego_value in stego:
        for clean_value in clean:
            if stego_value > clean_value:
                wins += 1.0
            elif stego_value == clean_value:
                wins += 0.5
    return wins / (len(clean) * len(stego))


def plot_auc(rows, folder):
    clean = [float(row["rs_procena"]) for row in rows if row["tehnika"] == "cista"]
    figure, axes = plt.subplots(figsize=(7.2, 4.4))
    axes.axhline(0.5, color=GRAY, linewidth=1, linestyle=":", label="slučajno pogađanje")
    for method, order, label, color, marker, line in SERIES:
        groups = group_by_fill(rows, method, order, "rs_procena")
        fills = [100 * fill for fill in groups]
        areas = [area_under_curve(clean, values) for values in groups.values()]
        axes.plot(fills, areas, color=color, marker=marker, linestyle=line, linewidth=2, markersize=7, label=label)
        print("AUC", label, [round(area, 3) for area in areas])
    axes.set_xlabel("stvarna popunjenost kapaciteta (%)")
    axes.set_ylabel("AUC za RS procenu")
    axes.set_title("Razdvajanje čistih i stego slika RS analizom")
    axes.set_xlim(0, 104)
    axes.set_ylim(0.4, 1.03)
    axes.legend(frameon=False, fontsize=9, loc="center right")
    style_axes(axes)
    save_figure(figure, folder, "auc_rs.png")


# izmeren i teorijski PSNR
def plot_psnr(rows, folder):
    measured = []
    for bits in range(1, 5):
        values = [float(row["psnr"]) for row in rows if row["tehnika"] == "zamena" and row["raspored"] == "sekvencijalan" and row["bita"] == str(bits) and row["popunjenost"] == "1"]
        measured.append(statistics.mean(values))
    expected = [51.14, 44.15, 37.92, 31.85]
    positions = list(range(1, 5))
    width = 0.36
    figure, axes = plt.subplots(figsize=(7.2, 4.4))
    first = axes.bar([position - width / 2 - 0.01 for position in positions], measured, width, color=BLUE, label="izmereno, prosek 24 slike")
    second = axes.bar([position + width / 2 + 0.01 for position in positions], expected, width, color=ORANGE, label="teorijska vrednost")
    axes.bar_label(first, fmt="%.2f", fontsize=8, padding=2)
    axes.bar_label(second, fmt="%.2f", fontsize=8, padding=2)
    axes.set_xticks(positions)
    axes.set_xlabel("broj bitova po uzorku")
    axes.set_ylabel("PSNR (dB)")
    axes.set_title("Kvalitet stego slike pri punom kapacitetu")
    axes.set_ylim(0, 60)
    axes.legend(frameon=False, fontsize=9)
    style_axes(axes)
    axes.grid(False, axis="x")
    save_figure(figure, folder, "psnr_bitovi.png")


# verovatnoca duz slike za primere
def plot_scan_curves(folder):
    curves = [
        ("kriva_cista.csv", "čista slika", GRAY, ":"),
        ("kriva_zamena_sekvencijalno_25.csv", "zamena, sekvencijalno, 25 %", BLUE, "-"),
        ("kriva_zamena_sekvencijalno_50.csv", "zamena, sekvencijalno, 50 %", ORANGE, "--"),
        ("kriva_zamena_lozinka_50.csv", "zamena, raspored iz lozinke, 50 %", AQUA, "-."),
    ]
    figure, axes = plt.subplots(figsize=(7.2, 4.4))
    for name, label, color, line in curves:
        path = folder / name
        if not path.exists():
            continue
        with open(path, newline="") as source:
            points = list(csv.DictReader(source))
        parts = [100 * float(point["deo_slike"]) for point in points]
        values = [float(point["verovatnoca"]) for point in points]
        axes.plot(parts, values, color=color, linestyle=line, linewidth=2, label=label)
    axes.set_xlabel("analiziran deo slike od početka (%)")
    axes.set_ylabel("verovatnoća ugrađivanja")
    axes.set_title("Hi-kvadrat napad duž slike")
    axes.set_xlim(0, 100)
    axes.set_ylim(-0.03, 1.05)
    axes.legend(frameon=False, fontsize=9, loc="center right")
    style_axes(axes)
    save_figure(figure, folder, "hi2_kriva.png")


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).parent / "results"
    rows = load_rows(folder / "rezultati.csv")
    plot_estimates(rows, "rs_procena", "RS analiza, procena dužine poruke", folder, "rs_procena.png")
    plot_estimates(rows, "hi2_procena", "Hi-kvadrat napad, procena popunjenosti", folder, "hi2_procena.png")
    plot_auc(rows, folder)
    plot_psnr(rows, folder)
    plot_scan_curves(folder)


if __name__ == "__main__":
    main()
