#!/usr/bin/env bash

relative_log_path() {
  local repo_root="${1:-}"
  local log_file="${2:-}"
  if [[ -n "$repo_root" && "$log_file" == "$repo_root/"* ]]; then
    printf '%s\n' "${log_file#"$repo_root/"}"
    return 0
  fi
  printf '%s\n' "$log_file"
}

format_int_with_commas() {
  local value="${1:-0}"
  printf '%s' "$value" | awk '{
    sign = ""
    if ($0 ~ /^-/) {
      sign = "-"
      $0 = substr($0, 2)
    }
    out = ""
    while (length($0) > 3) {
      out = "," substr($0, length($0) - 2, 3) out
      $0 = substr($0, 1, length($0) - 3)
    }
    printf "%s%s%s", sign, $0, out
  }'
}

format_decimal_value() {
  local value="${1:-0}"
  awk -v value="$value" 'BEGIN { printf "%.2f", value + 0.0 }'
}

format_bytes_to_mib() {
  local value="${1:-0}"
  awk -v value="$value" 'BEGIN { printf "%.1f", (value + 0.0) / 1048576.0 }'
}

status_to_chinese() {
  case "${1:-unknown}" in
    ok) printf '正常\n' ;;
    degraded) printf '降级\n' ;;
    failed) printf '失败\n' ;;
    *) printf '%s\n' "${1:-未知}" ;;
  esac
}

feedback_field() {
  local state_file="${1:-}"
  local receiver_ip="${2:-}"
  local field_name="${3:-}"
  python3 - "$state_file" "$receiver_ip" "$field_name" <<'PY'
import json
import sys
from pathlib import Path

state_file = Path(sys.argv[1])
receiver_ip = sys.argv[2]
field_name = sys.argv[3]

if not state_file.exists():
    print("")
    raise SystemExit(0)

try:
    state = json.loads(state_file.read_text(encoding="utf-8"))
except Exception:
    print("")
    raise SystemExit(0)

snapshot = None
by_source = state.get("by_source_ip", {})
if receiver_ip and receiver_ip in by_source:
    snapshot = by_source[receiver_ip]
else:
    snapshot = state.get("latest")

if not isinstance(snapshot, dict):
    print("")
    raise SystemExit(0)

value = snapshot.get(field_name, "")
if value is None:
    value = ""
print(value)
PY
}

feedback_status_label() {
  local state_file="${1:-}"
  local receiver_ip="${2:-}"
  local now_epoch
  now_epoch="$(date +%s)"
  local received_at last_change_at loss_rate
  received_at="$(feedback_field "$state_file" "$receiver_ip" "received_at")"
  last_change_at="$(feedback_field "$state_file" "$receiver_ip" "last_change_at")"
  loss_rate="$(feedback_field "$state_file" "$receiver_ip" "loss_rate")"

  if [[ -z "$received_at" ]]; then
    printf '等待反馈\n'
    return 0
  fi

  local timeout_sec="${DEMO_FEEDBACK_TIMEOUT_SEC:-25}"
  local stall_sec="${DEMO_FEEDBACK_STALL_SEC:-20}"
  local loss_warn="${DEMO_FEEDBACK_LOSS_WARN:-0.01}"
  local age stalled
  age="$(awk -v now="$now_epoch" -v recv="$received_at" 'BEGIN { printf "%.0f", now - recv }')"
  stalled="$(awk -v now="$now_epoch" -v changed="${last_change_at:-$received_at}" 'BEGIN { printf "%.0f", now - changed }')"

  if (( age > timeout_sec )); then
    printf '反馈超时\n'
    return 0
  fi

  if awk -v loss="$loss_rate" -v warn="$loss_warn" 'BEGIN { exit !(loss + 0.0 > warn + 0.0) }'; then
    printf '接收丢包告警\n'
    return 0
  fi

  if (( stalled > stall_sec )); then
    printf '接收停滞\n'
    return 0
  fi

  printf '正常\n'
}

