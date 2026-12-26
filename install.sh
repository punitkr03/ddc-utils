#!/usr/bin/env bash
set -euo pipefail

REPO="${HDMI_DDC_REPO:-punitkr03/ddc-utils}"
AUTOSTART=0
REMOVE_AUTOSTART=0
VERSION=""

usage() {
  cat <<'EOF'
Usage: install.sh [options]

Options:
  --autostart      Enable launch on login (~/.config/autostart/hdmi-ddc.desktop)
  --no-autostart   Remove launch-on-login entry if present
  --version <tag>  Install a specific release tag (e.g. v0.1.0)
  -h, --help       Show this help

Environment:
  HDMI_DDC_REPO    GitHub repository in owner/repo format
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --autostart)      AUTOSTART=1; shift ;;
    --no-autostart)   REMOVE_AUTOSTART=1; shift ;;
    --version)
      [[ $# -ge 2 ]] || { echo "Error: --version requires a tag." >&2; exit 2; }
      VERSION="$2"; shift 2
      ;;
    -h|--help)        usage; exit 0 ;;
    *)                echo "Error: unknown option '$1'." >&2; usage >&2; exit 2 ;;
  esac
done

if [[ "$REPO" == "<owner>/<repo>" || "$REPO" != */* ]]; then
  echo "Error: set REPO in install.sh or pass HDMI_DDC_REPO=owner/repo." >&2
  exit 1
fi

case "$(uname -m)" in
  x86_64|amd64) ;;
  *)
    echo "Error: prebuilt packages are currently x86_64/amd64 only. Build from source (see README.md)." >&2
    exit 1
    ;;
esac

if command -v dnf >/dev/null 2>&1; then
  PKG_EXT="rpm"
  INSTALL_CMD=(sudo dnf install -y)
elif command -v apt-get >/dev/null 2>&1; then
  PKG_EXT="deb"
  INSTALL_CMD=(sudo apt-get install -y)
else
  echo "Error: unsupported package manager (expected dnf or apt-get). Build from source instead." >&2
  exit 1
fi

if [[ -n "$VERSION" ]]; then
  API_URL="https://api.github.com/repos/${REPO}/releases/tags/${VERSION}"
else
  API_URL="https://api.github.com/repos/${REPO}/releases/latest"
fi

echo "Fetching latest .${PKG_EXT} release from ${REPO}..."
RELEASE_JSON="$(curl -fsSL "$API_URL")"
ASSET_URL="$(printf '%s\n' "$RELEASE_JSON" | grep -oE "https://github\.com/[^\" ]+\.${PKG_EXT}" | head -n1 || true)"

if [[ -z "$ASSET_URL" ]]; then
  echo "Error: no .${PKG_EXT} asset found at ${API_URL}." >&2
  exit 1
fi

TMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TMP_DIR"' EXIT
PKG_FILE="${TMP_DIR}/$(basename "$ASSET_URL")"

echo "Downloading $(basename "$ASSET_URL")..."
curl -fL "$ASSET_URL" -o "$PKG_FILE"

echo "Installing package..."
"${INSTALL_CMD[@]}" "$PKG_FILE"

sudo modprobe i2c-dev || true
sudo udevadm control --reload-rules || true
sudo udevadm trigger --subsystem-match=i2c-dev || true

AUTOSTART_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/autostart"
AUTOSTART_FILE="${AUTOSTART_DIR}/hdmi-ddc.desktop"

if [[ "$REMOVE_AUTOSTART" -eq 1 ]]; then
  rm -f "$AUTOSTART_FILE"
  echo "Removed autostart entry: ${AUTOSTART_FILE}"
elif [[ "$AUTOSTART" -eq 1 ]]; then
  mkdir -p "$AUTOSTART_DIR"
  cp /usr/share/applications/hdmi-ddc.desktop "$AUTOSTART_FILE"
  echo "Enabled autostart: ${AUTOSTART_FILE}"
fi

echo "Done! Launch with 'hdmi-ddc-tray' or test with 'hdmi-ddc detect --all'."
