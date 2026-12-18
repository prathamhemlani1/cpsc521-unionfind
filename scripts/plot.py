#!/usr/bin/env python3
"""Plot a benchmark CSV from scripts/bench.sh.

    python3 scripts/plot.py                       # newest results/bench_*.csv
    python3 scripts/plot.py results/bench_X.csv   # a specific file

Writes, next to the CSV:
    <name>_speedup.png   speedup over sequential SeqUF vs threads, one panel per graph
    <name>_time.png      wall time vs threads (log-log), one panel per graph
    <name>_summary.csv   median seconds and speedup for every configuration
Each value is the median over reps. Speedup = median(seq) / median(parallel).
"""
import glob
import os
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import matplotlib.ticker as ticker
import pandas as pd

# Categorical colours by Find variant, fixed order (validated palette slots 1-4).
ALGO_COLOR = {"none": "#257de0", "split": "#f47230", "halve": "#00b894", "improved": "#f2a600"}
ALGO_LABEL = {"none": "no compaction", "split": "splitting", "halve": "halving",
              "improved": "improved compaction"}
ALGO_MARKER = {"none": "o", "split": "s", "halve": "^", "improved": "D"}
BACKEND_STYLE = {"omp": "-", "parlay": "--"}
BACKEND_LABEL = {"omp": "OpenMP", "parlay": "ParlayLib"}
TEXT = "#191919"
TEXT_2 = "#666666"
GRID = "#e6e6e6"
GRAPH_TITLE = {
    "gnm": "Random G(n, m)",
    "rmat": "R-MAT (power law)",
    "grid": "2D grid",
    "tree": "Random tree",
    "star": "Star",
}


def load(path):
    df = pd.read_csv(path)
    med = (df.groupby(["graph", "n", "m", "backend", "algo", "threads"], as_index=False)["seconds"]
             .median())
    seq = (med[med.algo == "seq"].groupby("graph")["seconds"].min().rename("seq_seconds"))
    par = med[med.algo != "seq"].merge(seq, on="graph", how="left")
    par["speedup"] = par["seq_seconds"] / par["seconds"]
    return med, par


def style_axes(ax):
    ax.grid(True, color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)
    for side in ("top", "right"):
        ax.spines[side].set_visible(False)
    for side in ("left", "bottom"):
        ax.spines[side].set_color("#bbbbbb")
    ax.tick_params(colors=TEXT_2, labelsize=9)
    ax.xaxis.label.set_color(TEXT_2)
    ax.yaxis.label.set_color(TEXT_2)


def mark_hardware(ax, max_threads):
    # thetis: 2 sockets x 16 cores; CPUs alternate sockets (even = socket 0,
    # odd = socket 1) and CPUs 32-63 are hyperthread twins of 0-31. Threads
    # are pinned in order, so both sockets are in use from 2 threads, and
    # beyond 32 threads they start sharing physical cores.
    for x, label in ((32, "hyperthreads"),):
        if x < max_threads:
            ax.axvline(x, color="#bbbbbb", linewidth=1, linestyle=":")
            ax.text(x, 1.0, " " + label, transform=ax.get_xaxis_transform(),
                    fontsize=7.5, color=TEXT_2, va="top", ha="left")


def panels(n):
    cols = 2 if n > 1 else 1
    rows = (n + cols - 1) // cols
    fig, axes = plt.subplots(rows, cols, figsize=(5.2 * cols, 3.9 * rows), squeeze=False)
    for ax in axes.flat[n:]:
        ax.set_visible(False)
    return fig, list(axes.flat)


def plot_lines(ax, d, ycol):
    backends = sorted(d.backend.unique(), key=lambda b: list(BACKEND_STYLE).index(b))
    for algo in ALGO_COLOR:          # legend columns group by Find variant
        for be in backends:
            s = d[(d.backend == be) & (d.algo == algo)].sort_values("threads")
            if s.empty:
                continue
            ax.plot(s.threads, s[ycol], color=ALGO_COLOR[algo], linestyle=BACKEND_STYLE[be],
                    linewidth=2, marker=ALGO_MARKER[algo], markersize=5,
                    markeredgecolor="white", markeredgewidth=1,
                    label=f"{ALGO_LABEL[algo]} ({BACKEND_LABEL[be]})")


def title(ax, g, d):
    n, m = int(d.n.iloc[0]), int(d.m.iloc[0])
    ax.set_title(f"{GRAPH_TITLE.get(g, g)}   n={n/1e6:.1f}M, m={m/1e6:.1f}M",
                 fontsize=10, color=TEXT, loc="left")


def legend(fig, axes):
    h, l = axes[0].get_legend_handles_labels()
    n_algos = len({lab.split(" (")[0] for lab in l})   # one column per Find variant
    fig.legend(h, l, loc="lower center", ncol=max(1, n_algos), frameon=False,
               fontsize=8.5, labelcolor=TEXT)


