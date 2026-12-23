#!/usr/bin/env python3
"""Build editable SVG diagrams for the LR6 report.

The script uses only the Python standard library. It generates two diagrams:
an architectural block diagram and a message-flow sequence diagram. Both are
embedded in ``report/main.typ`` and can be regenerated independently of the
measurement charts (those are produced by ``scripts/plot_results.py``).
"""
from pathlib import Path
from xml.sax.saxutils import escape

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "report" / "charts"
OUT.mkdir(parents=True, exist_ok=True)

FONT = "DejaVu Sans, Arial, sans-serif"
INK = "#1F2933"
MUTED = "#52606D"
GRID = "#CBD2D9"
BLUE = "#1A4F8B"
BLUE_BG = "#E4EEF8"
GREEN = "#17643A"
GREEN_BG = "#E3F2E8"
ORANGE = "#9A4A00"
ORANGE_BG = "#FBEADB"
GRAY_BG = "#F1F3F5"


def svg(width, height, title, subtitle=None):
    parts = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" '
        f'height="{height}" viewBox="0 0 {width} {height}" '
        f'font-family="{FONT}">',
        '<defs>',
        '<marker id="arrow" viewBox="0 0 10 10" refX="9" refY="5" '
        'markerWidth="7" markerHeight="7" orient="auto-start-reverse">'
        f'<path d="M 0 0 L 10 5 L 0 10 z" fill="{INK}"/></marker>',
        '<marker id="arrow-blue" viewBox="0 0 10 10" refX="9" refY="5" '
        'markerWidth="7" markerHeight="7" orient="auto-start-reverse">'
        f'<path d="M 0 0 L 10 5 L 0 10 z" fill="{BLUE}"/></marker>',
        '</defs>',
        f'<rect width="{width}" height="{height}" fill="#FFFFFF"/>',
        f'<text x="{width / 2:.1f}" y="34" font-size="19" '
        f'font-weight="bold" fill="{INK}" text-anchor="middle">'
        f'{escape(title)}</text>',
    ]
    if subtitle:
        parts.append(
            f'<text x="{width / 2:.1f}" y="60" font-size="13" '
            f'fill="{MUTED}" text-anchor="middle">{escape(subtitle)}</text>'
        )
    return parts


def rect(x, y, w, h, fill, stroke, radius=10, dash=None):
    dash_attr = f' stroke-dasharray="{dash}"' if dash else ""
    return (
        f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{radius}" '
        f'fill="{fill}" stroke="{stroke}" stroke-width="1.6"{dash_attr}/>'
    )


def text(x, y, value, size=14, color=INK, anchor="middle", weight="normal"):
    return (
        f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" '
        f'font-weight="{weight}" fill="{color}" text-anchor="{anchor}">'
        f'{escape(value)}</text>'
    )


def line(x1, y1, x2, y2, color=INK, width=1.8, dash=None, marker=None):
    dash_attr = f' stroke-dasharray="{dash}"' if dash else ""
    marker_attr = f' marker-end="url(#{marker})"' if marker else ""
    return (
        f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" '
        f'stroke="{color}" stroke-width="{width}"{dash_attr}'
        f'{marker_attr}/>'
    )


def polyline(points, color=INK, width=1.6, dash=None, marker=None):
    dash_attr = f' stroke-dasharray="{dash}"' if dash else ""
    marker_attr = f' marker-end="url(#{marker})"' if marker else ""
    path = " ".join(
        f'{"M" if index == 0 else "L"} {x:.1f} {y:.1f}'
        for index, (x, y) in enumerate(points)
    )
    return (
        f'<path d="{path}" fill="none" stroke="{color}" stroke-width="{width}"'
        f'{dash_attr}{marker_attr}/>'
    )


