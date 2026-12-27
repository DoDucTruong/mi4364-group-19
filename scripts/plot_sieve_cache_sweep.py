#!/usr/bin/env python3
"""Vẽ biểu đồ đường cong chữ U theo kích thước đoạn và các biên Cache L1d/L2/L3 (i5-12400F)."""

import argparse
import sys
from pathlib import Path

import matplotlib.pyplot as plt
from plot_common import format_size, load_rows

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8")

# Các biên phần cứng của Intel Core i5-12400F (6 nhân / 12 luồng)
CACHE_MARKS = [
    (24 * 1024, "L1d/2\n(24 KiB)", "#2e7d32"),
    (48 * 1024, "L1d\n(48 KiB)", "#1b5e20"),
    (640 * 1024, "L2/2\n(640 KiB)", "#ef6c00"),
    (1280 * 1024, "L2\n(1,25 MiB)", "#d84315"),
    (1536 * 1024, "L3/12\n(1,5 MiB)", "#c62828"),
    (3072 * 1024, "L3/6\n(3 MiB)", "#880e4f"),
]


def parse_seg(cfg):
    kv = dict(item.split("=", 1) for item in cfg.split(";") if "=" in item)
    return int(kv["segment_bytes"])


def fmt_bytes(b):
    if b >= 1024 * 1024:
        val = b / (1024 * 1024)
        return f"{int(val)}M" if val.is_integer() else f"{val:g}M"
    return f"{b // 1024}K"


