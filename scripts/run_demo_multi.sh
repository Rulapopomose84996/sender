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

backend="${DEMO_XDP_BACKEND:-auto}"
duration_sec="${DEMO_DURATION_SEC:-30}"
stats_interval_ms="${DEMO_STATS_INTERVAL_MS:-30000}"
run_until_stopped="${DEMO_RUN_UNTIL_STOPPED:-1}"
pattern="${DEMO_PATTERN:-counter}"
block_bytes="${DEMO_BLOCK_BYTES:-4096}"
blocks_per_burst="${DEMO_BLOCKS_PER_BURST:-1}"
burst_size="${DEMO_BURST_SIZE:-32}"

port0_ifname="${DEMO_PORT0_IFNAME:-sender0}"
port1_ifname="${DEMO_PORT1_IFNAME:-sender1}"
port2_ifname="${DEMO_PORT2_IFNAME:-sender2}"

port0_cpu="${DEMO_PORT0_CPU:-0}"
port1_cpu="${DEMO_PORT1_CPU:-1}"
port2_cpu="${DEMO_PORT2_CPU:-2}"

port0_target_gbps="${DEMO_PORT0_TARGET_GBPS:-6}"
port1_target_gbps="${DEMO_PORT1_TARGET_GBPS:-6}"
port2_target_gbps="${DEMO_PORT2_TARGET_GBPS:-6}"

port0_src_mac="${DEMO_PORT0_SRC_MAC:-9c:47:82:e1:36:dc}"
port0_dst_mac="${DEMO_PORT0_DST_MAC:-9c:47:82:e1:36:d0}"
port1_src_mac="${DEMO_PORT1_SRC_MAC:-9c:47:82:e1:36:dd}"
port1_dst_mac="${DEMO_PORT1_DST_MAC:-9c:47:82:e1:36:d1}"
port2_src_mac="${DEMO_PORT2_SRC_MAC:-9c:47:82:e1:36:de}"
port2_dst_mac="${DEMO_PORT2_DST_MAC:-9c:47:82:e1:36:d2}"

port0_src_ip="${DEMO_PORT0_SRC_IP:-172.20.11.11}"
port0_dst_ip="${DEMO_PORT0_DST_IP:-172.20.11.100}"
port1_src_ip="${DEMO_PORT1_SRC_IP:-172.20.12.12}"
port1_dst_ip="${DEMO_PORT1_DST_IP:-172.20.12.100}"
port2_src_ip="${DEMO_PORT2_SRC_IP:-172.20.13.13}"
port2_dst_ip="${DEMO_PORT2_DST_IP:-172.20.13.100}"

port0_src_port="${DEMO_PORT0_SRC_PORT:-9999}"
port0_dst_port="${DEMO_PORT0_DST_PORT:-9999}"
port1_src_port="${DEMO_PORT1_SRC_PORT:-9999}"
port1_dst_port="${DEMO_PORT1_DST_PORT:-9999}"
port2_src_port="${DEMO_PORT2_SRC_PORT:-9999}"
port2_dst_port="${DEMO_PORT2_DST_PORT:-9999}"

attached_ifaces=()
feedback_pid=""
feedback_state_file=""
feedback_listen_host="${DEMO_FEEDBACK_LISTEN_HOST:-0.0.0.0}"
feedback_listen_port="${DEMO_FEEDBACK_LISTEN_PORT:-9999}"

case "$duration_sec" in
  ''|*[!0-9]*)
    duration_sec=30
    ;;
esac

case "$stats_interval_ms" in
  ''|*[!0-9]*)
    stats_interval_ms=30000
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
    run_until_stopped=1
    ;;
esac

mkdir -p "$temp_root"
mkdir -p "$log_root"
timestamp="$(date '+%Y%m%d_%H%M%S')"
log_file="${log_root}/send_multi_${timestamp}.log"
display_log_file="$(relative_log_path "$repo_root" "$log_file")"
feedback_state_file="$(mktemp "${temp_root}/receiver_feedback_state.XXXXXX.json")"

cleanup() {
  if [ -n "$feedback_pid" ]; then
    kill "$feedback_pid" >/dev/null 2>&1 || true
    wait "$feedback_pid" >/dev/null 2>&1 || true
  fi
  local ifname
  for ifname in "${attached_ifaces[@]:-}"; do
    sudo -n ip link set dev "$ifname" xdp off >/dev/null 2>&1 || true
  done
  [ -n "$feedback_state_file" ] && rm -f "$feedback_state_file"
}
trap cleanup EXIT

if [ ! -f "${build_dir}/CMakeCache.txt" ]; then
  cmake -S "$repo_root" -B "$build_dir" >/dev/null
fi

if [ ! -x "$binary" ]; then
  cmake --build "$build_dir" --target demo_sender >/dev/null