def box(parts, x, y, w, h, fill, stroke, title, lines, title_size=16):
    parts.append(rect(x, y, w, h, fill, stroke))
    parts.append(text(x + w / 2, y + 27, title, title_size, stroke, weight="bold"))
    for index, value in enumerate(lines):
        parts.append(
            text(x + 18, y + 51 + index * 21, value, 13, INK, anchor="start")
        )


def architecture():
    parts = svg(
        1080,
        780,
        "Архитектура приложения LR6",
        "Учебный аналог WH_GETMESSAGE: сообщение проходит перехват до обработки",
    )

    box(parts, 60, 86, 230, 86, GREEN_BG, GREEN, "main.c",
        ["разбор аргументов", "запуск app_execute"])
    box(parts, 330, 86, 280, 86, GREEN_BG, GREEN, "cli.c / app_options_t",
        ["режимы, частоты, пути", "проверка диапазонов"])
    box(parts, 750, 86, 270, 86, GRAY_BG, MUTED, "README / scripts",
        ["сборка, запуск", "эксперименты и графики"])
    parts.append(line(290, 129, 328, 129, GREEN, marker="arrow"))
    parts.append(line(610, 129, 748, 129, MUTED, 1.4, "5 5", "arrow"))

    parts.append(rect(60, 196, 960, 142, BLUE_BG, BLUE))
    parts.append(text(540, 222, "app.c — цикл приложения", 16, BLUE, weight="bold"))
    box(parts, 82, 238, 290, 82, "#FFFFFF", BLUE, "app_loop",
        ["queue_next(100 мс)", "диспетчеризация и quit"], 14)
    box(parts, 395, 238, 290, 82, "#FFFFFF", BLUE, "app_monitor_start / stop",
        ["arm/disarm timerfd", "stats_check, save"], 14)
    box(parts, 708, 238, 290, 82, "#FFFFFF", BLUE, "app_update_ui",
        ["снимок каждые 100 мс", "render timing"], 14)

    box(parts, 60, 370, 300, 128, ORANGE_BG, ORANGE, "message_queue.c", [
        "poll(X11 fd, timerfd)",
        "XPending / XNextEvent",
        "timerfd read -> pending_ticks",
        "message_t + received_ns",
    ])
    box(parts, 390, 370, 300, 128, GREEN_BG, GREEN, "hook.c", [
        "hook_install / remove",
        "hook_dispatch",
        "hook_call_next",
        "порядок: stats -> audit",
    ])
    box(parts, 720, 370, 300, 128, BLUE_BG, BLUE, "ui.c", [
        "XCreateWindow: 920x620",
        "6 кнопок: Start/Stop/Reset",
        "10/50/100 Hz",
        "текст + гистограмма",
    ])

    box(parts, 60, 548, 300, 128, GRAY_BG, MUTED, "X11 + timerfd", [
        "очередь событий X-сервера",
        "периодический таймер",
        "CLOCK_MONOTONIC",
        "только своя очередь",
    ])
    box(parts, 390, 548, 300, 128, ORANGE_BG, ORANGE, "stats.c", [
        "type_totals[64]",
        "buckets[] + bucket_types[]",
        "dispatch / jitter / render",
        "stats_check, JSON, CSV",
    ])
    box(parts, 720, 548, 300, 128, GRAY_BG, MUTED, "logging.c", [
        "[время] ТИП key=value",
        "APP_START / MONITOR_STOP",
        "ошибки в stderr",
        "файл + stdout",
    ])

    parts.append(line(540, 172, 540, 196, BLUE, 1.8, None, "arrow-blue"))
    parts.append(line(225, 320, 225, 370, BLUE, 1.8, None, "arrow-blue"))
    parts.append(line(853, 320, 853, 370, BLUE, 1.8, None, "arrow-blue"))
    parts.append(line(360, 424, 388, 424, ORANGE, marker="arrow"))
    parts.append(line(540, 498, 540, 548, GREEN, marker="arrow"))
    parts.append(line(700, 370, 700, 338, GREEN, 1.4, "4 4", "arrow"))
    parts.append(line(930, 370, 930, 338, BLUE, 1.4, "4 4", "arrow-blue"))
    parts.append(line(190, 498, 190, 548, ORANGE, 1.6, None, "arrow"))
    parts.append(line(230, 548, 230, 498, ORANGE, 1.6, None, "arrow"))
    parts.append(polyline([(1020, 267), (1052, 267), (1052, 612), (1020, 612)],
                          MUTED, 1.4, "5 5", "arrow"))

    parts.append(text(178, 524, "poll", 10, ORANGE, anchor="end"))
    parts.append(text(242, 524, "данные", 10, ORANGE, anchor="start"))
    parts.append(text(548, 526, "stats_record_message", 11.5, GREEN, anchor="start"))
    parts.append(text(710, 354, "возврат message", 11.5, GREEN, anchor="start"))
    parts.append(text(940, 354, "возврат", 11.5, BLUE, anchor="start"))
    parts.append(
        f'<text x="1044" y="470" font-size="11.5" fill="{MUTED}" '
        f'text-anchor="middle" transform="rotate(-90 1044 470)">'
        'журнал</text>'
    )

    parts.append(text(540, 730,
                     "Сплошные стрелки — вызовы и данные; штриховые — возврат управления и журналирование.",
                     12, MUTED))
    parts.append("</svg>")
    (OUT / "architecture.svg").write_text("\n".join(parts), encoding="utf-8")


