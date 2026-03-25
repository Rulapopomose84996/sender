#!/usr/bin/env bash
set -euo pipefail

mode="auto"
ifname=""
driver_override=""
script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd -- "${script_dir}/.." && pwd)"
build_dir="${repo_root}/build"
decision_only=0

usage() {
  cat <<'EOF'
Usage: setup_af_xdp.sh [--ifname IFACE] [--driver DRIVER] [--build-dir DIR] [--mode auto|attach|skip] [--decision-only]

--mode auto    Decide from host facts and an optional override
--mode attach  Force the minimal XDP program attach path
--mode skip    Force an explicit skip of the attach path

Without --decision-only the script also prints a lightweight preflight summary for the selected interface.
EOF
}

die() {
  printf 'setup_af_xdp: %s\n' "$1" >&2
  exit 1
}

while [ $# -gt 0 ]; do
  case "$1" in
    --ifname)
      [ $# -ge 2 ] || die "--ifname requires a value"
      ifname=$2
      shift 2
      ;;
    --driver)
      [ $# -ge 2 ] || die "--driver requires a value"
      driver_override=$2
      shift 2
      ;;
    --build-dir)
      [ $# -ge 2 ] || die "--build-dir requires a value"
      build_dir=$2
      shift 2
      ;;
    --mode)
      [ $# -ge 2 ] || die "--mode requires a value"
      mode=$2
      shift 2
      ;;
    --decision-only)
      decision_only=1
      shift
      ;;
    --help|-h)
      usage
      exit 0
      ;;
    *)
      die "unknown argument: $1"
      ;;
  esac
done