print_single_run_status_block() {
  local ifname="$1"
  local src_ip="$2"
  local src_port="$3"
  local dst_ip="$4"
  local dst_port="$5"
  local backend="$6"
  local target_label="$7"
  local log_path="$8"

  printf '[本次发射状态]\n'
  printf '发射口: %s\n' "$ifname"
  printf '链路: %s:%s -> %s:%s\n' "$src_ip" "$src_port" "$dst_ip" "$dst_port"
  printf '后端模式: %s（目标）\n' "$backend"
  printf '目标速率: %s\n' "$target_label"
  printf '详细日志: %s\n' "$log_path"
  printf '反馈监听: %s:%s\n' "${DEMO_FEEDBACK_LISTEN_HOST:-0.0.0.0}" "${DEMO_FEEDBACK_LISTEN_PORT:-9999}"
  printf '\n'
}

print_multi_run_status_block() {
  local port_label="$1"
  local ifname="$2"
  local src_ip="$3"
  local src_port="$4"
  local dst_ip="$5"
  local dst_port="$6"
  local backend="$7"
  local target_label="$8"
  local log_path="$9"

  printf '[本次发射状态][%s]\n' "$port_label"
  printf '发射口: %s\n' "$ifname"
  printf '链路: %s:%s -> %s:%s\n' "$src_ip" "$src_port" "$dst_ip" "$dst_port"
  printf '后端模式: %s（目标）\n' "$backend"
  printf '目标速率: %s\n' "$target_label"
  printf '详细日志: %s\n' "$log_path"
  printf '反馈监听: %s:%s\n' "${DEMO_FEEDBACK_LISTEN_HOST:-0.0.0.0}" "${DEMO_FEEDBACK_LISTEN_PORT:-9999}"
  printf '\n'
}

print_realtime_summary_block() {
  local title="$1"
  local ifname="$2"
  local sent_wire_bytes="$3"
  local avg_gbps="$4"
  local status="$5"
  local feedback_state_file="${6:-}"
  local feedback_receiver_ip="${7:-}"
  local now_label
  now_label="$(date '+%H:%M:%S')"
  local rx_bytes rx_packets loss_rate rx_gbps feedback_status
  rx_bytes="$(feedback_field "$feedback_state_file" "$feedback_receiver_ip" "rx_bytes")"
  rx_packets="$(feedback_field "$feedback_state_file" "$feedback_receiver_ip" "rx_packets")"
  loss_rate="$(feedback_field "$feedback_state_file" "$feedback_receiver_ip" "loss_rate")"
  rx_gbps="$(feedback_field "$feedback_state_file" "$feedback_receiver_ip" "gbps")"
  feedback_status="$(feedback_status_label "$feedback_state_file" "$feedback_receiver_ip")"

  printf '[%s][%s][%s]\n' "$title" "$ifname" "$now_label"
  if [[ -n "$sent_wire_bytes" ]]; then
    printf '已发数据量（MiB）: %s\n' "$(format_bytes_to_mib "$sent_wire_bytes")"
  else
    printf '已发数据量（MiB）: 待汇总\n'
  fi
  if [[ -n "$rx_bytes" ]]; then
    printf '接收数据量（MiB）: %s\n' "$(format_bytes_to_mib "$rx_bytes")"
  else
    printf '接收数据量（MiB）: 待接收端反馈\n'
  fi
  if [[ -n "$rx_packets" ]]; then
    printf '接收报文数（个）: %s\n' "$(format_int_with_commas "$rx_packets")"
  else
    printf '接收报文数（个）: 待接收端反馈\n'
  fi
  if [[ -n "$loss_rate" ]]; then
    printf '丢包率（%%）: %s\n' "$(format_decimal_value "$loss_rate")"
  else
    printf '丢包率（%%）: 待接收端反馈\n'
  fi
  printf '发送速率（Gbps）: %s\n' "$(format_decimal_value "$avg_gbps")"
  if [[ -n "$rx_gbps" ]]; then
    printf '接收速率（Gbps）: %s\n' "$(format_decimal_value "$rx_gbps")"
  else
    printf '接收速率（Gbps）: 待接收端反馈\n'
  fi
  printf '状态: %s\n' "$(status_to_chinese "$status")"
  printf '反馈状态: %s\n' "$feedback_status"
  printf '\n'
}

