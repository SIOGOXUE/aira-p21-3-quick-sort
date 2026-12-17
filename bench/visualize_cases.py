#!/usr/bin/env python3
"""Visualize per-case threshold benchmark files.

Reads threshold_benchmark_cases_<element_type>_<pattern>.csv files and draws
one SVG chart per file: time (ms) versus INSERTION_SORT_THRESHOLD, one line
per array size.

Usage:
    python3 visualize_cases.py [--input-glob PATTERN] [--output-dir DIR]
                               [--metric min_ms]

No third-party packages are required: charts are written as SVG.
"""

import argparse
import csv
import math
from pathlib import Path
from xml.sax.saxutils import escape

COLORS = ["#1f77b4", "#d62728", "#2ca02c", "#9467bd", "#ff7f0e", "#17becf"]

WIDTH = 1000
HEIGHT = 600
MARGIN_LEFT = 90
MARGIN_RIGHT = 40
MARGIN_TOP = 75
MARGIN_BOTTOM = 80


def format_number(value):
    if abs(value - round(value)) < 1e-9:
        return str(int(round(value)))
    return f"{value:.3f}".rstrip("0").rstrip(".")


def nice_ticks(low, high, target=6):
    if high <= low:
        high = low + 1.0
    span = high - low
    raw_step = span / max(target, 1)
    magnitude = 10 ** math.floor(math.log10(raw_step))
    normalized = raw_step / magnitude
    if normalized <= 1.0:
        step = magnitude
    elif normalized <= 2.0:
        step = 2.0 * magnitude
    elif normalized <= 5.0:
        step = 5.0 * magnitude
    else:
        step = 10.0 * magnitude

    first = math.floor(low / step) * step
    ticks = []
    value = first
    while value <= high + step * 0.5:
        if value >= low - step * 1e-9:
            ticks.append(value)
        value += step
    return ticks


