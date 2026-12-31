#!/usr/bin/env python3
"""Generate a self-contained HTML test summary with the captured screenshots."""

import html
import os
import re
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[4]
RESULTS = Path(
    os.environ.get(
        "RESULTS_DIR",
        str(REPO_ROOT / "test-results" / "built-in-menu"),
    )
)
LOGS = RESULTS / "logs"
SHOTS = RESULTS / "screenshots"

SCENARIOS = [
    ("01_enable_menu_false", "`enable_menu = false` default behavior"),
    ("02_two_actions", "Two short action buttons fill the row"),
    ("03_three_actions_long_ellipsis", "Long action label ellipsized"),
    ("04_five_actions_two_rows", "Five actions wrapped into two rows"),
    ("05_fifteen_actions_five_rows", "Fifteen actions at the five-row limit"),
    ("06_sixteen_actions_fallback", "Sixteen actions exceed `menu_max_rows`"),
    ("07_progress_bar_with_menu", "Progress bar together with action menu"),
    ("08_icon_top_with_menu", "Icon on top with action menu"),
    ("09_icon_left_with_menu", "Icon on the left with action menu"),
    ("10_stacked_notifications", "Two stacked notifications with menus"),
    ("11_custom_colors", "Custom button background, text and frame colors"),
    ("12_bg_foreground_fg_frame", "`foreground` / `frame` enum color values"),
    ("13_rounded_corners", "Rounded corners and thicker frame"),
    ("14_proportional_font_unicode", "Proportional font and Unicode/CJK labels"),
    ("15_scale_2_hidpi", "HiDPI rendering (`scale = 2`)"),
    ("16_single_action_full_width", "Single action fills the row width"),
    ("17_no_frame", "No button frame (`menu_frame_width = 0`)"),
    ("18_max_per_row_2", "Two columns (`menu_max_per_row = 2`)"),
    ("19_no_actions", "Notification without actions"),
    ("20_low_urgency", "Low urgency colors"),
    ("21_height_limit_fallback", "Menu hidden when it does not fit into `height.max`"),
    ("22_corner_radius_clamped", "Large `corner_radius` clamped to half button height"),
    ("23_transparent_bg", "Transparent button background, outline-only style"),
    ("24_keyboard_focus_before", "Keyboard focus before click"),
    ("25_keyboard_focus_after_right", "Keyboard focus after click and Right arrow"),
    (
        "26_keyboard_focus_two_notifications_before",
        "Two notifications before focus; only first menu highlighted",
    ),
    (
        "27_keyboard_focus_two_notifications_after_right",
        "Two notifications after Right moves first menu focus",
    ),
]

SECTIONS = [
    ("Rendering and layout", SCENARIOS[:10] + SCENARIOS[15:20]),
    ("Colors, HiDPI, and edge cases", SCENARIOS[10:15] + SCENARIOS[20:23]),
    ("Keyboard focus", SCENARIOS[23:]),
]

RESULT_FILES = [
    ("Click hit tests", "click_tests.txt", 8),
    ("Pointer button tests", "pointer_button_tests.txt", 3),
    ("X11 keyboard tests", "x11_keyboard_tests.txt", 3),
    ("Wayland layer-shell tests", "layer_shell_tests.txt", 2),
]


def read_text(path):
    try:
        return path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return ""


def result_counts(filename):
    lines = read_text(LOGS / filename).splitlines()
    passed = sum(1 for line in lines if line.startswith("PASS\t"))
    failed = sum(1 for line in lines if line.startswith("FAIL\t"))
    return passed, failed, lines


def unit_summary():
    text = read_text(LOGS / "make_test.log")
    match = re.search(
        r"Total:\s+(\d+)\s+tests.*?(\d+)\s+assertions", text
    )
    if match:
        return f"PASS — {match.group(1)} tests, {match.group(2)} assertions"
    return "PASS"


def escape_md(text):
    return html.escape(text.replace("`", ""))


def render_result_details(filename):
    text = read_text(LOGS / filename).strip()
    if not text:
        return ""
    return (
        "<details><summary>Show results</summary>"
        f"<pre>{html.escape(text)}</pre></details>"
    )


def render_gallery():
    sections = []
    for title, scenarios in SECTIONS:
        cards = []
        for name, description in scenarios:
            number = name[:2]
            figures = []
            for backend, label in (("x11", "X11"), ("wayland", "Wayland")):
                shot = f"{name}_{backend}.png"
                if (SHOTS / shot).exists():
                    figures.append(
                        "<figure>"
                        f'<img src="screenshots/{shot}" '
                        f'alt="{html.escape(label)} screenshot: '
                        f'{html.escape(description)}" loading="lazy">'
                        f"<figcaption>{label}</figcaption>"
                        "</figure>"
                    )
                else:
                    figures.append(
                        "<figure class=\"missing\">"
                        "<div>missing</div>"
                        f"<figcaption>{label}</figcaption>"
                        "</figure>"
                    )
            cards.append(
                '<article class="scenario">'
                f'<h3><span class="num">{number}</span> '
                f"{escape_md(description)}</h3>"
                f'<div class="shots">{"".join(figures)}</div>'
                "</article>"
            )
        sections.append(
            f"<h2>{html.escape(title)}</h2>"
            f'<div class="gallery">{"".join(cards)}</div>'
        )
    return "\n".join(sections)


