# AGENTS.md

Instructions for AI coding agents setting up, installing, verifying, or modifying this repository.

## Project Overview

Lightweight **C++20** CLI (`hdmi-ddc`) and **Qt 6 Widgets** system tray app (`hdmi-ddc-tray`) for controlling external HDMI/DisplayPort monitors on Linux over DDC/CI (`/dev/i2c-*`).

```text
.
├── AGENTS.md
├── README.md
├── ddcutil_hdmi.sh                # Standalone Bash wrapper around ddcutil
├── .github/workflows/release.yml  # Push/merge to main -> Fedora .rpm + Ubuntu 24.04 .deb release
└── cpp/
    ├── CMakeLists.txt             # C++20 build (auto-skips tray if Qt6::Widgets is absent)
    ├── resources/
    │   ├── hdmi-ddc.svg           # Embedded app & tray icon
    │   └── resources.qrc
    ├── src/
    │   ├── ddc/                   # ddc_core static library (zero Qt dependency)
    │   │   ├── protocol.hpp/.cpp      # Addressing (0x37/0x6E/0x51/0x50), opcodes (0x01/0x02/0x03/0x0C/0xF3)
    │   │   ├── discovery.hpp/.cpp     # /sys/class/drm scan, /dev/i2c-N symlink, EDID parser, modes
    │   │   ├── transport.hpp/.cpp     # RAII fd, ioctl 0x0703/0x0706, retries, clamp, step, 0x0C, 0xF3
    │   │   └── capabilities.hpp/.cpp  # Chunked 0xF3 parser + VCP/input/preset/mute labels
    │   ├── cli/                   # hdmi-ddc CLI (args, commands, main)
    │   └── tray/                  # hdmi-ddc-tray Qt 6 app (worker, popup, info_window, main)
    ├── tests/
    │   └── test_ddc.cpp           # Unit tests (no physical monitor required)
    └── packaging/
        ├── hdmi-ddc.desktop
        ├── i2c-dev.conf           # /etc/modules-load.d/i2c-dev.conf
        ├── 99-hdmi-ddc.rules      # /etc/udev/rules.d/99-hdmi-ddc.rules
        └── nfpm.yaml              # .rpm and .deb spec
```

## 1. Setup & Build

Always run read-only environment checks first:
- Compiler & tools: `command -v cmake ctest g++ pkg-config`
- Monitor buses & permissions: `ls -l /dev/i2c-* /sys/class/drm/`
- Confirm `cmake --version` works; fall back to `/usr/bin/cmake` and `/usr/bin/ctest` if a `PATH` shim fails.

### Install Build Dependencies
Ask for confirmation before running `sudo` commands:
- **Fedora / RHEL:**
  ```bash
  sudo dnf install cmake gcc-c++ qt6-qtbase-devel qt6-qtsvg
  ```
- **Debian / Ubuntu (24.04+):**
  ```bash
  sudo apt update && sudo apt install cmake g++ qt6-base-dev libqt6svg6
  ```
- **Arch Linux:**
  ```bash
  sudo pacman -S cmake gcc qt6-base qt6-svg
  ```

*(For CLI-only builds, Qt 6 packages are optional — CMake automatically skips `hdmi-ddc-tray` when `Qt6::Widgets` is missing.)*

### Configure, Build, and Test
```bash
cd cpp
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Verify on real hardware (read-only first):
```bash
./build/hdmi-ddc detect --all
./build/hdmi-ddc info --all
./build/hdmi-ddc caps
./build/hdmi-ddc status
```

## 2. Installing for the User

Offer the option that matches the user's preference:

### Option A — Install Prebuilt Package (GitHub Releases)
Check the repository's Releases page for the latest `.rpm` (Fedora) or `.deb` (Ubuntu/Debian):
- **Fedora:** `sudo dnf install ./hdmi-ddc-*.rpm`
- **Debian / Ubuntu:** `sudo apt install ./hdmi-ddc_*.deb`

Packages install:
- `/usr/bin/hdmi-ddc` and `/usr/bin/hdmi-ddc-tray`
- `/usr/share/applications/hdmi-ddc.desktop`
- `/usr/share/icons/hicolor/scalable/apps/hdmi-ddc.svg`
- `/etc/modules-load.d/i2c-dev.conf`
- `/etc/udev/rules.d/99-hdmi-ddc.rules`

### Option B — System Install From Source
```bash
sudo cmake --install cpp/build --prefix /usr
sudo cp cpp/packaging/hdmi-ddc.desktop /usr/share/applications/hdmi-ddc.desktop
sudo cp cpp/packaging/i2c-dev.conf /etc/modules-load.d/i2c-dev.conf
sudo cp cpp/packaging/99-hdmi-ddc.rules /etc/udev/rules.d/99-hdmi-ddc.rules
sudo modprobe i2c-dev
sudo udevadm control --reload-rules && sudo udevadm trigger --subsystem-match=i2c-dev
```

### Option C — User-Local Install (No Root for Binaries)
Useful for testing without overwriting `/usr`:
```bash
mkdir -p ~/.local/bin ~/.local/share/applications ~/.local/share/icons/hicolor/scalable/apps
cp cpp/build/hdmi-ddc cpp/build/hdmi-ddc-tray ~/.local/bin/
cp cpp/resources/hdmi-ddc.svg ~/.local/share/icons/hicolor/scalable/apps/hdmi-ddc.svg
sed "s|^Exec=hdmi-ddc-tray|Exec=$HOME/.local/bin/hdmi-ddc-tray|" \
  cpp/packaging/hdmi-ddc.desktop > ~/.local/share/applications/hdmi-ddc.desktop
