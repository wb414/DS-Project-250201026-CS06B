"""Create OrbitSlot report figures from a benchmark summary CSV.

Usage: python benchmarks/plot_results.py benchmarks/results_<timestamp>_summary.csv
Requires matplotlib. The C++ project itself has no Python dependency.
"""
import argparse
import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import FuncFormatter, LogLocator, NullFormatter

SIZES = [10000, 25000, 50000, 100000]
SERIES = [
    ("LinkedList", "Singly linked list", "#B45309", "o", "-"),
    ("SortedArray", "Sorted dynamic array", "#2563A6", "s", "--"),
    ("IntervalTree", "AVL interval tree", "#087F72", "^", "-."),
]

plt.rcParams.update({
    "font.family": "DejaVu Sans", "font.size": 11,
    "axes.labelsize": 11, "axes.titlesize": 15,
    "axes.titleweight": "bold", "axes.spines.top": False,
    "axes.spines.right": False, "axes.edgecolor": "#94A3B8",
    "axes.labelcolor": "#25364A", "xtick.color": "#25364A",
    "ytick.color": "#25364A", "text.color": "#25364A",
    "legend.frameon": False, "figure.facecolor": "white",
    "savefig.facecolor": "white", "axes.axisbelow": True,
})

def read_summary(path):
    with path.open(newline="", encoding="utf-8-sig") as f:
        items = list(csv.DictReader(f))
    values = {(r["structure"], int(r["n"])): r for r in items}
    expected = {(key, n) for key, *_ in SERIES for n in SIZES}
    if len(items) != 12 or set(values) != expected:
        raise ValueError("Expected exactly 12 unique size/structure combinations.")
    for r in items:
        if int(r["trials"]) != 3 or int(r["matched_per_trial"]) != 10000:
            raise ValueError("Expected three successful 10,000-operation trials.")
    return values

def fmt(v, _=None):
    return f"{v:,.0f}" if v >= 1 else f"{v:g}"

def save(fig, output, filename, note):
    fig.text(0.075, 0.022, note, fontsize=8.7, color="#475569", va="bottom")
    fig.savefig(output / (filename + ".png"), dpi=260, bbox_inches="tight", pad_inches=0.16)
    fig.savefig(output / (filename + ".pdf"), bbox_inches="tight", pad_inches=0.16)
    plt.close(fig)

def chart(data, output, field, title, ylabel, filename, note, log=False,
          ranges=False, ylim=None):
    fig, ax = plt.subplots(figsize=(8.7, 4.7))
    fig.subplots_adjust(left=.13, right=.97, top=.78, bottom=.20)
    ax.set_title(title, loc="left", pad=40)
    for name, label, color, marker, style in SERIES:
        rows = [data[name, n] for n in SIZES]
        y = [float(r[field]) for r in rows]
        ax.plot(SIZES, y, marker=marker, linestyle=style, linewidth=2,
                markersize=7, label=label, color=color)
        if ranges:
            low = [float(r["mixed_wall_ms_min"]) for r in rows]
            high = [float(r["mixed_wall_ms_max"]) for r in rows]
            ax.errorbar(SIZES, y, yerr=[[a-b for a,b in zip(y,low)],
                                        [a-b for a,b in zip(high,y)]],
                        fmt="none", ecolor=color, alpha=.65, lw=1.15, capsize=4)
    ax.set_xticks(SIZES, [f"{n:,}" for n in SIZES])
    ax.set_xlim(4000, 106000)
    ax.set_xlabel("Initial contact records (N)", labelpad=9)
    ax.set_ylabel(ylabel)
    if log:
        ax.set_yscale("log")
        ax.yaxis.set_major_locator(LogLocator(base=10))
        ax.yaxis.set_major_formatter(FuncFormatter(fmt))
        ax.yaxis.set_minor_formatter(NullFormatter())
    if ylim: ax.set_ylim(*ylim)
    ax.grid(axis="y", color="#DCE3EA", linewidth=.8)
    ax.legend(loc="lower left", bbox_to_anchor=(0, 1.015), ncol=3,
              borderaxespad=0, fontsize=9.5, columnspacing=1.3)
    save(fig, output, filename, note)

def operation_chart(data, output):
    op = [("search_ms_median","Exact search (2,500)"),
          ("conflict_ms_median","Conflict (3,500)"),
          ("insert_ms_median","Insert (2,000)"),
          ("cancel_ms_median","Cancel (2,000)")]
    fig, ax = plt.subplots(figsize=(8.7, 4.9))
    fig.subplots_adjust(left=.25, right=.98, top=.79, bottom=.23)
    ax.set_title("Operation timings at N = 100,000", loc="left", pad=40)
    for i, (name, label, color, marker, style) in enumerate(SERIES):
        for j, (field, _) in enumerate(op):
            x = float(data[name, 100000][field])
            y = j + (i-1)*.21
            if x > 0:
                ax.plot(x, y, marker=marker, linestyle="none", markersize=8,
                        color=color, label=label if j==0 else None)
            else:
                # Zero cannot be placed on a logarithmic scale.
                ax.text(.13, y, "below resolution", color=color, fontsize=8)
    ax.set_xscale("log")
    ax.set_xlim(.1, 10000)
    ax.xaxis.set_major_formatter(FuncFormatter(fmt))
    ax.xaxis.set_minor_formatter(NullFormatter())
    ax.set_ylim(-.55, 3.55)
    ax.set_yticks(range(4), [label for _,label in op])
    ax.invert_yaxis()
    ax.set_xlabel("Accumulated time per operation type (ms, log scale)", labelpad=9)
    ax.grid(axis="x", color="#DCE3EA", linewidth=.8)
    ax.legend(loc="lower left", bbox_to_anchor=(0, 1.015), ncol=3,
              borderaxespad=0, fontsize=9.5, columnspacing=1.3)
    save(fig, output, "04_operation_timings_100k",
         "Median of three trials. Sub-millisecond individual calls may be quantized by the timer.\n"
         "The plot compares totals within each operation type; the operation counts differ by type.")

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("summary", type=Path)
    p.add_argument("--output", type=Path, default=Path(__file__).resolve().parent/"plots")
    args = p.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    data = read_summary(args.summary)
    chart(data, args.output, "mixed_wall_ms_median", "Mixed workload execution time",
          "Elapsed time (ms, log scale)", "01_mixed_execution_time",
          "10,000 mixed operations per trial. Markers show medians; whiskers show min–max of three trials.\n"
          "Bulk loading is excluded. Lower elapsed time is better.", log=True, ranges=True)
    chart(data, args.output, "peak_ram_mb_median", "Peak process RAM",
          "Peak resident memory (MB)", "02_peak_ram",
          "Median of three fresh worker processes. MB = 1,000,000 bytes.\n"
          "Includes runtime, input, workload and temporary allocations, as well as the data structure.", ylim=(0, max(14, max(float(r["peak_ram_mb_median"]) for r in data.values()) * 1.12)))
    chart(data, args.output, "build_ms_median", "Initial bulk-load time",
          "Build time (ms)", "03_build_time",
          "Median of three trials. Includes structure construction and its own validation or sorting.\n"
          "CSV parsing and independent reference generation are excluded.", ylim=(0, max(float(r["build_ms_median"]) for r in data.values()) * 1.15))
    operation_chart(data, args.output)
    print(f"Figures saved in {args.output}")

if __name__ == "__main__":
    main()