fi

for ifname in "$port0_ifname" "$port1_ifname" "$port2_ifname"; do
  if [ "$backend" = "real" ]; then
    setup_output="$("${repo_root}/scripts/setup_af_xdp.sh" --ifname "$ifname" --mode attach 2>&1)"
    attached_ifaces+=("$ifname")
  else
    setup_output="$("${repo_root}/scripts/setup_af_xdp.sh" --ifname "$ifname" --mode skip 2>&1)"
  fi
  printf '%s\n' "$setup_output" >>"$log_file"
done

python3 "${script_dir}/receiver_feedback_monitor.py" \
  --listen-host "$feedback_listen_host" \
  --listen-port "$feedback_listen_port" \
  --state-file "$feedback_state_file" \
  --log-file "$log_file" >/dev/null 2>&1 &
feedback_pid=$!

DEMO_FEEDBACK_STATE_FILE="$feedback_state_file"
DEMO_FEEDBACK_MATCH_IP_sender0="$port0_dst_ip"
DEMO_FEEDBACK_MATCH_IP_sender1="$port1_dst_ip"
DEMO_FEEDBACK_MATCH_IP_sender2="$port2_dst_ip"
export DEMO_FEEDBACK_LISTEN_HOST DEMO_FEEDBACK_LISTEN_PORT DEMO_FEEDBACK_STATE_FILE
export DEMO_FEEDBACK_MATCH_IP_sender0 DEMO_FEEDBACK_MATCH_IP_sender1 DEMO_FEEDBACK_MATCH_IP_sender2

print_multi_run_status_block \
  "端口 0" \
  "$port0_ifname" \
  "$port0_src_ip" \
  "$port0_src_port" \
  "$port0_dst_ip" \
  "$port0_dst_port" \
  "$backend" \
  "$(format_decimal_value "$port0_target_gbps") Gbps" \
  "$display_log_file"

print_multi_run_status_block \
  "端口 1" \
  "$port1_ifname" \
  "$port1_src_ip" \
  "$port1_src_port" \
  "$port1_dst_ip" \
  "$port1_dst_port" \
  "$backend" \
  "$(format_decimal_value "$port1_target_gbps") Gbps" \
  "$display_log_file"

print_multi_run_status_block \
  "端口 2" \
  "$port2_ifname" \
  "$port2_src_ip" \
  "$port2_src_port" \
  "$port2_dst_ip" \
  "$port2_dst_port" \
  "$backend" \
  "$(format_decimal_value "$port2_target_gbps") Gbps" \
  "$display_log_file"

cmd=(
  "$binary"
  --multi-port \
  --port0-ifname "$port0_ifname" \
  --port0-queue-id 0 \
  --port0-src-mac "$port0_src_mac" \
  --port0-dst-mac "$port0_dst_mac" \
  --port0-src-ip "$port0_src_ip" \
  --port0-dst-ip "$port0_dst_ip" \
  --port0-src-port "$port0_src_port" \
  --port0-dst-port "$port0_dst_port" \
  --port0-cpu "$port0_cpu" \
  --port0-target-gbps "$port0_target_gbps" \
  --port1-ifname "$port1_ifname" \
  --port1-queue-id 0 \
  --port1-src-mac "$port1_src_mac" \
  --port1-dst-mac "$port1_dst_mac" \
  --port1-src-ip "$port1_src_ip" \
  --port1-dst-ip "$port1_dst_ip" \
  --port1-src-port "$port1_src_port" \
  --port1-dst-port "$port1_dst_port" \
  --port1-cpu "$port1_cpu" \
  --port1-target-gbps "$port1_target_gbps" \
  --port2-ifname "$port2_ifname" \
  --port2-queue-id 0 \
  --port2-src-mac "$port2_src_mac" \
  --port2-dst-mac "$port2_dst_mac" \
  --port2-src-ip "$port2_src_ip" \
  --port2-dst-ip "$port2_dst_ip" \
  --port2-src-port "$port2_src_port" \
  --port2-dst-port "$port2_dst_port" \
  --port2-cpu "$port2_cpu" \
  --port2-target-gbps "$port2_target_gbps" \
  --block-bytes "$block_bytes" \
  --blocks-per-burst "$blocks_per_burst" \
  --burst-size "$burst_size" \
  --duration-sec "$duration_sec" \
  --stats-interval-ms "$stats_interval_ms" \
  --pattern "$pattern"
)

if [ "$run_until_stopped" -eq 1 ]; then
  cmd+=(--run-until-stopped)
fi

if ! DEMO_XDP_BACKEND="$backend" stdbuf -oL -eL "${cmd[@]}" 2>&1 | pretty_print_demo_sender_stream "$log_file"; then
  exit 1
fi
