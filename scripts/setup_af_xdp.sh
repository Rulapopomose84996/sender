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
  case "$driver" in
    *)
      printf 'skip\n'
      ;;
  esac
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
  command -v ip >/dev/null 2>&1 || die "ip command is required for attach mode"

  local obj
  obj=$(ensure_attach_object)
  ip link set dev "$ifname" xdpdrv obj "$obj" sec xdp
}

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