```
*(Silences `Could not register app ID: App info not found for 'hdmi-ddc'` from `xdg-desktop-portal` when launching `hdmi-ddc-tray`.)*

To autostart at login, copy `hdmi-ddc.desktop` into `~/.config/autostart/`.

## 3. Troubleshooting Checklist

- **Permission denied on `/dev/i2c-*`:**
  1. Ensure `i2c-dev` is loaded (`sudo modprobe i2c-dev`).
  2. Either install `cpp/packaging/99-hdmi-ddc.rules` and reload udev, or add the user to the `i2c` group (`sudo usermod -aG i2c "$USER"` and re-login).
- **No external display found / monitor unresponsive:**
  1. Verify **DDC/CI** is enabled in the monitor's OSD menu.
  2. Some HDMI docks/KVMs/splitters strip DDC I²C or DisplayPort AUX-to-I²C tunneling; test with a direct cable.
  3. Pass `--force` (CLI) or check **Use I2C_SLAVE_FORCE (0x0706)** (tray) only if the kernel reports `EBUSY`.
- **RGB Gain sliders don't change colors:**
  Switch **Color Preset (`0x14`)** to `User 1` (`0x0B`) — fixed presets (`6500K`/`7500K`/`9300K`) often lock RGB gain on monitor firmware.
- **No `Qt6::Widgets` / missing SVG tray icon:**
  Ensure `qt6-qtsvg` (Fedora) / `libqt6svg6` (Ubuntu/Debian) is installed.
- **VS Code red squigglies on `#include`:**
  `CMakeLists.txt` enables `CMAKE_EXPORT_COMPILE_COMMANDS`. Run the configure command once so `cpp/build/compile_commands.json` exists, then point IntelliSense / `clangd` at `cpp/build`.

## 4. Coding Conventions & Hardware Safety

- **Keep `ddc_core` dependency-free:** Pure C++20 + POSIX + `<linux/i2c-dev.h>`. Never add Qt includes inside `cpp/src/ddc/`.
- **Do not block the UI thread:** Route all `/dev/i2c-*` I/O through `DdcWorker` on its `QThread` (each transaction sleeps 40–50 ms).
- **Send-on-release sliders:** Keep `sliderReleased` for pointer drags and the 150 ms single-shot timer for non-drag wheel/keyboard changes when `!slider->isSliderDown()`.
- **Never auto-send `0x0C` (Save Settings):** Sending `0x0C` on slider drags wears out monitor EEPROM/NVRAM. Only trigger it from explicit user action.
- **Trust `0x01` replies over `0xF3` claims:** Some monitors advertise a VCP code in `0xF3` (e.g., `0x8D` Mute) but return `RC=0x01` (`UnsupportedVcpError`) when queried. Handle `UnsupportedVcpError` cleanly without retrying and hide unsupported UI controls.
- **Always clamp `step_vcp`:** Clamp to `[0, max_val]` using the monitor's reported `max_value` (never hardcode `100`).
- **Keep CLI modular & flag-order independent:** Keep parsing in `cpp/src/cli/args.*`, command logic in `cpp/src/cli/commands.*`, and dispatch in `cpp/src/cli/main.cpp`.
- **Tests:** Add/update unit tests in `cpp/tests/test_ddc.cpp` for any change to packet framing, checksums, EDID parsing, discovery, capabilities parsing, or clamping, and re-run `ctest` before finishing.
- **Packaging:** Keep Ubuntu 24.04 package names (`libqt6widgets6t64`, `libqt6gui6t64`, `libqt6core6t64`, `libqt6svg6`) and Fedora names (`qt6-qtbase-gui`, `qt6-qtbase`, `qt6-qtsvg`) updated in `cpp/packaging/nfpm.yaml`.
