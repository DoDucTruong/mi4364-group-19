#!/usr/bin/env python3
"""Vẽ biểu đồ benchmark sàng số nguyên tố từ dữ liệu CSV."""

import argparse
import sys
from pathlib import Path

from plot_common import load_rows, plot_all

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, default=Path("results/sieve.csv"))
    parser.add_argument(
        "--output-dir", type=Path, default=Path("results/plots/sieve")
    )
    args = parser.parse_args()

    rows = load_rows(args.input, "sieve")
    labels = {
        "trial_division": "Trial Division",
        "segmented_sieve": "Segmented Sieve",
    }
    paths = plot_all(rows, args.output_dir, "Sieve", labels)
    for path in paths:
        print(path)


if __name__ == "__main__":
    main()
