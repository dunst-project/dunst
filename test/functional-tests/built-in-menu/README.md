# Built-in action menu functional tests

These scripts exercise the built-in notification action menu end to end on
both output backends: X11 under `Xvfb` and Wayland under a headless `sway`
layer-shell compositor. Notifications are sent with `dunstify`; screenshots,
pointer clicks, mouse buttons, keyboard navigation, and touch input paths are
covered.

The automated unit tests for the menu layout, data structures, and input
handling live in `test/draw.c`, `test/menu.c`, and `test/input.c`, and are run
by `make test`. The scripts in this directory are optional functional tests
for visual layout, click handling, and keyboard focus; they are not run by the
default `make test` target. Results are written under
`test-results/built-in-menu/` inside the repository.

## Directory layout

```text
built-in-menu/
├── Dockerfile                 # Ubuntu 24.04 image with all build/test deps
├── configs/base.dunstrc       # base configuration for all scenarios
├── lib/
│   ├── common.sh              # shared environment and helpers
│   ├── make_config.py         # per-scenario config overrides
│   ├── menu_geometry.py       # layout values read from base.dunstrc
│   ├── calc_click_coords.py   # click coordinate calculations
│   ├── calc_stacked_coords.py
│   └── make_summary.py        # HTML test summary generator
├── cases/
│   ├── layout_screenshots.sh  # layout/color screenshots (x11|wayland)
│   ├── stacked_notifications.sh  # stacked notifications (x11|wayland)
│   ├── hidpi_screenshot.sh    # scale=2 HiDPI screenshot (x11|wayland)
│   ├── click_hit_tests.sh     # click hit-testing and action selection
│   ├── pointer_buttons.sh     # right/middle mouse button behavior
│   ├── x11_keyboard_focus.sh  # X11 keyboard focus/navigation tests
│   └── layer_shell_focus.sh   # headless sway keyboard focus tests
└── run.sh                     # single entry point
```

## Usage

The only supported entry point runs the complete build and test suite inside
Docker. Docker is the only host requirement; all build and test dependencies
are installed in the image using standard Ubuntu packages.

```sh
./test/functional-tests/built-in-menu/run.sh
```

The Docker image defaults to `ubuntu:24.04` and the standard Ubuntu archive.
A different base image or mirror can be selected for local builds with
environment variables:

```sh
DOCKER_BASE_IMAGE=ubuntu:24.04 ./test/functional-tests/built-in-menu/run.sh
DOCKER_APT_MIRROR=http://archive.ubuntu.com/ubuntu \
DOCKER_APT_SECURITY_MIRROR=http://security.ubuntu.com/ubuntu \
        ./test/functional-tests/built-in-menu/run.sh
```

The suite runs a clean strict build, unit tests, install/uninstall test,
valgrind, the meson build/test matrix, all functional cases on both X11 and
Wayland, output validation, and an HTML summary report.

## Requirements

- Docker for the one-command run.
- The image provides the build dependencies, `Xvfb`, `dbus-run-session`,
  `xdotool`, ImageMagick, fonts, `sway`, `wtype`, `wlrctl`, `grim`,
  `valgrind`, `meson`/`ninja`, and Python Pillow.

The scripts start and stop an `Xvfb` server on `$DISPLAY` and terminate any
matching `dunst` process inside the isolated container.

## Environment variables

| Variable | Default | Description |
| --- | --- | --- |
| `RESULTS_DIR` | `$REPO_ROOT/test-results/built-in-menu` | Host result root directory |
| `DOCKER_BASE_IMAGE` | `ubuntu:24.04` | Base image for the Docker image |
| `DOCKER_IMAGE` | `dunst-functional-test` | Name of the Docker image |
| `DOCKER_APT_MIRROR` | `http://archive.ubuntu.com/ubuntu` | Ubuntu archive mirror used in the image |
| `DOCKER_APT_SECURITY_MIRROR` | `http://security.ubuntu.com/ubuntu` | Ubuntu security mirror used in the image |

## Outputs

Outputs are written under `test-results/built-in-menu/`:

- `screenshots/<scenario>_<x11|wayland>.png` — notification-cropped screenshots for every scenario on both X11 (Xvfb) and Wayland (headless sway layer-shell)
- `logs/geometry.tsv` — captured window geometry for each screenshot
- `logs/click_tests.txt` — pass/fail results and invoked actions for click tests
- `logs/layer_shell_tests.txt` — layer-shell keyboard focus test result
- `logs/x11_keyboard_tests.txt` — X11 keyboard focus/navigation test result
- `logs/pointer_button_tests.txt` — right/middle mouse button test result
- `logs/*.log` — build, meson matrix, and per-case logs
- `index.html` — complete HTML test report with inline results and both X11 and Wayland screenshots (open in a browser)
