#!/usr/bin/env bash
set -euo pipefail

# Target a specific display (get from ddcutil detect).
DISPLAY_NUM="${DISPLAY_NUM:-1}"

usage() {
  cat <<'EOF'
Usage: ./ddcutil_hdmi.sh <command> [args...]

Commands:
  detect                  List DDC/CI-capable displays
  capabilities            Print monitor MCCS capabilities
  status                  Show brightness, contrast, volume, and mute
  brightness [value]      Get brightness, or set (e.g. 50, +10, -10)
  contrast [value]        Get contrast, or set (e.g. 50, +5, -5)
  volume [value]          Get speaker volume, or set (e.g. 30, +5, -5)
  mute [get|on|off]       Get mute state, mute (01), or unmute (02)
  get <code>              Get an arbitrary VCP code in hex (e.g. 10, 62, 60)
  set <code> <value>      Set an arbitrary VCP code

Environment:
  DISPLAY_NUM             ddcutil display number (default: 1)
EOF
}

if ! command -v ddcutil >/dev/null 2>&1; then
  echo "Error: ddcutil is not installed." >&2
  exit 1
fi

set_or_get_vcp() {
  local code="$1"
  local value="${2:-}"
  if [[ -z "$value" ]]; then
    ddcutil --display "$DISPLAY_NUM" getvcp "$code"
  elif [[ "$value" == +* ]]; then
    ddcutil --display "$DISPLAY_NUM" setvcp "$code" + "${value#+}"
  elif [[ "$value" == -* ]]; then
    ddcutil --display "$DISPLAY_NUM" setvcp "$code" - "${value#-}"
  else
    ddcutil --display "$DISPLAY_NUM" setvcp "$code" "$value"
  fi
}

cmd="${1:-}"
shift || true

case "$cmd" in
  detect)
    ddcutil detect
    ;;
  capabilities)
    ddcutil --display "$DISPLAY_NUM" capabilities
    ;;
  status)
    ddcutil --display "$DISPLAY_NUM" getvcp 10 12 62 8D
    ;;
  brightness)
    set_or_get_vcp 10 "${1:-}"
    ;;
  contrast)
    set_or_get_vcp 12 "${1:-}"
    ;;
  volume)
    set_or_get_vcp 62 "${1:-}"
    ;;
  mute)
    state="${1:-get}"
    case "$state" in
      get) ddcutil --display "$DISPLAY_NUM" getvcp 8D ;;
      on)  ddcutil --display "$DISPLAY_NUM" setvcp 8D 01 ;;
      off) ddcutil --display "$DISPLAY_NUM" setvcp 8D 02 ;;
      *)   echo "Error: mute state must be get, on, or off." >&2; exit 2 ;;
    esac
    ;;
  get)
    if [[ $# -ne 1 ]]; then
      echo "Usage: ./ddcutil_hdmi.sh get <code>" >&2
      exit 2
    fi
    ddcutil --display "$DISPLAY_NUM" getvcp "$1"
    ;;
  set)
    if [[ $# -ne 2 ]]; then
      echo "Usage: ./ddcutil_hdmi.sh set <code> <value>" >&2
      exit 2
    fi
    ddcutil --display "$DISPLAY_NUM" setvcp "$1" "$2"
    ;;
  -h|--help|help|"")
    usage
    ;;
  *)
    echo "Unknown command: $cmd" >&2
    usage >&2
    exit 2
    ;;
esac
