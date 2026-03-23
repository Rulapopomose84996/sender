#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd -- "${script_dir}/.." && pwd)"
build_dir="${repo_root}/build"
binary="${build_dir}/demo_sender"

ifname="${DEMO_IFNAME:-lo}"

if [ ! -f "${build_dir}/CMakeCache.txt" ]; then
  cmake -S "$repo_root" -B "$build_dir" >/dev/null
fi

if [ ! -x "$binary" ]; then
  cmake --build "$build_dir" --target demo_sender >/dev/null
fi

"${repo_root}/scripts/setup_af_xdp.sh" --ifname "$ifname" --decision-only

"$binary" \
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
  --cpu 0 \
  --duration-sec 1 \
  --stats-interval-ms 1000 \
  --pattern counter \
  --target-gbps 10
