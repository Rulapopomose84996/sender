#!/usr/bin/env bash
set -euo pipefail

section() {
  printf '## %s\n\n' "$1"
}

file_probe() {
  local path=$1
  if [ -f "$path" ]; then
    printf -- '- `%s`: present\n' "$path"
  else
    printf -- '- `%s`: missing\n' "$path"
  fi
}

command_probe() {
  local label=$1
  local bin=$2
  shift 2
  printf -- '- `%s`: ' "$label"
  if ! command -v "$bin" >/dev/null 2>&1; then
    printf 'missing command (`%s` not found)\n' "$bin"
    return 0
  fi

  local out rc
  set +e
  out=$("$bin" "$@" 2>&1)
  rc=$?
  set -e

  if [ -n "$out" ]; then
    printf '%s\n' "$(printf '%s\n' "$out" | head -n 1)"
  else
    printf 'present\n'
  fi

  if [ "$rc" -ne 0 ]; then
    printf '  exit code: %s\n' "$rc"
  fi
}

shell_probe() {
  local label=$1
  local snippet=$2
  printf '### %s\n\n' "$label"

  local out rc
  set +e
  out=$(bash --noprofile --norc -c "$snippet" 2>&1)
  rc=$?
  set -e

  printf '```text\n%s\n```\n' "$out"
  if [ "$rc" -ne 0 ]; then
    printf '\n'
    printf -- '- exit code: `%s`\n' "$rc"
  fi
  printf '\n'
}

iface_list() {
  if command -v ip >/dev/null 2>&1; then
    ip -br link | awk '{print $1}'
  else
    printf 'lo\n'
  fi
}

candidate_tx_ifaces() {
  if command -v ip >/dev/null 2>&1; then
    ip -o -d link show | awk '
      $0 ~ /LOWER_UP/ && $0 !~ /^1: lo:/ && $0 ~ /parentbus pci/ {
        sub(/^[0-9]+: /, "", $0)
        sub(/:.*/, "", $0)
        print $0
      }
    '
  fi
}

primary_tx_iface() {
  if [ -n "${AF_XDP_TX_IFACE:-}" ]; then
    if command -v ip >/dev/null 2>&1 && ip link show dev "$AF_XDP_TX_IFACE" >/dev/null 2>&1; then
      printf '%s\n' "$AF_XDP_TX_IFACE"
      return 0
    fi
  fi

  local ifname driver link_state
  while IFS= read -r ifname; do
    [ -z "$ifname" ] && continue
    driver=""
    link_state=""
    if command -v ethtool >/dev/null 2>&1; then
      driver=$(ethtool -i "$ifname" 2>/dev/null | awk -F': ' '/^driver:/ {print $2; exit}')
      link_state=$(ethtool "$ifname" 2>/dev/null | awk -F': ' '/^Link detected:/ {print $2; exit}')
    fi

    if [ "$driver" = "i40e" ] && [ "$link_state" = "yes" ]; then
      printf '%s\n' "$ifname"
      return 0
    fi
  done <<EOF
$(candidate_tx_ifaces)
EOF

  if command -v ip >/dev/null 2>&1; then
    ip -o -d link show | awk '
      $0 ~ /LOWER_UP/ && $0 !~ /^1: lo:/ && $0 ~ /parentbus pci/ {
        sub(/^[0-9]+: /, "", $0)
        sub(/:.*/, "", $0)
        print $0
        exit
      }
    '
  fi
}

printf '# AF_XDP Host Baseline\n\n'
printf -- '- collected_at: `%s`\n' "$(date --iso-8601=seconds)"
printf -- '- hostname: `%s`\n' "$(hostname)"
printf -- '- user: `%s`\n' "$(whoami)"
printf -- '- uid/gid: `%s:%s`\n' "$(id -u)" "$(id -g)"
printf -- '- working_directory: `%s`\n\n' "$(pwd)"

section "Host / OS"
shell_probe "System identity" '
  uname -a
  printf "\n---\n"
  cat /etc/os-release
'

shell_probe "User and privilege context" '
  whoami
  printf "\n---\n"
  id
  printf "\n---\n"
  grep -E "^(Cap(Inh|Prm|Eff|Bnd|Amb)|NoNewPrivs|Seccomp):" /proc/self/status || true
