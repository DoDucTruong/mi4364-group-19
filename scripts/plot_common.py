"""Tiện ích dùng chung để đọc CSV và bố trí biểu đồ cho các script."""

import csv
import math
import re
from pathlib import Path

import matplotlib.pyplot as plt


REQUIRED_COLUMNS = {
    "problem",
    "algorithm",
    "configuration",
    "size",
    "threads",
    "median_seconds",
    "min_seconds",
    "max_seconds",
    "speedup",
    "efficiency",
}


def load_rows(path, expected_problem):
    with path.open(newline="", encoding="utf-8-sig") as source:
        reader = csv.DictReader(source)
        if not reader.fieldnames or not REQUIRED_COLUMNS.issubset(reader.fieldnames):
            raise ValueError(f"{path} does not use the shared benchmark CSV schema")
        rows = list(reader)

    rows = [row for row in rows if row["problem"] == expected_problem]
    if not rows:
        raise ValueError(f"{path} contains no rows for problem={expected_problem}")

    for row in rows:
        try:
            row["size"] = int(row["size"])
            row["threads"] = int(row["threads"])
            for column in (
                "median_seconds",
                "min_seconds",
                "max_seconds",
                "speedup",
                "efficiency",
            ):
                row[column] = float(row[column])
        except (TypeError, ValueError) as error:
            raise ValueError(f"invalid numeric field in CSV row: {row}") from error

        if row["size"] <= 0 or row["threads"] <= 0:
            raise ValueError(f"size and threads must be positive: {row}")
        if not all(
            math.isfinite(row[column])
            for column in (
                "median_seconds",
                "min_seconds",
                "max_seconds",
                "speedup",
                "efficiency",
            )
        ):
            raise ValueError(f"CSV measurements must be finite: {row}")
        if not (
            0.0 <= row["min_seconds"] <= row["median_seconds"]
            <= row["max_seconds"]
        ):
            raise ValueError(f"invalid min/median/max values: {row}")

    return rows


def display_name(algorithm, labels):
    if algorithm in labels:
        return labels[algorithm]
    return re.sub(r"[_-]+", " ", algorithm).title()


def series_name(algorithm, configuration, labels):
    name = display_name(algorithm, labels)
    if configuration:
        return f"{name} ({configuration})"
    return name


def format_size(size):
    exponent = round(math.log10(size))
    if 10**exponent == size:
        return f"$10^{{{exponent}}}$"
    return f"{size:,}"


def plot_group(rows, output_path, figure_title, labels):
    groups = {}
    seen = set()
    for row in rows:
        key = (row["algorithm"], row["configuration"], row["threads"])
        if key in seen:
            raise ValueError(
                "each algorithm/configuration/thread pair must have one "
                "aggregated CSV row; "
                f"duplicate {key}"
            )
        seen.add(key)
        groups.setdefault((row["algorithm"], row["configuration"]), []).append(row)

    figure, axes = plt.subplots(1, 3, figsize=(16, 4.5))
    figure.suptitle(figure_title)

    all_threads = sorted({row["threads"] for row in rows})
    for (algorithm, configuration), samples in groups.items():
        samples.sort(key=lambda row: row["threads"])
        threads = [row["threads"] for row in samples]
        label = series_name(algorithm, configuration, labels)
        marker = "s" if algorithm in {"sequential", "serial"} else "o"
        zorder = 4 if marker == "s" else 3
        axes[0].plot(
            threads,
            [row["median_seconds"] for row in samples],
            marker=marker,
            zorder=zorder,
            label=label,
        )
        axes[1].plot(
            threads,
            [row["speedup"] for row in samples],
            marker=marker,
            zorder=zorder,
            label=label,
        )
        axes[2].plot(
            threads,
            [row["efficiency"] for row in samples],
            marker=marker,
            zorder=zorder,
            label=label,
        )

    axes[0].set_title("Execution Time")
    axes[0].set_ylabel("Time (s)")
    axes[1].set_title("Speedup")
    axes[1].set_ylabel("Speedup")
    speedup_upper = max(
        1.5,
        math.ceil(max(row["speedup"] for row in rows) * 2.2) / 2,
    )
    ideal_end = min(float(max(all_threads)), speedup_upper)
    axes[1].plot(
        [1, ideal_end],
        [1, ideal_end],
        linestyle="--",
        color="green",
        label="Ideal",
    )
    axes[1].set_ylim(0, speedup_upper)
    axes[2].set_title("Efficiency")
    axes[2].set_ylabel("Efficiency")

    for axis in axes:
        axis.set_xlabel("Threads")
        axis.set_xticks(all_threads)
        axis.grid(True)
        axis.legend()

    figure.tight_layout()
    figure.savefig(output_path, dpi=160)
    plt.close(figure)


def plot_all(rows, output_dir, title, labels):
    output_dir.mkdir(parents=True, exist_ok=True)
    groups = {}
    for row in rows:
        groups.setdefault(row["size"], []).append(row)

    paths = []
    for size, group in sorted(groups.items()):
        output_path = output_dir / f"{title.lower().replace(' ', '_')}_n{size}.png"
        plot_group(group, output_path, f"{title}: n={format_size(size)}", labels)
        paths.append(output_path)
    return paths