case "$build_dir" in
  /*) ;;
  *) build_dir="${repo_root}/${build_dir}" ;;
esac

have_command() {
  command -v "$1" >/dev/null 2>&1
}

warn() {
  printf 'setup_af_xdp: warning: %s\n' "$1" >&2
}

require_runtime_commands() {
  local missing=0
  local cmd
  for cmd in ip ethtool awk uname id; do
    if ! have_command "$cmd"; then
      warn "missing command: $cmd"
      missing=1
    fi
  done

  return 0
}

current_uid() {
  if have_command id; then
    id -u
    return 0
  fi

  printf 'unknown\n'
}

summarize_interface() {
  [ -n "$ifname" ] || {
    warn "--ifname was not provided; interface summary is unavailable"
    return 0
  }

  printf 'setup_af_xdp: preflight interface=%s\n' "$ifname"

  if have_command ip; then
    if ! ip link show dev "$ifname" >/dev/null 2>&1; then
      warn "interface $ifname is not visible to ip link"
    else
      if have_command awk; then
        ip -details link show dev "$ifname" 2>/dev/null | awk '
          /state / { print "setup_af_xdp: link_state=" $0 }
          /mtu / { print "setup_af_xdp: link_details=" $0; exit }
        '
        ip addr show dev "$ifname" 2>/dev/null | awk '
          /^ *inet / { print "setup_af_xdp: addr=" $2 }
        '
      else
        warn "awk missing; cannot format link and address summary"
      fi
    fi
  fi

  local driver=""
  if [ -n "$driver_override" ]; then
    driver="$driver_override"
  elif have_command ethtool; then
    driver=$( (ethtool -i "$ifname" 2>/dev/null || true) | awk -F': ' '/^driver:/ {print $2; exit}' )
  fi

  if [ -n "$driver" ]; then
    printf 'setup_af_xdp: driver=%s\n' "$driver"
  else
    warn "could not determine driver for $ifname"
  fi

  if have_command ethtool; then
    if have_command awk; then
      (ethtool -i "$ifname" 2>/dev/null || true) | awk -F': ' '
        /^version:/ { print "setup_af_xdp: driver_version=" $2 }
        /^firmware-version:/ { print "setup_af_xdp: firmware=" $2 }
        /^bus-info:/ { print "setup_af_xdp: bus_info=" $2 }
      '
      (ethtool "$ifname" 2>/dev/null || true) | awk '
        /^Speed:/ { print "setup_af_xdp: speed=" $2 }
        /^Duplex:/ { print "setup_af_xdp: duplex=" $2 }
        /^Link detected:/ { print "setup_af_xdp: link_detected=" $3 }
      '
    else
      warn "awk missing; cannot format ethtool summary"
    fi
  else
    warn "ethtool missing; driver and link detail summary is incomplete"
  fi

  if [ "$(current_uid)" != "0" ]; then
    warn "running as non-root; AF_XDP attach and some diagnostics may fail without privileges"
  fi

  if [ -n "$driver" ] && ! known_attach_driver "$driver"; then
    warn "driver $driver is not in the known zero-copy attach list; zero-copy prerequisites may be missing"
  fi
}

detect_driver() {
  if [ -n "$driver_override" ]; then
    printf '%s\n' "$driver_override"
    return 0
  fi

  [ -n "$ifname" ] || return 0
  if ! command -v ethtool >/dev/null 2>&1; then
    return 0
  fi

  ethtool -i "$ifname" 2>/dev/null | awk -F': ' '/^driver:/ {print $2; exit}'
}

known_attach_driver() {
  case "$1" in
    i40e)
      return 0
      ;;
    ice)
      return 0
      ;;
    *)
      return 1
      ;;
  esac
}

decide_attach_path() {
  case "$mode" in
    attach)
      printf 'attach\n'
      return 0
      ;;
    skip)
      printf 'skip\n'
      return 0
      ;;
    auto)
      ;;
    *)
      die "unsupported mode: $mode"
      ;;
  esac

  if [ "${XDP_ATTACH_REQUIRED:-0}" = "1" ]; then
    local driver
    driver=$(detect_driver || true)
    if known_attach_driver "$driver"; then
      printf 'attach\n'
    else
      printf 'skip\n'
    fi
    return 0
  fi

  local driver
  driver=$(detect_driver || true)
  if known_attach_driver "$driver"; then
    printf 'attach\n'
  else
    printf 'skip\n'
  fi
}

attach_object_path() {
  printf '%s/xdp_prog.o\n' "$build_dir"
}

ensure_attach_object() {
  local obj
  obj=$(attach_object_path)
  if [ -f "$obj" ]; then
    printf '%s\n' "$obj"
    return 0
  fi

  if ! command -v cmake >/dev/null 2>&1; then
    die "cmake is required to build the XDP attach object"
  fi

  cmake --build "$build_dir" --target xdp_prog_bpf >/dev/null
  [ -f "$obj" ] || die "expected attach object at $obj after build"
  printf '%s\n' "$obj"
}

attach_xdp_program() {
  [ -n "$ifname" ] || die "--ifname is required when attach mode is selected"
  have_command ip || die "ip command is required for attach mode"

  local obj
  obj=$(ensure_attach_object)
  local attach_output=""
  if attach_output=$(ip link set dev "$ifname" xdpdrv obj "$obj" sec xdp 2>&1); then
    return 0
  fi

  if printf '%s' "$attach_output" | grep -qi 'already attached'; then
    warn "XDP program already attached on $ifname; reusing existing attachment"
    return 0
  fi

  printf '%s\n' "$attach_output" >&2
  return 1
}

require_runtime_commands

if [ "$decision_only" -eq 0 ]; then
  summarize_interface
fi

decision=$(decide_attach_path)
if [ "$decision_only" -eq 1 ]; then
  printf '%s\n' "$decision"
  exit 0
fi

case "$decision" in
  attach)
    printf 'setup_af_xdp: attach path selected for %s\n' "${ifname:-<unset>}"
    attach_xdp_program
    ;;
  skip)
    printf 'setup_af_xdp: attach path skipped for %s\n' "${ifname:-<unset>}"
    ;;
  *)
    die "unexpected decision: $decision"
    ;;
esac
