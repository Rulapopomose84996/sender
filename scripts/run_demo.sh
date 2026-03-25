#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd -- "${script_dir}/.." && pwd)"
build_dir="${repo_root}/build"
binary="${build_dir}/demo_sender"
temp_root="${repo_root}/tempdata"

ifname="${DEMO_IFNAME:-lo}"
backend="${DEMO_XDP_BACKEND:-auto}"
duration_sec="${DEMO_DURATION_SEC:-1}"
cpu="${DEMO_CPU:-0}"
rate_mode="${DEMO_RATE_MODE:-target-gbps}"
target_gbps="${DEMO_TARGET_GBPS:-10}"
target_pps="${DEMO_TARGET_PPS:-}"
attach_cleanup=0

case "$duration_sec" in
  ''|*[!0-9]*)
    duration_sec=1
    ;;
esac
if [ "$duration_sec" -gt 5 ]; then
  duration_sec=5
fi

mkdir -p "$temp_root"
run_dir="$(mktemp -d "${temp_root}/demo_sender.XXXXXX")"
log_file="${run_dir}/demo_sender.log"

cleanup() {
  if [ "$attach_cleanup" -eq 1 ]; then
    sudo -n ip link set dev "$ifname" xdp off >/dev/null 2>&1 || true
  fi
  rm -rf "$run_dir"
}
trap cleanup EXIT

if [ ! -f "${build_dir}/CMakeCache.txt" ]; then
  cmake -S "$repo_root" -B "$build_dir" >/dev/null
fi

if [ ! -x "$binary" ]; then
  cmake --build "$build_dir" --target demo_sender >/dev/null
fi

if [ "$backend" = "real" ]; then
  "${repo_root}/scripts/setup_af_xdp.sh" --ifname "$ifname" --mode attach
  attach_cleanup=1
else
  "${repo_root}/scripts/setup_af_xdp.sh" --ifname "$ifname" --mode skip
fi

rate_args=()
case "$rate_mode" in
  target-gbps)
    rate_args+=(--target-gbps "$target_gbps")
    ;;
  target-pps)
    rate_args+=(--target-pps "${target_pps:-1000000}")
    ;;
  best-effort)
    ;;
  *)
    echo "run_demo.sh: unsupported DEMO_RATE_MODE='$rate_mode'" >&2
    exit 1
    ;;
esac

if ! DEMO_XDP_BACKEND="$backend" "$binary" \
  --ifname "$ifname" \
  --queue-id 0 \
  --src-mac 02:00:00:00:00:01 \
  --dst-mac 02:00:00:00:00:02 \
  --src-ip 192.0.2.1 \
  --dst-ip 198.51.100.2 \
  --src-port 4000 \
  --dst-port 5000 \
  --block-bytes 4096 \
  --blocks-per-burst 1 \
  --burst-size 32 \
  --cpu "$cpu" \
  --duration-sec "$duration_sec" \
  --stats-interval-ms 1000 \
  --pattern counter \
  "${rate_args[@]}" >"$log_file" 2>&1; then
  cat "$log_file" >&2
  exit 1
fi

summary_line="$(grep -F 'demo_sender: summary' "$log_file" | tail -n 1 || true)"
if [ -n "$summary_line" ]; then
  printf '%s\n' "$summary_line"
else
  cat "$log_file"
fi
