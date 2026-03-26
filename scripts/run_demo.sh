#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd -- "${script_dir}/.." && pwd)"
build_dir="${repo_root}/build"
binary="${build_dir}/demo_sender"
temp_root="${repo_root}/tempdata"
log_root="${DEMO_LOG_DIR:-${repo_root}/logs}"

# shellcheck source=./terminal_log_helpers.sh
source "${script_dir}/terminal_log_helpers.sh"

ifname="${DEMO_IFNAME:-lo}"
backend="${DEMO_XDP_BACKEND:-auto}"
duration_sec="${DEMO_DURATION_SEC:-1}"
run_until_stopped="${DEMO_RUN_UNTIL_STOPPED:-0}"
stats_interval_ms="${DEMO_STATS_INTERVAL_MS:-}"
cpu="${DEMO_CPU:-0}"
rate_mode="${DEMO_RATE_MODE:-target-gbps}"
target_gbps="${DEMO_TARGET_GBPS:-10}"
target_pps="${DEMO_TARGET_PPS:-}"
attach_cleanup=0
feedback_pid=""
feedback_state_file=""
feedback_listen_host="${DEMO_FEEDBACK_LISTEN_HOST:-0.0.0.0}"
feedback_listen_port="${DEMO_FEEDBACK_LISTEN_PORT:-9999}"

default_src_mac="02:00:00:00:00:01"
default_dst_mac="02:00:00:00:00:02"
default_src_ip="192.0.2.1"
default_dst_ip="198.51.100.2"
default_src_port="4000"
default_dst_port="9999"

case "$ifname" in
  sender0)
    default_src_mac="9c:47:82:e1:36:dc"
    default_dst_mac="9c:47:82:e1:36:d0"
    default_src_ip="172.20.11.11"
    default_dst_ip="172.20.11.100"
    default_src_port="9999"
    default_dst_port="9999"
    ;;
  sender1)
    default_src_mac="9c:47:82:e1:36:dd"
    default_dst_mac="9c:47:82:e1:36:d1"
    default_src_ip="172.20.12.12"
    default_dst_ip="172.20.12.100"
    default_src_port="9999"
    default_dst_port="9999"
    ;;
  sender2)
    default_src_mac="9c:47:82:e1:36:de"
    default_dst_mac="9c:47:82:e1:36:d2"
    default_src_ip="172.20.13.13"
    default_dst_ip="172.20.13.100"
    default_src_port="9999"
    default_dst_port="9999"
    ;;
esac

src_mac="${DEMO_SRC_MAC:-$default_src_mac}"
dst_mac="${DEMO_DST_MAC:-$default_dst_mac}"
src_ip="${DEMO_SRC_IP:-$default_src_ip}"
dst_ip="${DEMO_DST_IP:-$default_dst_ip}"
src_port="${DEMO_SRC_PORT:-$default_src_port}"
dst_port="${DEMO_DST_PORT:-$default_dst_port}"

case "$duration_sec" in
  ''|*[!0-9]*)
    duration_sec=1
    ;;
esac
case "$run_until_stopped" in
  1|true|TRUE|yes|YES)
    run_until_stopped=1
    ;;
  0|false|FALSE|no|NO)
    run_until_stopped=0
    ;;
  *)
    run_until_stopped=0
    ;;
esac
if [ -z "$stats_interval_ms" ]; then
  if [ "$run_until_stopped" -eq 1 ]; then
    stats_interval_ms=30000
  else
    stats_interval_ms=1000
  fi
fi
case "$stats_interval_ms" in
  ''|*[!0-9]*)
    if [ "$run_until_stopped" -eq 1 ]; then
      stats_interval_ms=30000
    else
      stats_interval_ms=1000
    fi
    ;;
esac
if [ "$run_until_stopped" -eq 1 ] && [ "${DEMO_STATS_INTERVAL_MS+x}" != "x" ]; then
  stats_interval_ms=30000
fi
if [ "$run_until_stopped" -eq 0 ] && [ "$duration_sec" -gt 5 ]; then
  duration_sec=5
fi