print_end_aggregate_block() {
  local sent_wire_bytes="$1"
  local avg_gbps="$2"
  local status="$3"

  printf '[结束汇总]\n'
  printf '总发送量（MiB）: %s\n' "$(format_bytes_to_mib "$sent_wire_bytes")"
  printf '接收数据量（MiB）: 待接收端反馈\n'
  printf '接收报文数（个）: 待接收端反馈\n'
  printf '丢包率（%%）: 待接收端反馈\n'
  printf '平均速率（Gbps）: %s\n' "$(format_decimal_value "$avg_gbps")"
  printf '状态: %s\n' "$(status_to_chinese "$status")"
  printf '\n'
}

format_setup_output() {
  local input="${1:-}"
  [ -n "$input" ] || return 0

  printf '%s\n' "$input" | awk '
    BEGIN {
      printed_header = 0
    }

    function print_header() {
      if (!printed_header) {
        print "[预检查]"
        printed_header = 1
      }
    }

    function print_line(label, value) {
      print_header()
      print label ": " value
    }

    /^setup_af_xdp: preflight interface=/ {
      sub(/^setup_af_xdp: preflight interface=/, "", $0)
      print_line("接口", $0)
      next
    }
    /^setup_af_xdp: addr=/ {
      sub(/^setup_af_xdp: addr=/, "", $0)
      print_line("地址", $0)
      next
    }
    /^setup_af_xdp: driver=/ {
      sub(/^setup_af_xdp: driver=/, "", $0)
      print_line("驱动", $0)
      next
    }
    /^setup_af_xdp: driver_version=/ {
      sub(/^setup_af_xdp: driver_version=/, "", $0)
      print_line("驱动版本", $0)
      next
    }
    /^setup_af_xdp: firmware=/ {
      sub(/^setup_af_xdp: firmware=/, "", $0)
      print_line("固件", $0)
      next
    }
    /^setup_af_xdp: bus_info=/ {
      sub(/^setup_af_xdp: bus_info=/, "", $0)
      print_line("总线", $0)
      next
    }
    /^setup_af_xdp: speed=/ {
      sub(/^setup_af_xdp: speed=/, "", $0)
      print_line("链路速率", $0)
      next
    }
    /^setup_af_xdp: duplex=/ {
      sub(/^setup_af_xdp: duplex=/, "", $0)
      print_line("双工", $0)
      next
    }
    /^setup_af_xdp: link_detected=/ {
      sub(/^setup_af_xdp: link_detected=/, "", $0)
      print_line("链路检测", $0)
      next
    }
    /^setup_af_xdp: warning: / {
      sub(/^setup_af_xdp: warning: /, "", $0)
      print_line("警告", $0)
      next
    }
    /^setup_af_xdp: attach path selected for / {
      sub(/^setup_af_xdp: attach path selected for /, "", $0)
      print_line("附加路径", "attach (" $0 ")")
      next
    }
    /^setup_af_xdp: attach path skipped for / {
      sub(/^setup_af_xdp: attach path skipped for /, "", $0)
      print_line("附加路径", "skip (" $0 ")")
      next
    }
    /^setup_af_xdp: link_state=/ {
      sub(/^setup_af_xdp: link_state=/, "", $0)
      print_line("链路状态", $0)
      next
    }
    /^setup_af_xdp: link_details=/ {
      sub(/^setup_af_xdp: link_details=/, "", $0)
      print_line("链路详情", $0)
      next
    }
    /^setup_af_xdp: / {
      sub(/^setup_af_xdp: /, "", $0)
      print_line("信息", $0)
      next
    }
  '
  printf '\n'
}

