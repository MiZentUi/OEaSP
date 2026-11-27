#!/usr/bin/env python3
"""Build SVG charts for LR6 from experimental CSV and JSON data."""
import csv
import json
import math
import statistics
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / "data" / "results.csv"
RAW = ROOT / "data" / "raw"
CHARTS = ROOT / "report" / "charts"
CHARTS.mkdir(parents=True, exist_ok=True)

FONT = "DejaVu Sans, Arial, sans-serif"
BLUE = "#1A73E8"
RED = "#D93025"
GREEN = "#137333"
ORANGE = "#B06000"
GRAY = "#5F6368"
LIGHT = "#E8EAED"


def load_rows():
    with DATA.open(newline="", encoding="utf-8") as stream:
        return list(csv.DictReader(stream))


def group(rows):
    result = {}
    for row in rows:
        result.setdefault(int(row["rate_hz"]), []).append(row)
    return result


def mean(values):
    return statistics.mean(values)


def fmt(value, digits=0):
    text = f"{value:,.{digits}f}"
    return text.replace(",", " ").replace(".", ",")


def svg_header(width, height):
    return (
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" '
        f'height="{height}" viewBox="0 0 {width} {height}" '
        f'font-family="{FONT}">\n'
        f'<rect width="{width}" height="{height}" fill="#FFFFFF"/>\n'
    )


def text(x, y, value, size=15, color="#202124", anchor="middle",
         weight="normal", extra=""):
    return (
        f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" '
        f'font-weight="{weight}" fill="{color}" text-anchor="{anchor}" '
        f'{extra}>{value}</text>\n'
    )


def line(x1, y1, x2, y2, color="#202124", width=1.5, dash=None):
    dash_attr = f' stroke-dasharray="{dash}"' if dash else ""
    return (
        f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" '
        f'stroke="{color}" stroke-width="{width}"{dash_attr}/>\n'
    )


def nice_maximum(values):
    maximum = max(values) if values else 1.0
    if maximum <= 0:
        maximum = 1.0
    step = maximum / 4.0
    magnitude = 10 ** math.floor(math.log10(step)) if step > 0 else 1
    for multiplier in (1, 2, 2.5, 5, 10):
        candidate = multiplier * magnitude
        if candidate >= step:
            step = candidate
            break
    return step * 4


def bar_chart(path, title, categories, series, y_label, x_label,
              y_digits=0, y_unit="", show_range=True):
    width, height = 840, 500
    left, right, top, bottom = 110, 35, 95, 105
    plot_w = width - left - right
    plot_h = height - top - bottom

    values = [value for item in series for group_values in item["values"]
              for value in group_values]
    y_max = nice_maximum(values)
    svg = svg_header(width, height)
    svg += text(width / 2, 26, title, 17, "#202124", weight="bold")

    for tick in range(5):
        value = tick * y_max / 4
        y = top + plot_h - (value / y_max) * plot_h
        svg += line(left, y, left + plot_w, y, LIGHT, 1.0)
        svg += text(left - 14, y + 5, fmt(value, y_digits) + y_unit,
                    13, GRAY, "end")

    svg += line(left, top, left, top + plot_h, "#202124", 1.6)
    svg += line(left, top + plot_h, left + plot_w, top + plot_h,
                "#202124", 1.6)
    svg += text(left + plot_w / 2, height - 28, x_label, 15)
    svg += text(24, top + plot_h / 2, y_label, 15, "#202124", "middle",
                extra=f'transform="rotate(-90 24 {top + plot_h / 2:.1f})"')

    group_w = plot_w / len(categories)
    group_inner = group_w * 0.66
    bar_w = group_inner / len(series)
    for index, category in enumerate(categories):
        center = left + group_w * (index + 0.5)
        svg += text(center, top + plot_h + 30, category, 14)
        for series_index, item in enumerate(series):
            group_values = item["values"][index]
            avg = mean(group_values)
            x = center - group_inner / 2 + bar_w * (series_index + 0.5)
            bar_h = (avg / y_max) * plot_h
            y = top + plot_h - bar_h
            svg += (
                f'<rect x="{x - bar_w * 0.34:.1f}" y="{y:.1f}" '
                f'width="{bar_w * 0.68:.1f}" height="{bar_h:.1f}" '
                f'fill="{item["color"]}" fill-opacity="0.84"/>\n'
            )
            if show_range and len(group_values) > 1:
                low_y = top + plot_h - (min(group_values) / y_max) * plot_h
                high_y = top + plot_h - (max(group_values) / y_max) * plot_h
                svg += line(x, low_y, x, high_y, GRAY, 1.2)
                svg += line(x - 6, low_y, x + 6, low_y, GRAY, 1.2)
                svg += line(x - 6, high_y, x + 6, high_y, GRAY, 1.2)
            svg += text(x, y - 8, fmt(avg, y_digits), 12, item["color"],
                        "middle", "bold")

    legend_x = left
    for item in series:
        svg += (
            f'<rect x="{legend_x}" y="57" width="18" height="12" '
            f'fill="{item["color"]}" fill-opacity="0.84"/>\n'
        )
        svg += text(legend_x + 25, 68, item["name"], 14, "#202124", "start")
        legend_x += 25 + len(item["name"]) * 8 + 28
    svg += "</svg>\n"
    path.write_text(svg, encoding="utf-8")


