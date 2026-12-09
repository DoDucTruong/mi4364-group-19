#!/usr/bin/env python3
"""Vẽ các biểu đồ tiếng Việt cho thực nghiệm bài toán sàng số nguyên tố."""

import argparse
import math
import sys
from pathlib import Path

import matplotlib.pyplot as plt
from plot_common import format_size, load_rows

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8")

SCHED_ORDER = {"static_block": 0, "static_cyclic": 1, "dynamic": 2}
ALGO_COLORS = {
    "basic_sieve": "#4c72b0",
    "segmented_sieve": "#dd8452",
    "parallel_sieve": "#55a868",
}


def parse_cfg(cfg):
    kv = dict(item.split("=", 1) for item in cfg.split(";") if "=" in item)
    return int(kv["segment_bytes"]), kv.get("schedule", ""), int(kv.get("chunk", 0))


def fmt_bytes(b):
    if b % (1024 * 1024) == 0:
        return f"{b // (1024 * 1024)} MiB"
    return f"{b // 1024} KiB" if b % 1024 == 0 else f"{b} B"


def sched_label(sched, chunk, short=False):
    name = sched.replace("_", " ").title()
    if sched == "dynamic":
        return f"Dynamic c={chunk}" if short else f"Dynamic (chunk={chunk})"
    return name


def pick_best_parallel(srows):
    par = [r for r in srows if r["algorithm"] == "parallel_sieve"]
    if not par:
        return None
    max_t = max(r["threads"] for r in par)
    return min((r for r in par if r["threads"] == max_t), key=lambda r: r["median_seconds"])


def style_axes(ax, hide_top_right=False):
    if hide_top_right:
        ax.spines["top"].set_visible(False)
        ax.spines["right"].set_visible(False)
    ax.grid(True, axis="y" if hide_top_right else "both", linestyle="--", alpha=0.35, zorder=0)


def plot_overview(rows, output_dir, size):
    best = pick_best_parallel(rows)
    if not best:
        return []
    b_seg, b_sched, b_chunk = parse_cfg(best["configuration"])
    seg_row = next((r for r in rows if r["algorithm"] == "segmented_sieve"
                    and parse_cfg(r["configuration"])[0] == b_seg), None)
    par_rows = sorted((r for r in rows if r["algorithm"] == "parallel_sieve"
                       and r["configuration"] == best["configuration"]),
                      key=lambda r: r["threads"])
    all_t = [r["threads"] for r in par_rows]

    fig, axes = plt.subplots(1, 3, figsize=(16, 4.6))
    fig.suptitle(f"Tổng quan hiệu năng sàng song song (N = {format_size(size)})")

    par_lbl = f"Song song ({fmt_bytes(b_seg)}, {sched_label(b_sched, b_chunk, short=True)})"
    if seg_row:
        seg_lbl = f"Phân đoạn tuần tự ({fmt_bytes(b_seg)})"
        for ax, col in zip(axes, ("median_seconds", "speedup", "efficiency")):
            ax.plot([1], [seg_row[col]], marker="s", markersize=7, color=ALGO_COLORS["segmented_sieve"],
                    zorder=4, label=seg_lbl)

    for ax, col in zip(axes, ("median_seconds", "speedup", "efficiency")):
        ax.plot(all_t, [r[col] for r in par_rows], marker="o", linewidth=2,
                color=ALGO_COLORS["parallel_sieve"], zorder=3, label=par_lbl)

    sp_top = max(1.5, math.ceil(max(r["speedup"] for r in par_rows) * 2.2) / 2)
    end = min(float(max(all_t)), sp_top)
    axes[1].plot([1, end], [1, end], linestyle="--", color="#2e7d32", label="Lý tưởng")
    axes[1].set_ylim(0, sp_top)

    for ax, title, yl in zip(axes,
                             ("Thời gian thực thi", "Hệ số tăng tốc", "Hiệu suất song song"),
                             ("Thời gian trung vị (s)", "Hệ số tăng tốc", "Hiệu suất")):
        ax.set(title=title, xlabel="Số luồng", ylabel=yl, xticks=all_t)
        style_axes(ax)
        ax.legend(framealpha=0.9)

    fig.tight_layout()
    path = output_dir / f"sieve_n{size}.png"
    fig.savefig(path, dpi=160)
    plt.close(fig)
    return [path]


