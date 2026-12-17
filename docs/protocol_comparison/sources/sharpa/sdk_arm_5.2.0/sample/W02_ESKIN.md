# W02 E-SKIN sample

Right-hand wave02-poc electronic skin. The view shows 281 contact points. Force comes from `ELECSKIN_FORCE`, in newtons.

Python and C++ do the same thing: a hand force map, controls on the right, and one chart per selected point. C++ uses Hershey fonts. Python uses a system sans-serif font.

## Setup

- A powered W02 hand that the SDK can discover (`hand_variant=mozi`)
- Python: `opencv-python` and `Pillow` (`pip install -r sample/python/requirements.txt`)
- C++: `g++` and `libopencv-dev` (`sudo apt install g++ libopencv-dev`)

The layout file ships at `sample/python/eskin_display_layout_wave02_poc.py`. The C++ sample looks next to the executable, in `sample/python/`, and under the in-repo `tactile_sdk` path. To use another file:

```bash
export W02_ESKIN_LAYOUT=/path/to/eskin_display_layout_wave02_poc.py
```

## Python

From the SDK root:

```bash
python3 sample/python/sharpa_eskin_w02_interactive.py
```

## C++

From `sample/c++`:

```bash
make w02          # or just `make`; the default build includes this target
```

Installed deb (libraries in `../../lib`):

```bash
LD_LIBRARY_PATH=../../lib ./build/sharpa_eskin_w02_interactive
```

After building the SDK in the repo, point `LD_LIBRARY_PATH` at `build/install/lib`.

Check that the layout parses to 281 points, without connecting a device:

```bash
./build/sharpa_eskin_w02_interactive --check-layout
```

## Controls

The window title is **W02 E-SKIN**. Controls are on the right.

- Click a contact point to add a matching border and chart. Click it again to deselect.
- Click the **x** on a chart card to remove that chart.
- When the chart list is taller than the panel, scroll with the wheel over the charts, `j` / `k`, or the `^` / `v` buttons.
- `-` / `=`: curve count limit
- Click the Min force value and type a number. Enter applies it. Esc cancels. C++ also accepts `m` to start typing. `[` / `]` step by 0.01 N. Points below the threshold still show their number, in the idle color.
- `,` / `.`: number of samples kept on each chart
- `t`: cycle the time axis through ms / s / frames
- Scale: Auto / 1N / 5N / 10N / 30N, shared by the charts and the heat colors
- `c`: clear selected curves
- Esc: quit
