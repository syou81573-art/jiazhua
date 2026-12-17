## Software Prerequisites
### System Requirements
- **Architecture**: x86_64 (64-bit) only
- **Operating System**: Ubuntu 20.04 LTS, Ubuntu 22.04 LTS, or Ubuntu 24.04 LTS
- **C++ Standard**: C++17 or later
- **Python Support**: Python 3.10, Python 3.11, Python 3.12, Python 3.13

### License
By installing or using SharpaWave SDK you accept the terms in `LICENSE`.
Third-party components are listed in `NOTICE`.
After `dpkg -i`, see also `/opt/sharpa-wave-sdk/LICENSE` and
`/usr/share/doc/sharpa-wave-sdk/copyright`.

### System Dependencies
- **glibc**: Version 2.30 or later (Free Software Foundation)
- **CMake**: Version 3.11.0 or later


## SDK-based Demo 

The tactile output corresponds to tactile data at 30 Hz. Since tactile inference is performed inside the hand, there is no requirement on the computer's performance.

To obtain high-frame-rate tactile data at 180 Hz:

- The computer must be equipped with a high-performance graphics card (e.g., NVIDIA RTX 3060 or higher).

- Use SharpaWaveSDK_cuda instead. For details, refer to Steps to Acquire 180 Hz High-Frame-Rate Tactile Information.

### C++ Examples

1. install g++
```bash
sudo apt update
sudo apt install g++
```
2. Build the project:

#please run the c++ examples in the 'sample/c++' folder
```bash
cd sample/c++
make
```
4. Run wave example:
```bash
LD_LIBRARY_PATH=../../lib && ./build/sharpa_wave_example
```

5. Install OpenCV development headers (tactile C++ demos):
```bash
sudo apt install libopencv-dev
```

6. Run tactile demos (same roles as `sample/python/sharpa_tactile_fetch.py` and `sharpa_tactile_callback.py`):
```bash
LD_LIBRARY_PATH=../../lib && ./build/sharpa_tactile_fetch
LD_LIBRARY_PATH=../../lib && ./build/sharpa_tactile_callback
LD_LIBRARY_PATH=../../lib && ./build/sharpa_tactile_offline_stream --img-dir ../data/wave01_img
```
Fetch/callback open a combined window (LEFT/RIGHT hands). They auto-adapt to resultant (`RAW|DEFORM`), distributed / SE (`RAW|DEFORM|DIST_FORCE`, including `DEFORM3_SE`). Keys: **t** calibrate, **j** enable JPEG, **s** disable JPEG (JPEG keys disabled on SE), **ESC** exit.

`sharpa_tactile_offline_stream` needs **no live hand**. It replays numbered 240×320 grayscale RAW frames through host-side `OfflineStream` (first frame = reference). `--img-dir` is required; the SDK includes `sample/data/wave01_img` for a quick smoke test, and users should replace it with their own recording. Requires a host inference model (typically **sharpa-wave-sdk-cuda**).

To force board-side distributed force on a normal hand, connect with `sample/python/tactile_dist_force.json` as `SharpaWaveConfig.tactile_config_file` (`use_dist_force_model=true`, `infer_from_device=true`, 30 Hz).

The callback example also prints `tactile_summary()` before shutdown. Latency lines appear in the terminal periodically.



### Python Examples

Requires the **sharpa-wave-sdk** deb. Samples use `sys.path.insert(0, '/opt/sharpa-wave-sdk/python')` so the matching `sharpa.cpython-<py>-<arch>-linux-gnu.so` is found next to your Python version.

1. Optional — if the dynamic linker does not resolve bundled libs:
```bash
export LD_LIBRARY_PATH=/opt/sharpa-wave-sdk/lib:$LD_LIBRARY_PATH
```
2. Run wave example:
```bash
python3 sample/python/sharpa_wave_example.py
```
The motion examples detect W01 (22 joints) and W02 (21 joints) from the connected
device SN. W02 omits `pinky_CMC`; later pinky joints keep their protocol order.
The same layout selection applies to `sample/python/sharpa_wave_mit_control_example.py`
and `sample/c++/sharpa_wave_example.cc`. These examples move the hand, so use a
clear work area before running them.
3. Run tactile demos (fetch or callback):

```bash
python3 sample/python/sharpa_tactile_fetch.py
python3 sample/python/sharpa_tactile_callback.py
python3 sample/python/sharpa_tactile_offline_stream.py --img-dir sample/data/wave01_img
```
The scripts auto-adapt layout for resultant and distributed/SE tactile. Optional config for enabling board-side distributed force on normal hands: `sample/python/tactile_dist_force.json`.

`sharpa_tactile_offline_stream.py` uses `OfflineStream` / `OfflineSetting` from the `sharpa` package (host inference, no device). `--img-dir` is required; the bundled `sample/data/wave01_img` can be used for a quick smoke test. It has the same data layout and CUDA-model requirements as the C++ offline sample.

The frame rate and latency statistics will be displayed in terminal:
```
sdk got frame: 540 in 3.015814781188965 s, frame rate: 30.05608904374049
user got frame: 539 in 3.015814781188965 s, frame rate: 29.72450369365947
```
Press the Esc key to exit the script.

### W02 E-SKIN

Right-hand wave02-poc (MOzi) electronic skin: 281 contact points, force from `ELECSKIN_FORCE` in newtons. Click a point to add a chart; click the chart **x** to remove it. More detail: `sample/W02_ESKIN.md`.

Python:

```bash
pip install -r sample/python/requirements.txt
python3 sample/python/sharpa_eskin_w02_interactive.py
```

C++ (from `sample/c++`, after `sudo apt install libopencv-dev`):

```bash
make w02
LD_LIBRARY_PATH=../../lib ./build/sharpa_eskin_w02_interactive
```

`./build/sharpa_eskin_w02_interactive --check-layout` only checks that the layout file parses (281 points) and does not open a device.

### ROS 2 Examples (`sample/ROS`)

Requires **ROS 2 Humble** (Ubuntu 22.04) and the matching Python (**3.10**). Do not use a newer system `python3` — Humble’s `rclpy` bindings are built for 3.10 only.

```bash
sudo apt install -y ros-humble-cv-bridge ros-humble-sensor-msgs ros-humble-geometry-msgs

cd sample/ROS
bash run_server.sh          # terminal 1 — SDK <-> ROS bridge
bash run_client.sh --demo   # terminal 2 — joint motion demo
```

Close Sharpa Pilot before starting the server (only one SDK client can control the hand). See `sample/ROS/README.md` for topics, poses, and FAQ (including the `libfmt` / Python version notes).