def pick_ticks(values, target=10):
    values = sorted(set(values))
    if len(values) <= target:
        return values
    step = max(1, len(values) // target)
    selected = values[::step]
    if selected[-1] != values[-1]:
        selected.append(values[-1])
    return selected


def read_rows(path):
    with path.open(newline="", encoding="utf-8") as stream:
        return list(csv.DictReader(stream))


def render_chart(element_type, pattern, sizes, thresholds, series, metric, output_path):
    width, height = WIDTH, HEIGHT
    plot_left = MARGIN_LEFT
    plot_right = width - MARGIN_RIGHT
    plot_top = MARGIN_TOP
    plot_bottom = height - MARGIN_BOTTOM
    plot_width = plot_right - plot_left
    plot_height = plot_bottom - plot_top

    x_min = min(thresholds) if min(thresholds) != 0 else 0.0
    x_max = max(thresholds)
    if x_max <= x_min:
        x_max = x_min + 1.0

    all_values = [value for values in series.values() for value in values]
    y_min = 0.0
    y_max = max(all_values) * 1.12 if all_values else 1.0
    if y_max <= y_min:
        y_max = y_min + 1.0

    def x_pos(value):
        return plot_left + (value - x_min) / (x_max - x_min) * plot_width

    def y_pos(value):
        return plot_bottom - (value - y_min) / (y_max - y_min) * plot_height

    y_ticks = nice_ticks(y_min, y_max, 6)
    x_ticks = pick_ticks(thresholds, 10)

    lines = []
    lines.append(
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" '
        f'viewBox="0 0 {width} {height}" font-family="DejaVu Sans, Arial, sans-serif">'
    )
    lines.append(f'<rect width="{width}" height="{height}" fill="#ffffff"/>')
    lines.append(
        f'<text x="{width / 2:.1f}" y="28" text-anchor="middle" font-size="19" '
        f'font-weight="bold" fill="#222">{escape(element_type)} / {escape(pattern)}: '
        f'{escape(metric)} vs INSERTION_SORT_THRESHOLD</text>'
    )
    lines.append(
        f'<text x="{width / 2:.1f}" y="48" text-anchor="middle" font-size="12" fill="#555">'
        f'threshold 0 = quick sort only (no insertion sort); '
        f'dashed horizontal line = threshold 0 level</text>'
    )

    # Grid and axes.
    for tick in y_ticks:
        y = y_pos(tick)
        lines.append(
            f'<line x1="{plot_left}" y1="{y:.1f}" x2="{plot_right}" y2="{y:.1f}" '
            f'stroke="#e6e6e6" stroke-width="1"/>'
        )
        lines.append(
            f'<text x="{plot_left - 10}" y="{y + 4:.1f}" text-anchor="end" '
            f'font-size="11" fill="#444">{escape(format_number(tick))}</text>'
        )

    for tick in x_ticks:
        x = x_pos(tick)
        lines.append(
            f'<line x1="{x:.1f}" y1="{plot_top}" x2="{x:.1f}" y2="{plot_bottom}" '
            f'stroke="#f0f0f0" stroke-width="1"/>'
        )
        lines.append(
            f'<text x="{x:.1f}" y="{plot_bottom + 22}" text-anchor="middle" '
            f'font-size="11" fill="#444">{escape(format_number(tick))}</text>'
        )

    lines.append(
        f'<line x1="{plot_left}" y1="{plot_bottom}" x2="{plot_right}" y2="{plot_bottom}" '
        f'stroke="#333" stroke-width="1.2"/>'
    )
    lines.append(
        f'<line x1="{plot_left}" y1="{plot_top}" x2="{plot_left}" y2="{plot_bottom}" '
        f'stroke="#333" stroke-width="1.2"/>'
    )
    lines.append(
        f'<text x="{width / 2:.1f}" y="{height - 28}" text-anchor="middle" '
        f'font-size="13" fill="#222">INSERTION_SORT_THRESHOLD</text>'
    )
    lines.append(
        f'<text x="24" y="{height / 2:.1f}" text-anchor="middle" font-size="13" fill="#222" '
        f'transform="rotate(-90 24 {height / 2:.1f})">{escape(metric)}, ms</text>'
    )

    # Threshold 0 marker.
    if 0 in thresholds:
        x0 = x_pos(0)
        lines.append(
            f'<line x1="{x0:.1f}" y1="{plot_top}" x2="{x0:.1f}" y2="{plot_bottom}" '
            f'stroke="#888" stroke-width="1" stroke-dasharray="4 4"/>'
        )

    # Threshold 0 is the "no insertion sort" reference: draw a horizontal
    # dashed line for each array size at that level.
    zero_index = thresholds.index(0) if 0 in thresholds else None
    if zero_index is not None:
        for index, size in enumerate(sizes):
            color = COLORS[index % len(COLORS)]
            y_zero = y_pos(series[size][zero_index])
            lines.append(
                f'<line x1="{plot_left:.1f}" y1="{y_zero:.1f}" '
                f'x2="{plot_right:.1f}" y2="{y_zero:.1f}" '
                f'stroke="{color}" stroke-width="1.3" stroke-dasharray="5 4" '
                f'stroke-opacity="0.75"/>'
            )

    # Data series.
    for index, size in enumerate(sizes):
        color = COLORS[index % len(COLORS)]
        points = [
            (x_pos(threshold), y_pos(value))
            for threshold, value in zip(thresholds, series[size])
        ]
        point_string = " ".join(f"{x:.1f},{y:.1f}" for x, y in points)
        lines.append(
            f'<polyline points="{point_string}" fill="none" stroke="{color}" '
            f'stroke-width="2"/>'
        )
        for x, y in points:
            lines.append(
                f'<circle cx="{x:.1f}" cy="{y:.1f}" r="3" fill="{color}" '
                f'stroke="#ffffff" stroke-width="0.8"/>'
            )

    # Legend in the upper-right corner, outside the plot if needed.
    legend_x = plot_right - 165
    legend_y = plot_top + 12
    legend_width = 155
    legend_height = 18 * len(sizes) + 14
    lines.append(
        f'<rect x="{legend_x}" y="{legend_y}" width="{legend_width}" height="{legend_height}" '
        f'fill="#ffffff" fill-opacity="0.88" stroke="#cccccc" stroke-width="1"/>'
    )
    for index, size in enumerate(sizes):
        color = COLORS[index % len(COLORS)]
        y = legend_y + 16 + index * 18
        lines.append(
            f'<line x1="{legend_x + 8}" y1="{y}" x2="{legend_x + 30}" y2="{y}" '
            f'stroke="{color}" stroke-width="2"/>'
        )
        lines.append(
            f'<circle cx="{legend_x + 19}" cy="{y}" r="3" fill="{color}"/>'
        )
        lines.append(
            f'<text x="{legend_x + 38}" y="{y + 4}" font-size="11" fill="#222">'
            f'n = {size}</text>'
        )

    lines.append("</svg>")
    output_path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main():
    script_dir = Path(__file__).resolve().parent
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "inputs",
        nargs="*",
        type=Path,
        help="case CSV files (default: threshold_benchmark_cases_*.csv next to the script)",
    )
    parser.add_argument(
        "--output-dir",
        type=Path,
        default=script_dir / "plots",
        help="directory for SVG files (default: plots/)",
    )
    parser.add_argument(
        "--metric",
        default="min_ms",
        choices=["min_ms", "median_ms", "mean_ms", "max_ms", "stddev_ms"],
        help="time statistic to plot (default: min_ms)",
    )
    args = parser.parse_args()

    inputs = args.inputs
    if not inputs:
        inputs = sorted(script_dir.glob("threshold_benchmark_cases_*.csv"))
    if not inputs:
        parser.error("no threshold_benchmark_cases_*.csv files found")

    args.output_dir.mkdir(parents=True, exist_ok=True)

    for path in inputs:
        rows = read_rows(path)
        if not rows:
            print(f"skip empty file: {path}")
            continue

        element_type = rows[0]["element_type"]
        pattern = rows[0]["pattern"]
        sizes = sorted({int(row["size"]) for row in rows})
        thresholds = sorted({int(row["threshold"]) for row in rows})

        series = {size: [] for size in sizes}
        for size in sizes:
            by_threshold = {
                int(row["threshold"]): float(row[args.metric])
                for row in rows
                if int(row["size"]) == size
            }
            series[size] = [by_threshold[threshold] for threshold in thresholds]

        out_path = args.output_dir / f"cases_{element_type}_{pattern}.svg"
        render_chart(element_type, pattern, sizes, thresholds, series, args.metric, out_path)
        print(f"written {out_path}")


if __name__ == "__main__":
    main()