def sequence_diagram():
    width = 1080
    parts = svg(
        width,
        860,
        "Поток сообщения от источника до агрегированного результата",
    )
    actors = [
        (92, "timerfd / X11"),
        (272, "queue_next"),
        (452, "цепочка hook"),
        (632, "app_loop"),
        (812, "stats.c"),
        (992, "JSON / CSV"),
    ]
    for x, name in actors:
        parts.append(rect(x - 76, 76, 152, 48, GRAY_BG, MUTED, 8))
        parts.append(text(x, 105, name, 13.5, INK, weight="bold"))
        parts.append(line(x, 124, x, 786, GRID, 1.4, "5 6"))

    steps = [
        (92, 272, "poll(): X11 fd и timerfd", ORANGE),
        (92, 272, "истечения / XEvent", ORANGE),
        (272, 452, "message_t {timer, received_ns}", ORANGE),
        (452, 812, "hook_stats -> stats_record_message", GREEN),
        (452, 632, "hook_audit -> возврат message", GREEN),
        (632, 92, "UI-обработчик / учёт джиттера", GREEN),
        (632, 812, "dispatch / render timing", BLUE),
        (632, 812, "каждые 100 мс: app_update_ui", BLUE),
        (632, 812, "stop -> stats_check", BLUE),
        (812, 992, "stats_write_json / CSV", BLUE),
        (992, 632, "exit code / статус записи", BLUE),
    ]
    y = 166
    for source, target, label, color in steps:
        marker = "arrow-blue" if color == BLUE else "arrow"
        parts.append(text((source + target) / 2, y - 9, label, 11.5, INK))
        parts.append(line(source, y, target, y, color, 1.8, None, marker))
        parts.append(f'<circle cx="{source}" cy="{y}" r="4" fill="{color}"/>')
        y += 54

    parts.append(rect(45, 764, 990, 58, "#F8FAFC", GRID, 8))
    parts.append(text(540, 788,
                      "Перехватчик не выполняет ввод-вывод: он только увеличивает счётчики в памяти.",
                      13, INK))
    parts.append(text(540, 809,
                      "Запись JSON, CSV и журнала выполняется после остановки наблюдения.",
                      13, INK))
    parts.append("</svg>")
    (OUT / "message_flow.svg").write_text("\n".join(parts), encoding="utf-8")


def main():
    architecture()
    sequence_diagram()
    print("diagrams: architecture.svg, message_flow.svg")


if __name__ == "__main__":
    main()