pretty_print_demo_sender_stream() {
  local raw_log_file="${1:-}"
  local line
  while IFS= read -r line; do
    if [ -n "$raw_log_file" ]; then
      printf '%s\n' "$line" >>"$raw_log_file"
    fi
    format_demo_sender_line "$line"
  done
}

declare -gA DEMO_LOG_FIELDS=()

parse_demo_sender_fields() {
  local line="$1"
  local -n out_ref="$2"
  local token key value
  out_ref=()
  line="${line#demo_sender: }"
  read -r -a parts <<<"$line"
  for token in "${parts[@]}"; do
    if [[ "$token" != *=* ]]; then
      continue
    fi
    key="${token%%=*}"
    value="${token#*=}"
    value="${value%\"}"
    value="${value#\"}"
    out_ref["$key"]="$value"
  done
}

format_demo_sender_line() {
  local line="$1"
  if [[ "$line" != demo_sender:* ]]; then
    return 0
  fi

  if [[ "$line" == "demo_sender: summary"* ]]; then
    parse_demo_sender_fields "$line" DEMO_LOG_FIELDS
    local single_status="ok"
    if [[ "${DEMO_LOG_FIELDS[tx_errors]:-0}" != "0" || "${DEMO_LOG_FIELDS[backpressure]:-0}" != "0" ]]; then
      single_status="degraded"
    fi
    print_realtime_summary_block \
      "实时摘要" \
      "${DEMO_TERMINAL_IFNAME:-单口}" \
      "${DEMO_LOG_FIELDS[wire_bytes]}" \
      "${DEMO_LOG_FIELDS[avg_gbps]}" \
      "$single_status" \
      "${DEMO_FEEDBACK_STATE_FILE:-}" \
      "${DEMO_FEEDBACK_MATCH_IP:-}"
    return 0
  fi

  if [[ "$line" == demo_sender:\ backend=* ]]; then
    return 0
  fi

  if [[ "$line" == demo_sender:\ kind=* ]]; then
    parse_demo_sender_fields "$line" DEMO_LOG_FIELDS
    case "${DEMO_LOG_FIELDS[kind]}" in
      heartbeat)
        local feedback_ip_var="DEMO_FEEDBACK_MATCH_IP_${DEMO_LOG_FIELDS[ifname]}"
        local feedback_ip="${!feedback_ip_var:-${DEMO_FEEDBACK_MATCH_IP:-}}"
        print_realtime_summary_block \
          "实时摘要" \
          "${DEMO_LOG_FIELDS[ifname]}" \
          "${DEMO_LOG_FIELDS[wire_bytes]:-}" \
          "${DEMO_LOG_FIELDS[avg_gbps]}" \
          "${DEMO_LOG_FIELDS[status]}" \
          "${DEMO_FEEDBACK_STATE_FILE:-}" \
          "$feedback_ip"
        ;;
      final)
        local feedback_ip_var_final="DEMO_FEEDBACK_MATCH_IP_${DEMO_LOG_FIELDS[ifname]}"
        local feedback_ip_final="${!feedback_ip_var_final:-${DEMO_FEEDBACK_MATCH_IP:-}}"
        print_realtime_summary_block \
          "结束摘要" \
          "${DEMO_LOG_FIELDS[ifname]}" \
          "${DEMO_LOG_FIELDS[wire_bytes]}" \
          "${DEMO_LOG_FIELDS[avg_gbps]}" \
          "${DEMO_LOG_FIELDS[status]}" \
          "${DEMO_FEEDBACK_STATE_FILE:-}" \
          "$feedback_ip_final"
        ;;
      aggregate)
        print_end_aggregate_block \
          "${DEMO_LOG_FIELDS[wire_bytes]}" \
          "${DEMO_LOG_FIELDS[aggregate_avg_gbps]}" \
          "${DEMO_LOG_FIELDS[status]}"
        ;;
      *)
        ;;
    esac
    return 0
  fi
}