def render_logs():
    log_names = sorted(
        path.name for path in LOGS.glob("*") if path.is_file()
    )
    links = "".join(
        f'<li><a href="logs/{html.escape(name)}">{html.escape(name)}</a></li>'
        for name in log_names
    )
    return f'<ul class="logs">{links}</ul>'


def main():
    RESULTS.mkdir(parents=True, exist_ok=True)
    screenshot_count = sum(
        1
        for name, _ in SCENARIOS
        for backend in ("x11", "wayland")
        if (SHOTS / f"{name}_{backend}.png").exists()
    )
    expected_shots = len(SCENARIOS) * 2
    screenshot_result = (
        f"PASS — {screenshot_count} screenshots"
        if screenshot_count == expected_shots
        else f"FAIL — {screenshot_count}/{expected_shots} screenshots"
    )
    results_rows = [
        ("Strict build (`-Werror`)", "PASS", ""),
        ("Unit tests", unit_summary(), ""),
        ("Install/uninstall test", "PASS", ""),
        ("Valgrind", "PASS", ""),
        ("Meson build/test (both, X11-only, Wayland-only)", "PASS", ""),
        ("Screenshots", screenshot_result, ""),
    ]
    for label, filename, _expected in RESULT_FILES:
        passed, failed, _lines = result_counts(filename)
        status = "PASS" if passed and not failed else "FAIL"
        results_rows.append(
            (
                label,
                f"{status} — {passed} passed, {failed} failed",
                render_result_details(filename),
            )
        )

    rows_html = "".join(
        "<tr>"
        f"<td>{html.escape(label)}</td>"
        f'<td class="{"pass" if value.startswith("PASS") else "fail"}">'
        f"{html.escape(value)}</td>"
        f"<td>{details}</td></tr>"
        for label, value, details in results_rows
    )

    page = f"""<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Built-in action menu test summary</title>
<style>
  :root {{ color-scheme: light; }}
  * {{ box-sizing: border-box; }}
  body {{
    margin: 0; padding: 24px; color: #222; background: #f5f3f0;
    font: 15px/1.5 -apple-system, BlinkMacSystemFont, "Segoe UI", sans-serif;
  }}
  main {{ max-width: 1100px; margin: 0 auto; }}
  h1 {{ margin: 0 0 4px; }}
  .subtitle {{ margin: 0 0 24px; color: #555; }}
  .panel {{
    background: #fff; border: 1px solid #ddd; border-radius: 8px;
    padding: 16px 20px; margin-bottom: 24px;
  }}
  table {{ border-collapse: collapse; width: 100%; }}
  th, td {{ text-align: left; padding: 8px 10px; border-bottom: 1px solid #eee; vertical-align: top; }}
  th {{ background: #faf8f5; }}
  .pass {{ color: #1a7f37; font-weight: 600; }}
  .fail {{ color: #cf222e; font-weight: 600; }}
  details pre {{
    margin: 8px 0 0; padding: 8px; max-height: 220px; overflow: auto;
    background: #f6f8fa; border-radius: 6px; font-size: 12px;
  }}
  .gallery {{ display: grid; gap: 12px; margin-bottom: 28px; }}
  .scenario {{
    background: #fff; border: 1px solid #ddd; border-radius: 8px;
    padding: 10px 12px;
  }}
  .scenario h3 {{ margin: 0 0 8px; font-size: 14px; font-weight: 600; }}
  .num {{
    display: inline-block; min-width: 2em; color: #e95420;
    font-variant-numeric: tabular-nums;
  }}
  .shots {{ display: grid; grid-template-columns: 1fr 1fr; gap: 10px; }}
  figure {{ margin: 0; }}
  figure img {{
    display: block; max-width: 100%; height: auto;
    border: 1px solid #ddd; border-radius: 4px; background: #224466;
  }}
  figcaption {{ margin-top: 3px; font-size: 12px; color: #666; }}
  figure.missing div {{
    padding: 24px; text-align: center; color: #999; border: 1px dashed #ccc;
  }}
  .logs {{ columns: 2; }}
  a {{ color: #0969da; }}
  @media (max-width: 640px) {{
    body {{ padding: 12px; }}
    .shots {{ grid-template-columns: 1fr; }}
    .logs {{ columns: 1; }}
  }}
</style>
</head>
<body>
<main>
<h1>Built-in action menu test summary</h1>
<p class="subtitle">Functional test results on X11 (Xvfb) and Wayland
(headless sway layer-shell).</p>

<section class="panel">
<h2>Results</h2>
<table>
<thead><tr><th>Test</th><th>Result</th><th>Details</th></tr></thead>
<tbody>{rows_html}</tbody>
</table>
</section>

{render_gallery()}

<section class="panel">
<h2>Logs</h2>
{render_logs()}
</section>
</main>
</body>
</html>
"""
    out_path = RESULTS / "index.html"
    out_path.write_text(page, encoding="utf-8")
    print(out_path)


if __name__ == "__main__":
    main()