'

section "CPU / Memory / Disk"
shell_probe "lscpu" 'lscpu'
shell_probe "free -h" 'free -h'
shell_probe "df -hT" 'df -hT'

section "Toolchain"
command_probe "gcc --version" gcc --version
command_probe "g++ --version" g++ --version
command_probe "clang --version" clang --version
command_probe "clang++ --version" clang++ --version
command_probe "cmake --version" cmake --version
command_probe "make --version" make --version
command_probe "ninja --version" ninja --version
command_probe "pkg-config --version" pkg-config --version
command_probe "llvm-config --version" llvm-config --version
command_probe "llc --version" llc --version
printf '\n'

section "libbpf / BPF / XDP Headers"
shell_probe "libbpf runtime and pkg-config checks" '
  if command -v ldconfig >/dev/null 2>&1; then
    ldconfig -p | grep -i libbpf || true
  else
    echo "ldconfig missing"
  fi
  printf "\n---\n"
  if command -v pkg-config >/dev/null 2>&1; then
    pkg-config --modversion libbpf 2>&1 || true
    printf "\n---\n"
    pkg-config --cflags libbpf 2>&1 || true
  else
    echo "pkg-config missing"
  fi
'
file_probe /usr/include/linux/if_xdp.h
file_probe /usr/include/bpf/bpf.h
file_probe /usr/include/bpf/libbpf.h
printf '\n'

section "Kernel / AF_XDP Capability"
shell_probe "Kernel config capability" '
  config="/boot/config-$(uname -r)"
  if [ -r "$config" ]; then
    grep -E "CONFIG_XDP_SOCKETS|CONFIG_BPF|CONFIG_BPF_SYSCALL|CONFIG_DEBUG_INFO_BTF" "$config" || true
  else
    echo "$config not readable"
  fi
  printf "\n---\n"
  if [ -r /proc/config.gz ]; then
    zgrep -E "CONFIG_XDP_SOCKETS|CONFIG_BPF|CONFIG_BPF_SYSCALL|CONFIG_DEBUG_INFO_BTF" /proc/config.gz || true
  else
    echo "/proc/config.gz not readable"
  fi
'
command_probe "bpftool version" bpftool version
printf '\n'

section "Network Inventory"
shell_probe "ip -details link show" 'ip -details link show'
shell_probe "ip -br addr" 'ip -br addr'
shell_probe "ip route show" 'ip route show'
shell_probe "bridge link" 'bridge link'
printf '\n'

section "NIC / Driver / Offload Facts"
for ifname in $(iface_list); do
  [ "$ifname" = "lo" ] && continue
  shell_probe "Interface ${ifname}" "
    echo 'interface: ${ifname}'
    if command -v ip >/dev/null 2>&1; then
      ip -d link show dev '${ifname}' || true
      printf '\n---\n'
      ip -d addr show dev '${ifname}' || true
    else
      echo 'ip missing'
    fi
    printf '\n---\n'
    if command -v ethtool >/dev/null 2>&1; then
      ethtool -i '${ifname}' 2>&1 || true
      printf '\n---\n'
      ethtool '${ifname}' 2>&1 || true
      printf '\n---\n'
      ethtool -k '${ifname}' 2>&1 || true
      printf '\n---\n'
      ethtool -l '${ifname}' 2>&1 || true
    else
      echo 'ethtool missing'
    fi
  "
done

section "PCI Inventory"
shell_probe "lspci -nnk" 'lspci -nnk'

section "Primary TX Path"
tx_iface=$(primary_tx_iface || true)
if [ -n "${tx_iface:-}" ]; then
  printf -- '- primary_tx_candidate: `%s`\n' "$tx_iface"
  printf -- '- status: peer path unknown/unavailable\n'
  printf -- '- evidence: link-up 10GbE candidate is present, but no explicit bridge peer, back-to-back cable, or loopback pairing is exposed by `ip -details link show`, `ethtool`, or `bridge link`\n'
  printf -- '- sender_interface_facts_source: `ip -details link show`, `ip -d addr show`, `ethtool -i`, `ethtool`, `ethtool -k`, `ethtool -l`\n'
else
  printf -- '- primary_tx_candidate: none found\n'
  printf -- '- status: peer path unknown/unavailable\n'
fi
printf '\n'