def plot_versions(rows, output_dir, size):
    best = pick_best_parallel(rows)
    if not best:
        return []
    b_seg, b_sched, b_chunk = parse_cfg(best["configuration"])
    items = []
    for r in rows:
        if r["algorithm"] == "basic_sieve":
            items.append(("Cơ bản\n(1 luồng)", ALGO_COLORS["basic_sieve"], r))
            break
    for r in rows:
        if r["algorithm"] == "segmented_sieve" and parse_cfg(r["configuration"])[0] == b_seg:
            items.append((f"Phân đoạn tuần tự\n({fmt_bytes(b_seg)}, 1 luồng)", ALGO_COLORS["segmented_sieve"], r))
            break
    items.append((f"Song song\n({fmt_bytes(b_seg)}, {sched_label(b_sched, b_chunk, short=True)},\n{best['threads']} luồng)",
                  ALGO_COLORS["parallel_sieve"], best))
    if len(items) < 2:
        return []

    names = [k for k, _, _ in items]
    colors = [c for _, c, _ in items]
    meds = [r["median_seconds"] for _, _, r in items]
    top = max(r["max_seconds"] for _, _, r in items)
    yerr = [[r["median_seconds"] - r["min_seconds"] for _, _, r in items],
            [r["max_seconds"] - r["median_seconds"] for _, _, r in items]]
    base_t = meds[0]

    fig, ax = plt.subplots(figsize=(8.2, 4.8))
    bars = ax.bar(range(len(items)), meds, width=0.48, color=colors, alpha=0.92, zorder=3)

    # Chỉ vẽ thanh sai số mảnh khi khoảng min-max đủ lớn để không bị nhòe trên đầu cột thấp
    for idx, (_, _, r) in enumerate(items):
        if (r["max_seconds"] - r["min_seconds"]) >= top * 0.008:
            ax.errorbar(idx, r["median_seconds"],
                        yerr=[[yerr[0][idx]], [yerr[1][idx]]],
                        fmt="none", ecolor="#333333", elinewidth=1.1,
                        capsize=3, capthick=1.1, alpha=0.8, zorder=4)

    for idx, (bar, (_, _, r)) in enumerate(zip(bars, items)):
        tag = f"{r['median_seconds']:.4g} s"
        if idx > 0 and r["median_seconds"] > 0:
            tag += f"\n({base_t / r['median_seconds']:.2f}×)"
        y_top = max(r["max_seconds"], r["median_seconds"]) + top * 0.025
        ax.text(bar.get_x() + bar.get_width() / 2, y_top, tag,
                ha="center", va="bottom", fontsize=9.5)

    ax.set_xticks(range(len(items)), names)
    ax.set_ylim(0, top * 1.22)
    ax.set(ylabel="Thời gian trung vị (s)", title=f"So sánh các phiên bản thuật toán (N = {format_size(size)})")
    style_axes(ax, hide_top_right=True)
    fig.tight_layout()
    path = output_dir / f"sieve_n{size}_versions.png"
    fig.savefig(path, dpi=160)
    plt.close(fig)
    return [path]


