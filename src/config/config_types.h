#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace radar_sender::config {

struct GlobalConfig {
  std::string app_name = "radar_signal_source_v1";
  std::int64_t default_dest_id = 0x01;
  std::int64_t control_epoch = 0;
  std::string default_timestamp_mode = "system_ms";
  std::int64_t sequence_start_data = 1;
  std::int64_t sequence_start_heartbeat = 1;
  bool default_data_enabled = true;
  bool default_heartbeat_enabled = true;
};

struct RuntimeConfig {
  std::int64_t run_duration_s = 0;
  std::string startup_mode = "immediate";
  std::string experiment_control_mode = "independent";
  std::int64_t stats_period_ms = 1000;
  std::int64_t shutdown_grace_ms = 3000;
  bool config_check_only = false;
};

struct NetworkDefaults {
  std::int64_t data_src_port = 9999;
  std::int64_t data_dst_port = 9999;
  std::int64_t socket_sndbuf_bytes = 8388608;
  std::string dscp_hint = "best_effort";
};

struct LoggingConfig {
  std::string level = "info";
  std::string dir = "./logs";
  bool console_enable = true;
  bool file_enable = true;
  std::int64_t rotate_size_mb = 100;
  std::int64_t rotate_keep_files = 10;
  bool dump_effective_config = true;
};

struct SnapshotConfig {
  std::int64_t azimuth_angle_raw = 0;
  std::int64_t elevation_angle_raw = 0;
  std::int64_t work_freq_index = 0;
  std::int64_t mgc_gain_raw = 0;
  std::int64_t signal_bandwidth_raw = 0;
  std::int64_t pulse_width_raw = 0;
  std::int64_t pulse_period_raw = 0;
  std::int64_t accumulation_count = 1;
  std::int64_t tilt_sensor_x_raw = 0;
  std::int64_t tilt_sensor_y_raw = 0;
  std::int64_t heading_angle_raw = 0;
  std::int64_t bds_longitude_raw = 0;
  std::int64_t bds_latitude_raw = 0;
  std::int64_t bds_altitude_raw = 0;
};

struct DataProfileDerived {
  std::size_t channel_count = 0;
  std::size_t raw_payload_bytes = 0;
  std::size_t raw_padding = 0;
  std::size_t raw_frag_len = 0;
  std::size_t payload_len = 0;
  std::size_t udp_payload_bytes = 0;
};

struct DataProfile {
  bool enable = true;
  std::string rate_mode;
  double rate_mbps = 0.0;
  double pps = 0.0;
  std::string timestamp_mode = "system_ms";
  std::int64_t logic_time_start_ms = 0;
  std::int64_t logic_time_step_ms = 1;
  std::string frame_counter_mode = "increment";
  std::int64_t frame_counter_start = 0;
  std::int64_t cpi_count_base = 0;
  std::int64_t beam_id = 0;
  std::int64_t pulse_index = 0;
  std::int64_t sample_count = 0;
  std::int64_t health_summary = 0;
  std::string data_timestamp_mode = "same_as_common_header";
  std::int64_t channel_mask = 0;
  std::string raw_mode;
  std::int64_t fixed_byte = 0;
  std::int64_t counter_width_bits = 16;
  std::int64_t prbs_seed = 1;
  std::int64_t iq_i_const = 0;
  std::int64_t iq_q_const = 0;
  std::int64_t iq_sine_amplitude = 1024;
  std::int64_t iq_sine_phase_step = 1;
  SnapshotConfig snapshot;
  DataProfileDerived derived;
};

struct HeartbeatProfile {
  bool enable = true;
  double hz = 1.0;
  std::string timestamp_mode = "system_ms";
  std::int64_t logic_time_start_ms = 0;
  std::int64_t logic_time_step_ms = 1000;
  std::int64_t system_status_alive = 0;
  std::int64_t system_status_state = 0;
  std::int64_t core_temp_x10_c = 300;
  std::int64_t panel_temp_x10_c = 300;
  std::int64_t op_mode = 0;
  std::int64_t time_coord_source = 2;
  std::int64_t device_number = 1;
  std::int64_t time_offset_ns = 0;
  std::int64_t error_counter_rx_control = 0;
  std::int64_t error_counter_tx_drop = 0;
  std::int64_t error_counter_crc = 0;
  std::int64_t error_counter_reboot = 0;
  std::int64_t lo_lock_flags = 0;
  std::int64_t supply_current_raw = 0;
  std::int64_t tr_comm_status = 0;
  std::int64_t voltage_stability_flags = 0;
};

struct InstanceConfig {
  std::string name;
  bool enable = true;
  std::string role;
  std::int64_t physical_port_index = 0;
  std::string bind_ip;
  std::string dest_ip;
  bool data_enabled = true;
  bool heartbeat_enabled = true;
  std::int64_t source_id = 0;
  std::int64_t dest_id = 0x01;
  std::string data_profile;
  std::string heartbeat_profile;
  std::int64_t shared_src_port = 9999;
  std::int64_t shared_dst_port = 9999;
  bool join_barrier_group = true;
};

struct AppConfig {
  std::string schema_version;
  GlobalConfig global;
  RuntimeConfig runtime;
  NetworkDefaults network_defaults;
  LoggingConfig logging;
  std::map<std::string, DataProfile> data_profiles;
  std::map<std::string, HeartbeatProfile> heartbeat_profiles;
  std::vector<InstanceConfig> instances;
};

}  // namespace radar_sender::config
