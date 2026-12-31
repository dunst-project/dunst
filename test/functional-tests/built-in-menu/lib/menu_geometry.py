"""Read the layout values used by the built-in menu coordinate helpers."""

import re
from pathlib import Path

BASE_CONFIG = Path(__file__).resolve().parent.parent / "configs" / "base.dunstrc"

DEFAULTS = {
    "frame_width": 3,
    "padding": 8,
    "horizontal_padding": 8,
    "separator_height": 2,
    "width": 400,
    "menu_height": 30,
    "menu_max_width": 120,
    "menu_max_per_row": 4,
}


def _parse_int(value):
    """Parse a plain integer or the upper bound of a tuple like (0, 400)."""
    numbers = re.findall(r"-?\d+", value)
    if not numbers:
        raise ValueError(f"expected an integer, got {value!r}")
    return int(numbers[-1])


def load_layout(config_path=None):
    """Return global layout settings from a dunstrc file."""
    path = Path(config_path) if config_path else BASE_CONFIG
    supported = set(DEFAULTS)
    values = dict(DEFAULTS)
    section = None
    with path.open(encoding="utf-8") as handle:
        for raw_line in handle:
            line = raw_line.strip()
            if not line or line.startswith("#"):
                continue
            if line.startswith("[") and line.endswith("]"):
                section = line[1:-1].strip()
                continue
            if section != "global" or "=" not in line:
                continue
            key, value = (part.strip() for part in line.split("=", 1))
            if key == "h_padding":
                key = "horizontal_padding"
            if key in supported:
                values[key] = _parse_int(value)

    return {key: values[key] for key in supported}