def plot_segment_size(rows, output_dir, size):
    par = [r for r in rows if r["algorithm"] == "parallel_sieve"]
    serial = {parse_cfg(r["configuration"])[0]: r["median_seconds"]
              for r in rows if r["algorithm"] == "segmented_sieve" and r["threads"] == 1}
    if not par:
        return []
    all_segs = sorted(serial.keys() | {parse_cfg(r["configuration"])[0] for r in par})
    paths = []

    for threads in sorted({r["threads"] for r in par}):
        series = [("Phân đoạn tuần tự", serial)] if serial else []
        groups = {}
        for r in par:
            if r["threads"] == threads:
                seg, sched, chunk = parse_cfg(r["configuration"])
                groups.setdefault((SCHED_ORDER.get(sched, 9), chunk, sched), {})[seg] = r["median_seconds"]
        for (_, chunk, sched), pts in sorted(groups.items()):
            series.append((sched_label(sched, chunk), pts))

        fig, ax = plt.subplots(figsize=(9.5, 5))
        w = 0.8 / max(1, len(series))
        xs = list(range(len(all_segs)))
        for idx, (lbl, pts) in enumerate(series):
            offs = [x - 0.4 + (idx + 0.5) * w for x in xs]
            ax.bar(offs, [pts.get(seg, 0.0) for seg in all_segs], width=w * 0.9, label=lbl, alpha=0.92, zorder=3)
        ax.set_xticks(xs, [fmt_bytes(v) for v in all_segs])
        ax.set(xlabel="Kích thước đoạn (segment_bytes)", ylabel="Thời gian trung vị (s)",
               title=f"Ảnh hưởng kích thước đoạn (N = {format_size(size)}, {threads} luồng)")
        style_axes(ax, hide_top_right=True)
        ax.legend(framealpha=0.9)
        fig.tight_layout()
        path = output_dir / f"sieve_n{size}_segment_bytes_threads{threads}.png"
        fig.savefig(path, dpi=160)
        plt.close(fig)
        paths.append(path)
    return paths


def plot_schedules(rows, output_dir, size):
    by_seg = {}
    for r in rows:
        if r["algorithm"] == "parallel_sieve":
            seg, sched, chunk = parse_cfg(r["configuration"])
            by_seg.setdefault(seg, {}).setdefault((SCHED_ORDER.get(sched, 9), chunk, sched), []).append(r)
    has_seg = any(r["algorithm"] == "segmented_sieve" for r in rows)
    sp_title = "Tăng tốc so với phân đoạn tuần tự" if has_seg else "Tăng tốc so với song song 1 luồng"
    paths = []

    for seg, series in sorted(by_seg.items()):
        fig, axes = plt.subplots(1, 3, figsize=(16, 4.6))
        fig.suptitle(f"So sánh chiến lược lập lịch (N = {format_size(size)}, đoạn {fmt_bytes(seg)})")
        all_t = sorted({r["threads"] for pts in series.values() for r in pts})
        max_sp = 1.0
        for (_, chunk, sched), pts in sorted(series.items()):
            pts.sort(key=lambda r: r["threads"])
            ts, lbl = [r["threads"] for r in pts], sched_label(sched, chunk)
            for ax, col in zip(axes, ("median_seconds", "speedup", "efficiency")):
                ax.plot(ts, [r[col] for r in pts], marker="o", label=lbl)
            max_sp = max(max_sp, max(r["speedup"] for r in pts))

        sp_top = max(1.5, math.ceil(max_sp * 2.2) / 2)
        end = min(float(max(all_t)), sp_top)
        axes[1].plot([1, end], [1, end], linestyle="--", color="#2e7d32", label="Lý tưởng")
        axes[1].set_ylim(0, sp_top)

        for ax, title, yl in zip(axes,
                                 ("Thời gian thực thi", sp_title, "Hiệu suất song song"),
                                 ("Thời gian trung vị (s)", "Hệ số tăng tốc", "Hiệu suất")):
            ax.set(title=title, xlabel="Số luồng", ylabel=yl, xticks=all_t)
            style_axes(ax)
            ax.legend(framealpha=0.9)

        fig.tight_layout()
        path = output_dir / f"sieve_n{size}_schedules_segment{seg}.png"
        fig.savefig(path, dpi=160)
        plt.close(fig)
        paths.append(path)
    return paths


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--input", type=Path, default=Path("results/sieve.csv"))
    p.add_argument("--output-dir", type=Path, default=Path("results/plots/sieve"))
    args = p.parse_args()

    args.output_dir.mkdir(parents=True, exist_ok=True)
    rows = load_rows(args.input, "sieve")
    paths = []
    for size in sorted({r["size"] for r in rows}):
        srows = [r for r in rows if r["size"] == size]
        paths.extend(plot_overview(srows, args.output_dir, size))
        paths.extend(plot_versions(srows, args.output_dir, size))
        paths.extend(plot_segment_size(srows, args.output_dir, size))
        paths.extend(plot_schedules(srows, args.output_dir, size))
    for path in paths:
        print(path)


if __name__ == "__main__":
    main()
