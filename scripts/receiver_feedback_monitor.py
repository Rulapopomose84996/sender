#!/usr/bin/env python3

import argparse
import json
import signal
import socket
import sys
import time
from pathlib import Path


running = True


def stop_handler(signum, frame):
    del signum, frame
    global running
    running = False


def write_state(path: Path, state: dict) -> None:
    path.write_text(json.dumps(state, ensure_ascii=True, sort_keys=True), encoding="utf-8")


def append_log(path: Path, line: str) -> None:
    with path.open("a", encoding="utf-8") as handle:
      handle.write(line)
      handle.write("\n")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--listen-host", required=True)
    parser.add_argument("--listen-port", type=int, required=True)
    parser.add_argument("--state-file", required=True)
    parser.add_argument("--log-file", required=True)
    args = parser.parse_args()

    state_path = Path(args.state_file)
    log_path = Path(args.log_file)
    state: dict = {"latest": None, "by_source_ip": {}}
    write_state(state_path, state)

    signal.signal(signal.SIGTERM, stop_handler)
    signal.signal(signal.SIGINT, stop_handler)

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    sock.bind((args.listen_host, args.listen_port))
    sock.settimeout(0.5)

    while running:
        try:
            payload, peer = sock.recvfrom(65535)
        except socket.timeout:
            continue

        source_ip, source_port = peer
        timestamp = time.time()
        text = payload.decode("utf-8", errors="replace")
        append_log(
            log_path,
            f"receiver_feedback_raw ts={timestamp:.3f} src_ip={source_ip} src_port={source_port} payload={text}",
        )

        try:
            decoded = json.loads(text)
        except json.JSONDecodeError as exc:
            append_log(
                log_path,
                f"receiver_feedback_invalid ts={timestamp:.3f} src_ip={source_ip} error={exc.msg}",
            )
            continue

        if not isinstance(decoded, dict):
            append_log(
                log_path,
                f"receiver_feedback_invalid ts={timestamp:.3f} src_ip={source_ip} error=payload_not_object",
            )
            continue

        previous = state["by_source_ip"].get(source_ip)
        previous_rx_packets = None if previous is None else previous.get("rx_packets")
        last_change_at = timestamp
        if previous_rx_packets is not None and previous_rx_packets == decoded.get("rx_packets"):
            last_change_at = previous.get("last_change_at", timestamp)

        snapshot = {
            "source_ip": source_ip,
            "source_port": source_port,
            "received_at": timestamp,
            "last_change_at": last_change_at,
            "type": decoded.get("type"),
            "rx_packets": decoded.get("rx_packets"),
            "dropped_packets": decoded.get("dropped_packets"),
            "loss_rate": decoded.get("loss_rate"),
            "queue_id": decoded.get("queue_id"),
            "gbps": decoded.get("gbps"),
            "rx_bytes": decoded.get("rx_bytes"),
            "raw": decoded,
        }
        state["latest"] = snapshot
        state["by_source_ip"][source_ip] = snapshot
        write_state(state_path, state)

    sock.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
