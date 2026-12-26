# HDMI DDC/CI Monitor Control

Lightweight **C++20 CLI** (`hdmi-ddc`) and **Qt 6 system tray app** (`hdmi-ddc-tray`) for controlling external HDMI/DisplayPort monitors on Linux over DDC/CI (`/dev/i2c-*`).

> **Interactive visual guide:** [How DDC/CI Works With Modern Monitors](https://punitkr03.github.io/ddc-utils/) *(source in [`docs/index.html`](docs/index.html), includes a downloadable 1:1 LinkedIn summary GIF)*

## Features
- **Zero-dependency core (`ddc_core`):** Linux `<linux/i2c-dev.h>` transport (`0x37` slave, `0x6E` write / `0x50` reply XOR framing), DRM/EDID discovery, and chunked `0xF3` capabilities parsing.
- **CLI (`hdmi-ddc`):** Control brightness (`0x10`), contrast (`0x12`), volume (`0x62`), mute (`0x8D`), input source (`0x60`), color preset (`0x14`), explicit NVRAM save (`0x0C`), and arbitrary VCP codes.
- **Qt 6 System Tray (`hdmi-ddc-tray`):**
  - Lives in the taskbar with a compact popup (brightness, contrast, RGB gain, volume, mute, input, color preset, and explicit **Save `0x0C`**).
  - **Send-on-release** sliders (with short timer coalescing for wheel/arrow keys) to avoid flooding the I²C bus.
  - Lazily opened **Display Info** window listing all connected monitors (EDID identity, modes, DDC/CI health, telemetry, and `0xF3` features).
  - Closing the window leaves the app running in the tray.
- **Standalone helper:** [`ddcutil_hdmi.sh`](ddcutil_hdmi.sh) is a minimal Bash wrapper around `ddcutil`.

## Install

### Option 1 — Install with an AI Agent *(copy & paste)*
Paste this into Claude Code, Codex, Cursor, Antigravity, or any coding agent:

```text
Read AGENTS.md in https://github.com/punitkr03/ddc-utils (clone it if not
already local) and install hdmi-ddc and hdmi-ddc-tray for my Linux distro.
Prefer the prebuilt .rpm/.deb from GitHub Releases if available (otherwise
build from source with CMake), verify with read-only `hdmi-ddc detect --all`
and `hdmi-ddc status`, and ask me before running any sudo commands or
enabling autostart on login.
```

### Option 2 — Download `.rpm` / `.deb` (GitHub Releases)
Download the matching package from the repository's **Releases** page:
- **Fedora / RHEL (`.rpm`):**
  ```bash
  sudo dnf install ./hdmi-ddc-*.rpm
  ```
- **Debian / Ubuntu 24.04 (`.deb`):**
  ```bash
  sudo apt install ./hdmi-ddc_*.deb
  ```

### Option 3 — Quick install script (`curl`)
*(Review [`install.sh`](install.sh) first if you prefer not to pipe scripts into `bash`.)*
```bash
curl -fsSL https://raw.githubusercontent.com/punitkr03/ddc-utils/main/install.sh | bash
```
To also launch `hdmi-ddc-tray` automatically on login (`~/.config/autostart/hdmi-ddc.desktop`):
```bash
curl -fsSL https://raw.githubusercontent.com/punitkr03/ddc-utils/main/install.sh | bash -s -- --autostart
```

*(Pass `--no-autostart` to remove the login entry, or `--version v0.1.0` to pin a release tag.)*

## Prerequisites
1. Enable **DDC/CI** in your monitor's OSD menu.
2. Load `i2c-dev` (`sudo modprobe i2c-dev`) and ensure your user can access `/dev/i2c-*` (packages install `/etc/modules-load.d/i2c-dev.conf` and a udev `uaccess` rule automatically).
3. Install build dependencies:
   - **Fedora:** `sudo dnf install cmake gcc-c++ qt6-qtbase-devel`
   - **Debian / Ubuntu:** `sudo apt install cmake g++ qt6-base-dev`

## Build & Test
```bash
cd cpp
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```
If Qt 6 dev headers are not installed, CMake still builds `ddc_core`, `hdmi-ddc`, and `test_ddc`.

## Usage
```bash
./cpp/build/hdmi-ddc detect --all
./cpp/build/hdmi-ddc info --all
./cpp/build/hdmi-ddc caps
./cpp/build/hdmi-ddc status
./cpp/build/hdmi-ddc brightness set 50
./cpp/build/hdmi-ddc brightness step -10
./cpp/build/hdmi-ddc save
./cpp/build/hdmi-ddc-tray
```
Pass `--force` to use `I2C_SLAVE_FORCE` (`0x0706`) if a driver reports the address as busy.

## Layout & Packaging
- `cpp/src/ddc/` — `ddc_core` static library (zero Qt dependency): `protocol`, `discovery`, `transport`, `capabilities`
- `cpp/src/cli/` — `hdmi-ddc` CLI binary (`args`, `commands`, `main`)
- `cpp/src/tray/` — `hdmi-ddc-tray` Qt 6 Widgets app (`worker`, `popup`, `info_window`, `main`)
- `cpp/resources/` — embedded SVG tray & launcher icon (`hdmi-ddc.svg`, `resources.qrc`)
- `cpp/tests/test_ddc.cpp` — unit tests (packet/checksum framing, `0x0C`, `0xF3`, EDID/DRM discovery, clamping)
- `cpp/packaging/` — `hdmi-ddc.desktop`, `i2c-dev.conf` (`/etc/modules-load.d/`), `99-hdmi-ddc.rules` (`/etc/udev/rules.d/`), and `nfpm.yaml` (`.rpm` / `.deb`)

## Releases
Every push or merge to `main` triggers [`.github/workflows/release.yml`](.github/workflows/release.yml), which builds and tests in Fedora and Ubuntu 24.04 containers and publishes both `.rpm` and `.deb` packages to GitHub Releases.