def main():
    if len(sys.argv) > 1:
        path = sys.argv[1]
    else:
        files = sorted(f for f in glob.glob("results/bench_*.csv")
                       if not f.endswith("_summary.csv"))
        if not files:
            sys.exit("no results/bench_*.csv found")
        path = files[-1]
    base = os.path.splitext(path)[0]
    med, par = load(path)
    graphs = [g for g in GRAPH_TITLE if g in set(par.graph)] + \
             sorted(set(par.graph) - set(GRAPH_TITLE))
    max_t = int(par.threads.max())

    # 1. Speedup over the sequential baseline.
    fig, axes = panels(len(graphs))
    for ax, g in zip(axes, graphs):
        d = par[par.graph == g]
        plot_lines(ax, d, "speedup")
        ax.axhline(1.0, color=TEXT_2, linewidth=1)
        ax.text(0.99, 1.0, "sequential", color=TEXT_2, fontsize=7.5, va="bottom", ha="right",
                transform=ax.get_yaxis_transform())
        mark_hardware(ax, max_t)
        ax.set_xlabel("threads")
        ax.set_ylabel("speedup over sequential")
        ax.set_xlim(0, max_t + 2)
        ax.set_ylim(bottom=0)
        title(ax, g, d)
        style_axes(ax)
    legend(fig, list(axes))
    fig.tight_layout(rect=(0, 0.07, 1, 1))
    fig.savefig(base + "_speedup.png", dpi=160)
    plt.close(fig)

    # 2. Wall time, log-log.
    fig, axes = panels(len(graphs))
    for ax, g in zip(axes, graphs):
        d = par[par.graph == g]
        plot_lines(ax, d, "seconds")
        seq_s = d.seq_seconds.iloc[0]
        if pd.notna(seq_s):
            ax.axhline(seq_s, color=TEXT_2, linewidth=1)
            ax.text(0.99, seq_s, "sequential", color=TEXT_2, fontsize=7.5, va="bottom", ha="right",
                    transform=ax.get_yaxis_transform())
        ax.set_xscale("log", base=2)
        ax.set_yscale("log")
        ts = sorted(d.threads.unique())
        ax.set_xticks(ts)
        ax.set_xticklabels([str(t) for t in ts])
        ax.xaxis.set_minor_locator(ticker.NullLocator())
        ax.yaxis.set_major_formatter(ticker.FuncFormatter(lambda y, _: f"{y:g}"))
        ax.yaxis.set_minor_formatter(ticker.NullFormatter())
        ax.set_xlabel("threads")
        ax.set_ylabel("seconds (median)")
        title(ax, g, d)
        style_axes(ax)
    legend(fig, list(axes))
    fig.tight_layout(rect=(0, 0.07, 1, 1))
    fig.savefig(base + "_time.png", dpi=160)
    plt.close(fig)

    # 3. Improved vs halving (only if both were run): time(halve) / time(improved).
    if {"improved", "halve"} <= set(par.algo):
        piv = par.pivot_table(index=["graph", "backend", "threads"], columns="algo",
                              values="seconds")
        piv["ratio"] = piv["halve"] / piv["improved"]
        piv = piv.reset_index()
        fig, axes = panels(len(graphs))
        for ax, g in zip(axes, graphs):
            d = piv[piv.graph == g]
            for be in sorted(d.backend.unique(), key=lambda b: list(BACKEND_STYLE).index(b)):
                sd = d[d.backend == be].sort_values("threads")
                ax.plot(sd.threads, sd.ratio, color=ALGO_COLOR["improved"],
                        linestyle=BACKEND_STYLE[be], linewidth=2, marker=ALGO_MARKER["improved"],
                        markersize=5, markeredgecolor="white", markeredgewidth=1,
                        label=BACKEND_LABEL[be])
            ax.axhline(1.0, color=TEXT_2, linewidth=1)
            mark_hardware(ax, max_t)
            ax.set_xlabel("threads")
            ax.set_ylabel("halving time / improved time")
            ax.set_xlim(0, max_t + 2)
            ax.set_ylim(bottom=0)
            title(ax, g, par[par.graph == g])
            style_axes(ax)
        h, l = axes[0].get_legend_handles_labels()
        fig.legend(h, l, loc="lower center", ncol=len(l), frameon=False, fontsize=8.5,
                   labelcolor=TEXT, title="grey line = same speed as halving; above it, improved compaction is faster",
                   title_fontsize=8.5)
        fig.tight_layout(rect=(0, 0.09, 1, 1))
        fig.savefig(base + "_improved_vs_halving.png", dpi=160)
        plt.close(fig)

    # 4. Summary table.
    out = par[["graph", "n", "m", "backend", "algo", "threads", "seconds", "seq_seconds", "speedup"]]
    out = out.sort_values(["graph", "backend", "algo", "threads"])
    out.to_csv(base + "_summary.csv", index=False, float_format="%.6f")

    ranked = out.dropna(subset=["speedup"])
    best = ranked.loc[ranked.groupby("graph")["speedup"].idxmax()] if not ranked.empty else ranked
    print(f"read {path}")
    for _, r in best.iterrows():
        print(f"  {r.graph:5s} best speedup {r.speedup:5.2f}x  "
              f"({r.algo}, {r.backend}, {int(r.threads)} threads; seq {r.seq_seconds:.3f}s)")
    print(f"wrote {base}_speedup.png, {base}_time.png, {base}_summary.csv")


if __name__ == "__main__":
    main()