mkdir -p "$temp_root"
mkdir -p "$log_root"
timestamp="$(date '+%Y%m%d_%H%M%S')"
log_file="${log_root}/send_${ifname}_${timestamp}.log"
display_log_file="$(relative_log_path "$repo_root" "$log_file")"
feedback_state_file="$(mktemp "${temp_root}/receiver_feedback_state.XXXXXX.json")"

cleanup() {
  if [ -n "$feedback_pid" ]; then
    kill "$feedback_pid" >/dev/null 2>&1 || true
    wait "$feedback_pid" >/dev/null 2>&1 || true
  fi
  if [ "$attach_cleanup" -eq 1 ]; then
    sudo -n ip link set dev "$ifname" xdp off >/dev/null 2>&1 || true
  fi
  [ -n "$feedback_state_file" ] && rm -f "$feedback_state_file"
}
trap cleanup EXIT

if [ ! -f "${build_dir}/CMakeCache.txt" ]; then
  cmake -S "$repo_root" -B "$build_dir" >/dev/null
fi

if [ ! -x "$binary" ]; then
  cmake --build "$build_dir" --target demo_sender >/dev/null
fi

if [ "$backend" = "real" ]; then
  setup_output="$("${repo_root}/scripts/setup_af_xdp.sh" --ifname "$ifname" --mode attach 2>&1)"
  attach_cleanup=1
else
  setup_output="$("${repo_root}/scripts/setup_af_xdp.sh" --ifname "$ifname" --mode skip 2>&1)"
fi

printf '%s\n' "$setup_output" >>"$log_file"

python3 "${script_dir}/receiver_feedback_monitor.py" \
  --listen-host "$feedback_listen_host" \
  --listen-port "$feedback_listen_port" \
  --state-file "$feedback_state_file" \
  --log-file "$log_file" >/dev/null 2>&1 &
feedback_pid=$!

rate_args=()
target_label="不限速"
case "$rate_mode" in
  target-gbps)
    rate_args+=(--target-gbps "$target_gbps")
    target_label="$(format_decimal_value "$target_gbps") Gbps"
    ;;
  target-pps)
    rate_args+=(--target-pps "${target_pps:-1000000}")
    target_label="${target_pps:-1000000} pps"
    ;;
  best-effort)
    ;;
  *)
    echo "run_demo.sh: unsupported DEMO_RATE_MODE='$rate_mode'" >&2
    exit 1
    ;;
esac

cmd=(
  "$binary"
  --ifname "$ifname" \
  --queue-id 0 \
  --src-mac "$src_mac" \
  --dst-mac "$dst_mac" \
  --src-ip "$src_ip" \
  --dst-ip "$dst_ip" \
  --src-port "$src_port" \
  --dst-port "$dst_port" \
  --block-bytes 4096 \
  --blocks-per-burst 1 \
  --burst-size 32 \
  --cpu "$cpu" \
  --duration-sec "$duration_sec" \
  --stats-interval-ms "$stats_interval_ms" \
  --pattern counter \
  "${rate_args[@]}"
)

if [ "$run_until_stopped" -eq 1 ]; then
  cmd+=(--run-until-stopped)
fi

DEMO_TERMINAL_IFNAME="$ifname"
DEMO_FEEDBACK_STATE_FILE="$feedback_state_file"
DEMO_FEEDBACK_MATCH_IP="$dst_ip"
export DEMO_FEEDBACK_LISTEN_HOST DEMO_FEEDBACK_LISTEN_PORT DEMO_FEEDBACK_STATE_FILE DEMO_FEEDBACK_MATCH_IP DEMO_TERMINAL_IFNAME
print_single_run_status_block \
  "$ifname" \
  "$src_ip" \
  "$src_port" \
  "$dst_ip" \
  "$dst_port" \
  "$backend" \
  "$target_label" \
  "$display_log_file"

if [ "$run_until_stopped" -eq 1 ]; then
  if ! DEMO_XDP_BACKEND="$backend" stdbuf -oL -eL "${cmd[@]}" 2>&1 | pretty_print_demo_sender_stream "$log_file"; then
    exit 1
  fi
else
  if ! DEMO_XDP_BACKEND="$backend" stdbuf -oL -eL "${cmd[@]}" 2>&1 | pretty_print_demo_sender_stream "$log_file"; then
    exit 1
  fi
fi
