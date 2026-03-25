#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd -- "${script_dir}/.." && pwd)"
build_dir="${repo_root}/build"
binary="${build_dir}/demo_sender"
temp_root="${repo_root}/tempdata"

backend="${DEMO_XDP_BACKEND:-auto}"
duration_sec="${DEMO_DURATION_SEC:-30}"
stats_interval_ms="${DEMO_STATS_INTERVAL_MS:-30000}"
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

port0_src_port="${DEMO_PORT0_SRC_PORT:-4010}"
port0_dst_port="${DEMO_PORT0_DST_PORT:-5010}"
port1_src_port="${DEMO_PORT1_SRC_PORT:-4011}"
port1_dst_port="${DEMO_PORT1_DST_PORT:-5011}"
port2_src_port="${DEMO_PORT2_SRC_PORT:-4012}"
port2_dst_port="${DEMO_PORT2_DST_PORT:-5012}"

attached_ifaces=()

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

mkdir -p "$temp_root"
run_dir="$(mktemp -d "${temp_root}/demo_sender_multi.XXXXXX")"
log_file="${run_dir}/demo_sender_multi.log"

cleanup() {
  local ifname
  for ifname in "${attached_ifaces[@]:-}"; do
    sudo -n ip link set dev "$ifname" xdp off >/dev/null 2>&1 || true
  done
  rm -rf "$run_dir"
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
    "${repo_root}/scripts/setup_af_xdp.sh" --ifname "$ifname" --mode attach
    attached_ifaces+=("$ifname")
  else
    "${repo_root}/scripts/setup_af_xdp.sh" --ifname "$ifname" --mode skip
  fi
done

if ! DEMO_XDP_BACKEND="$backend" "$binary" \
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
  --pattern "$pattern" >"$log_file" 2>&1; then
  cat "$log_file" >&2
  exit 1
fi

grep -E 'demo_sender: (kind=heartbeat|kind=final|kind=aggregate)' "$log_file" || cat "$log_file"