def line_chart(path, title, series, y_label, x_label, y_digits=0):
    width, height = 840, 500
    left, right, top, bottom = 110, 35, 95, 105
    plot_w = width - left - right
    plot_h = height - top - bottom
    all_points = [point for item in series for point in item["points"]]
    y_max = nice_maximum([point[1] for point in all_points])
    x_max = max(point[0] for point in all_points) if all_points else 1.0

    svg = svg_header(width, height)
    svg += text(width / 2, 26, title, 17, "#202124", weight="bold")
    for tick in range(5):
        value = tick * y_max / 4
        y = top + plot_h - (value / y_max) * plot_h
        svg += line(left, y, left + plot_w, y, LIGHT, 1.0)
        svg += text(left - 14, y + 5, fmt(value, y_digits), 13, GRAY, "end")
    for tick in range(6):
        value = tick * x_max / 5
        x = left + (value / x_max) * plot_w
        svg += line(x, top + plot_h, x, top + plot_h + 5, GRAY, 1.0)
        svg += text(x, top + plot_h + 24, fmt(value, 1), 12, GRAY)
    svg += line(left, top, left, top + plot_h, "#202124", 1.6)
    svg += line(left, top + plot_h, left + plot_w, top + plot_h,
                "#202124", 1.6)
    svg += text(left + plot_w / 2, height - 28, x_label, 15)
    svg += text(24, top + plot_h / 2, y_label, 15, "#202124", "middle",
                extra=f'transform="rotate(-90 24 {top + plot_h / 2:.1f})"')

    for item in series:
        points = sorted(item["points"])
        coordinates = [
            (left + (x / x_max) * plot_w,
             top + plot_h - (y / y_max) * plot_h)
            for x, y in points
        ]
        path_data = " ".join(
            f"{'M' if index == 0 else 'L'} {x:.1f} {y:.1f}"
            for index, (x, y) in enumerate(coordinates)
        )
        svg += (
            f'<path d="{path_data}" fill="none" stroke="{item["color"]}" '
            f'stroke-width="2"/>\n'
        )
        for x, y in coordinates:
            svg += (
                f'<circle cx="{x:.1f}" cy="{y:.1f}" r="2.5" '
                f'fill="{item["color"]}"/>\n'
            )
    legend_x = left
    for item in series:
        svg += line(legend_x, 63, legend_x + 22, 63, item["color"], 2.5)
        svg += text(legend_x + 29, 68, item["name"], 14, "#202124", "start")
        legend_x += 29 + len(item["name"]) * 8 + 26
    svg += "</svg>\n"
    path.write_text(svg, encoding="utf-8")


def timeline_series(rate):
    path = RAW / f"rate{rate}_run1.json"
    if not path.exists():
        return None
    document = json.loads(path.read_text(encoding="utf-8"))
    step = document["bucket_ms"] / 1000.0
    points = []
    for index, value in enumerate(document["bucket_totals"]):
        if document["elapsed_ms"] and index * step * 1000.0 > document["elapsed_ms"]:
            break
        points.append((index * step, value))
    return {
        "name": f"{rate} Hz",
        "color": {10: BLUE, 50: GREEN, 100: RED}.get(rate, ORANGE),
        "points": points,
    }


def main():
    rows = load_rows()
    grouped = group(rows)
    rates = sorted(grouped)
    rate_labels = [str(rate) for rate in rates]

    dispatch_values = [
        [float(row["dispatch_avg_ms"]) * 1000.0 for row in grouped[rate]]
        for rate in rates
    ]
    message_rate_values = [
        [float(row["message_rate_hz"]) for row in grouped[rate]]
        for rate in rates
    ]
    duration_s = statistics.mean(
        float(row["duration_ms"]) for row in rows) / 1000.0

    bar_chart(
        CHARTS / "dispatch_time.svg",
        "Среднее время обработки одного сообщения",
        rate_labels,
        [{"name": "среднее по 3 запускам", "color": BLUE,
          "values": dispatch_values}],
        "Время обработки, мкс",
        "Частота учебного таймера, Гц",
        y_digits=3,
    )
    bar_chart(
        CHARTS / "message_rate.svg",
        f"Средняя частота зарегистрированных сообщений (интервал {duration_s:.2f} с)",
        rate_labels,
        [{"name": "измеренная частота", "color": GREEN,
          "values": message_rate_values}],
        "Сообщений в секунду",
        "Частота учебного таймера, Гц",
        y_digits=2,
    )
    series = [item for item in (timeline_series(rate) for rate in rates)
              if item is not None]
    if series:
        line_chart(
            CHARTS / "intervals.svg",
            "Распределение сообщений по интервалам 100 мс",
            series,
            "Сообщений за интервал",
            "Время наблюдения, с",
            y_digits=0,
        )
    print("charts:", ", ".join(sorted(path.name for path in CHARTS.glob("*.svg"))))


if __name__ == "__main__":
    main()