def plot_ucurve(csv_path, out_path):
    rows = load_rows(csv_path, "sieve")
    size = rows[0]["size"]
    seq = sorted((parse_seg(r["configuration"]), r) for r in rows if r["algorithm"] == "segmented_sieve")
    par_by_t = {}
    for r in rows:
        if r["algorithm"] == "parallel_sieve":
            par_by_t.setdefault(r["threads"], []).append((parse_seg(r["configuration"]), r))
    for t in par_by_t:
        par_by_t[t].sort(key=lambda x: x[0])

    all_segs = sorted({s for s, _ in seq})
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(16.5, 5.6))
    fig.suptitle(f"Khảo sát mịn ảnh hưởng kích thước đoạn theo biên Cache L1d/L2/L3 — i5-12400F (N = {format_size(size)})",
                 fontsize=13)
    fig.text(0.5, 0.94,
             "L1d/2, L2/2, L3/12 và L3/6 là mốc dung lượng bình quân tham khảo theo số luồng, không phải phân vùng phần cứng cố định.",
             ha="center", va="top", fontsize=9, color="#555555")

    # Trái: Thời gian thực thi (thang log-log để thấy rõ đáy chữ U và cú gãy L2/L3)
    sx, sy = [s for s, _ in seq], [r["median_seconds"] for _, r in seq]
    ax1.plot(sx, sy, marker="s", linewidth=2.2, color="#dd8452", label="Tuần tự (1 luồng)", zorder=4)

    styles = {
        1: ("#999999", "--", "o", "Song song (1 luồng)"),
        6: ("#4c72b0", "-", "^", "Song song (6 luồng — 6 nhân)"),
        12: ("#2ca02c", "-", "o", "Song song (12 luồng — tối đa HT)"),
    }
    for t in sorted(par_by_t):
        if t == 1:
            continue  # trùng sát đường tuần tự, giữ biểu đồ sạch
        pts = par_by_t[t]
        px = [s for s, _ in pts]
        py = [r["median_seconds"] for _, r in pts]
        sp = [r["speedup"] for _, r in pts]
        col, ls, mk, lbl = styles.get(t, ("#333333", "-", "o", f"Song song ({t} luồng)"))
        ax1.plot(px, py, marker=mk, linestyle=ls, linewidth=2.2, color=col, label=lbl, zorder=5)
        ax2.plot(px, sp, marker=mk, linestyle=ls, linewidth=2.2, color=col, label=lbl, zorder=5)

    # Đánh dấu điểm đáy 1T và 12T trên ax1
    best_seq = min(seq, key=lambda x: x[1]["median_seconds"])
    ax1.annotate(f"Đáy 1T: {fmt_bytes(best_seq[0])}\n({best_seq[1]['median_seconds']:.3g}s)",
                 xy=(best_seq[0], best_seq[1]["median_seconds"]),
                 xytext=(best_seq[0] * 0.42, best_seq[1]["median_seconds"] * 0.52),
                 arrowprops=dict(arrowstyle="->", color="#b35900", lw=1.1),
                 fontsize=8.5, color="#b35900", ha="center")

    if 12 in par_by_t:
        best_12 = min(par_by_t[12], key=lambda x: x[1]["median_seconds"])
        ax1.annotate(f"Đáy 12T: {fmt_bytes(best_12[0])}\n({best_12[1]['median_seconds']:.3g}s)",
                     xy=(best_12[0], best_12[1]["median_seconds"]),
                     xytext=(best_12[0] * 0.42, best_12[1]["median_seconds"] * 0.62),
                     arrowprops=dict(arrowstyle="->", color="#1b5e20", lw=1.1),
                     fontsize=8.5, color="#1b5e20", ha="center")

    # Vẽ đường biên Cache thẳng đứng cho cả hai đồ thị
    ax1.set_xscale("log", base=2)
    ax1.set_yscale("log")
    ax2.set_xscale("log", base=2)

    y1_lo, y1_hi = ax1.get_ylim()
    ax1.set_ylim(y1_lo * 0.50, y1_hi * 2.4)
    y1_lo_new, y1_top = ax1.get_ylim()

    y2_hi = max(10.0, max(r["speedup"] for t in par_by_t if t > 1 for _, r in par_by_t[t]) * 1.18)
    ax2.set_ylim(0, y2_hi)
    ax2.axhline(1.0, color="#666666", linestyle=":", linewidth=1.2, label="Mốc tuần tự (1,0×)")

    for i, (pos, txt, col) in enumerate(CACHE_MARKS):
        if all_segs[0] <= pos <= all_segs[-1]:
            ax1.axvline(pos, color=col, linestyle="--", linewidth=1.0, alpha=0.65, zorder=2)
            ax2.axvline(pos, color=col, linestyle="--", linewidth=1.0, alpha=0.65, zorder=2)
            frac = 0.03 if i % 2 == 0 else 0.16
            y1_pos = y1_top * ((y1_lo_new / y1_top) ** frac)
            ax1.text(pos, y1_pos, txt, color=col, fontsize=7.5, ha="center", va="top",
                     bbox=dict(boxstyle="round,pad=0.15", fc="white", ec="none", alpha=0.82))
            y2_pos = y2_hi * (0.97 if i % 2 == 0 else 0.85)
            ax2.text(pos, y2_pos, txt, color=col, fontsize=7.5, ha="center", va="top",
                     bbox=dict(boxstyle="round,pad=0.15", fc="white", ec="none", alpha=0.82))

    # Chọn các mốc X dễ đọc không chồng nhãn
    tick_segs = [s for s in all_segs if s in {
        4096, 8192, 16384, 24576, 32768, 49152, 65536, 131072,
        262144, 655360, 1310720, 2097152, 4194304, 8388608
    }]
    for ax, title, yl in (
        (ax1, "Thời gian thực thi trung vị (thang log)", "Thời gian trung vị (s)"),
        (ax2, "Hệ số tăng tốc theo kích thước đoạn", "Hệ số tăng tốc (so với tuần tự cùng S)"),
    ):
        ax.set_xticks(tick_segs)
        ax.set_xticklabels([fmt_bytes(v) for v in tick_segs], rotation=35, ha="right", fontsize=8.5)
        ax.set(xlabel="Kích thước đoạn segment_bytes (thang log₂)", ylabel=yl, title=title)
        ax.spines["top"].set_visible(False)
        ax.spines["right"].set_visible(False)
        ax.grid(True, which="major", linestyle="--", alpha=0.35, zorder=0)
        ax.legend(loc="lower left" if ax is ax2 else "lower right", framealpha=0.92, fontsize=8.5)

    fig.tight_layout(rect=(0, 0, 1, 0.90))
    out_path.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(out_path, dpi=170)
    plt.close(fig)
    print(out_path)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--input", type=Path, required=True)
    p.add_argument("--output", type=Path, required=True)
    args = p.parse_args()
    plot_ucurve(args.input, args.output)


if __name__ == "__main__":
    main()
