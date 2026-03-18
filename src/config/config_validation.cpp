#include "config/config_validation.h"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cstdint>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>

#include "support/status.h"

namespace radar_sender::config {
namespace {

using support::AppError;
using support::Status;

Status makeError(AppError code, std::string message) {
  return Status::Error(code, std::move(message));
}

Status validateKnownKeys(const toml::table& table,
                         const std::set<std::string>& allowed,
                         std::string_view table_name) {
  for (const auto& [key, _] : table) {
    const std::string key_name = std::string(key.str());
    if (!allowed.contains(key_name)) {
      return makeError(
          AppError::kInvalidArgument,
          "unknown field in " + std::string(table_name) + ": " + key_name);
    }
  }
  return Status::Ok();
}

template <typename T>
std::optional<T> getValue(const toml::table& table, std::string_view key) {
  if (const auto value = table[key].value<T>()) {
    return value;
  }
  return std::nullopt;
}

template <typename T>
support::Result<T> requireValue(const toml::table& table,
                                std::string_view key,
                                std::string_view context) {
  if (const auto value = getValue<T>(table, key)) {
    return *value;
  }
  return makeError(
      AppError::kInvalidArgument,
      "missing or invalid required field " + std::string(context) + "." + std::string(key));
}

template <typename T>
T getOptionalValue(const toml::table& table, std::string_view key, T default_value) {
  if (const auto value = getValue<T>(table, key)) {
    return *value;
  }
  return default_value;
}

bool isAllowedString(std::string_view value, std::initializer_list<std::string_view> allowed) {
  return std::find(allowed.begin(), allowed.end(), value) != allowed.end();
}

bool isValidIpv4(std::string_view ip) {
  std::stringstream stream{std::string(ip)};
  std::string segment;
  int count = 0;

  while (std::getline(stream, segment, '.')) {
    if (segment.empty() || segment.size() > 3) {
      return false;
    }
    if (!std::all_of(segment.begin(), segment.end(), [](unsigned char ch) { return std::isdigit(ch) != 0; })) {
      return false;
    }
    const int value = std::stoi(segment);
    if (value < 0 || value > 255) {
      return false;
    }
    ++count;
  }

  return count == 4;
}

support::Result<SnapshotConfig> parseSnapshot(const toml::table& table) {
  static const std::set<std::string> kAllowedKeys{
      "azimuth_angle_raw", "elevation_angle_raw", "work_freq_index", "mgc_gain_raw",
      "signal_bandwidth_raw", "pulse_width_raw", "pulse_period_raw", "accumulation_count",
      "tilt_sensor_x_raw", "tilt_sensor_y_raw", "heading_angle_raw", "bds_longitude_raw",
      "bds_latitude_raw", "bds_altitude_raw"};

  if (const auto status = validateKnownKeys(table, kAllowedKeys, "profiles.data.<name>.snapshot"); !status.ok()) {
    return status;
  }

  SnapshotConfig snapshot;
  snapshot.azimuth_angle_raw = getOptionalValue<std::int64_t>(table, "azimuth_angle_raw", 0);
  snapshot.elevation_angle_raw = getOptionalValue<std::int64_t>(table, "elevation_angle_raw", 0);
  snapshot.work_freq_index = getOptionalValue<std::int64_t>(table, "work_freq_index", 0);
  snapshot.mgc_gain_raw = getOptionalValue<std::int64_t>(table, "mgc_gain_raw", 0);
  snapshot.signal_bandwidth_raw = getOptionalValue<std::int64_t>(table, "signal_bandwidth_raw", 0);
  snapshot.pulse_width_raw = getOptionalValue<std::int64_t>(table, "pulse_width_raw", 0);
  snapshot.pulse_period_raw = getOptionalValue<std::int64_t>(table, "pulse_period_raw", 0);
  snapshot.accumulation_count = getOptionalValue<std::int64_t>(table, "accumulation_count", 1);
  snapshot.tilt_sensor_x_raw = getOptionalValue<std::int64_t>(table, "tilt_sensor_x_raw", 0);
  snapshot.tilt_sensor_y_raw = getOptionalValue<std::int64_t>(table, "tilt_sensor_y_raw", 0);
  snapshot.heading_angle_raw = getOptionalValue<std::int64_t>(table, "heading_angle_raw", 0);
  snapshot.bds_longitude_raw = getOptionalValue<std::int64_t>(table, "bds_longitude_raw", 0);
  snapshot.bds_latitude_raw = getOptionalValue<std::int64_t>(table, "bds_latitude_raw", 0);
  snapshot.bds_altitude_raw = getOptionalValue<std::int64_t>(table, "bds_altitude_raw", 0);
  return snapshot;
}

support::Result<DataProfile> parseDataProfile(const toml::table& table) {
  static const std::set<std::string> kAllowedKeys{
      "enable", "rate_mode", "rate_mbps", "pps", "timestamp_mode", "logic_time_start_ms",
      "logic_time_step_ms", "frame_counter_mode", "frame_counter_start", "cpi_count_base",
      "beam_id", "pulse_index", "sample_count", "health_summary", "data_timestamp_mode",
      "channel_mask", "raw_mode", "fixed_byte", "counter_width_bits", "prbs_seed",
      "iq_i_const", "iq_q_const", "iq_sine_amplitude", "iq_sine_phase_step", "snapshot"};

  if (const auto status = validateKnownKeys(table, kAllowedKeys, "profiles.data.<name>"); !status.ok()) {
    return status;
  }

  DataProfile profile;
  profile.enable = getOptionalValue<bool>(table, "enable", true);

  if (const auto value = requireValue<std::string>(table, "rate_mode", "profiles.data.<name>"); !value.ok()) {
    return value.status();
  } else {
    profile.rate_mode = value.value();
  }
  if (!isAllowedString(profile.rate_mode, {"bitrate", "pps"})) {
    return makeError(AppError::kInvalidArgument, "rate_mode must be bitrate or pps");
  }

  if (profile.rate_mode == "bitrate") {
    if (const auto value = requireValue<double>(table, "rate_mbps", "profiles.data.<name>"); !value.ok()) {
      return value.status();
    } else {
      profile.rate_mbps = value.value();
    }
  } else {
    if (const auto value = requireValue<double>(table, "pps", "profiles.data.<name>"); !value.ok()) {
      return value.status();
    } else {
      profile.pps = value.value();
    }
  }

  profile.timestamp_mode = getOptionalValue<std::string>(table, "timestamp_mode", "system_ms");
  profile.logic_time_start_ms = getOptionalValue<std::int64_t>(table, "logic_time_start_ms", 0);
  profile.logic_time_step_ms = getOptionalValue<std::int64_t>(table, "logic_time_step_ms", 1);
  profile.frame_counter_mode = getOptionalValue<std::string>(table, "frame_counter_mode", "increment");
  profile.frame_counter_start = getOptionalValue<std::int64_t>(table, "frame_counter_start", 0);
  profile.cpi_count_base = getOptionalValue<std::int64_t>(table, "cpi_count_base", 0);
  profile.beam_id = getOptionalValue<std::int64_t>(table, "beam_id", 0);
  profile.pulse_index = getOptionalValue<std::int64_t>(table, "pulse_index", 0);
  if (const auto value = requireValue<std::int64_t>(table, "sample_count", "profiles.data.<name>"); !value.ok()) {
    return value.status();
  } else {
    profile.sample_count = value.value();
  }
  profile.health_summary = getOptionalValue<std::int64_t>(table, "health_summary", 0);
  profile.data_timestamp_mode =
      getOptionalValue<std::string>(table, "data_timestamp_mode", "same_as_common_header");
  if (const auto value = requireValue<std::int64_t>(table, "channel_mask", "profiles.data.<name>"); !value.ok()) {
    return value.status();
  } else {
    profile.channel_mask = value.value();
  }
  if (const auto value = requireValue<std::string>(table, "raw_mode", "profiles.data.<name>"); !value.ok()) {
    return value.status();
  } else {
    profile.raw_mode = value.value();
  }
  profile.fixed_byte = getOptionalValue<std::int64_t>(table, "fixed_byte", 0);
  profile.counter_width_bits = getOptionalValue<std::int64_t>(table, "counter_width_bits", 16);
  profile.prbs_seed = getOptionalValue<std::int64_t>(table, "prbs_seed", 1);
  profile.iq_i_const = getOptionalValue<std::int64_t>(table, "iq_i_const", 0);
  profile.iq_q_const = getOptionalValue<std::int64_t>(table, "iq_q_const", 0);
  profile.iq_sine_amplitude = getOptionalValue<std::int64_t>(table, "iq_sine_amplitude", 1024);
  profile.iq_sine_phase_step = getOptionalValue<std::int64_t>(table, "iq_sine_phase_step", 1);

  const auto* snapshot_table = table["snapshot"].as_table();
  if (snapshot_table == nullptr) {
    return makeError(AppError::kInvalidArgument, "profiles.data.<name>.snapshot is required");
  }
  if (auto snapshot = parseSnapshot(*snapshot_table); !snapshot.ok()) {
    return snapshot.status();
  } else {
    profile.snapshot = snapshot.value();
  }

  if (profile.sample_count <= 0) {
    return makeError(AppError::kInvalidArgument, "sample_count must be > 0");
  }
  if (profile.channel_mask <= 0) {
    return makeError(AppError::kInvalidArgument, "channel_mask must be non-zero");
  }

  profile.derived.channel_count = std::popcount(static_cast<std::uint64_t>(profile.channel_mask));
  profile.derived.raw_payload_bytes =
      static_cast<std::size_t>(profile.sample_count) * 4u * profile.derived.channel_count;
  profile.derived.raw_padding = (4u - (profile.derived.raw_payload_bytes % 4u)) % 4u;
  profile.derived.raw_frag_len = profile.derived.raw_payload_bytes + profile.derived.raw_padding;
  profile.derived.payload_len = 40u + 40u + profile.derived.raw_frag_len;
  profile.derived.udp_payload_bytes = 32u + profile.derived.payload_len;

  if (profile.derived.payload_len > 65475u) {
    return makeError(AppError::kOutOfRange, "PayloadLen exceeds protocol limit");
  }
  if (profile.derived.udp_payload_bytes > 1472u) {
    return makeError(AppError::kOutOfRange, "udp_payload_bytes exceeds MTU1500 baseline");
  }

  return profile;
}

support::Result<HeartbeatProfile> parseHeartbeatProfile(const toml::table& table) {
  static const std::set<std::string> kAllowedKeys{
      "enable", "hz", "timestamp_mode", "logic_time_start_ms", "logic_time_step_ms",
      "system_status_alive", "system_status_state", "core_temp_x10_c", "panel_temp_x10_c",
      "op_mode", "time_coord_source", "device_number", "time_offset_ns",
      "error_counter_rx_control", "error_counter_tx_drop", "error_counter_crc",
      "error_counter_reboot", "lo_lock_flags", "supply_current_raw", "tr_comm_status",
      "voltage_stability_flags"};

  if (const auto status = validateKnownKeys(table, kAllowedKeys, "profiles.heartbeat.<name>"); !status.ok()) {
    return status;
  }

  HeartbeatProfile profile;
  profile.enable = getOptionalValue<bool>(table, "enable", true);
  profile.hz = getOptionalValue<double>(table, "hz", 1.0);
  profile.timestamp_mode = getOptionalValue<std::string>(table, "timestamp_mode", "system_ms");
  profile.logic_time_start_ms = getOptionalValue<std::int64_t>(table, "logic_time_start_ms", 0);
  profile.logic_time_step_ms = getOptionalValue<std::int64_t>(table, "logic_time_step_ms", 1000);
  profile.system_status_alive = getOptionalValue<std::int64_t>(table, "system_status_alive", 0);
  profile.system_status_state = getOptionalValue<std::int64_t>(table, "system_status_state", 0);
  profile.core_temp_x10_c = getOptionalValue<std::int64_t>(table, "core_temp_x10_c", 300);
  profile.panel_temp_x10_c = getOptionalValue<std::int64_t>(table, "panel_temp_x10_c", 300);
  profile.op_mode = getOptionalValue<std::int64_t>(table, "op_mode", 0);
  profile.time_coord_source = getOptionalValue<std::int64_t>(table, "time_coord_source", 2);
  profile.device_number = getOptionalValue<std::int64_t>(table, "device_number", 1);
  profile.time_offset_ns = getOptionalValue<std::int64_t>(table, "time_offset_ns", 0);
  profile.error_counter_rx_control = getOptionalValue<std::int64_t>(table, "error_counter_rx_control", 0);
  profile.error_counter_tx_drop = getOptionalValue<std::int64_t>(table, "error_counter_tx_drop", 0);
  profile.error_counter_crc = getOptionalValue<std::int64_t>(table, "error_counter_crc", 0);
  profile.error_counter_reboot = getOptionalValue<std::int64_t>(table, "error_counter_reboot", 0);
  profile.lo_lock_flags = getOptionalValue<std::int64_t>(table, "lo_lock_flags", 0);
  profile.supply_current_raw = getOptionalValue<std::int64_t>(table, "supply_current_raw", 0);
  profile.tr_comm_status = getOptionalValue<std::int64_t>(table, "tr_comm_status", 0);
  profile.voltage_stability_flags = getOptionalValue<std::int64_t>(table, "voltage_stability_flags", 0);

  if (profile.hz <= 0.0) {
    return makeError(AppError::kInvalidArgument, "hz must be > 0");
  }

  return profile;
}

support::Result<InstanceConfig> parseInstance(const toml::table& table,
                                              const GlobalConfig& global,
                                              const NetworkDefaults& network_defaults) {
  static const std::set<std::string> kAllowedKeys{
      "name", "enable", "role", "physical_port_index", "bind_ip", "dest_ip",
      "data_enabled", "heartbeat_enabled", "source_id", "dest_id", "data_profile",
      "heartbeat_profile", "shared_src_port", "shared_dst_port", "join_barrier_group"};

  if (const auto status = validateKnownKeys(table, kAllowedKeys, "instances[]"); !status.ok()) {
    return status;
  }

  InstanceConfig instance;
  if (const auto value = requireValue<std::string>(table, "name", "instances[]"); !value.ok()) {
    return value.status();
  } else {
    instance.name = value.value();
  }
  instance.enable = getOptionalValue<bool>(table, "enable", true);
  if (const auto value = requireValue<std::string>(table, "role", "instances[]"); !value.ok()) {
    return value.status();
  } else {
    instance.role = value.value();
  }
  instance.physical_port_index = getOptionalValue<std::int64_t>(table, "physical_port_index", 0);
  if (const auto value = requireValue<std::string>(table, "bind_ip", "instances[]"); !value.ok()) {
    return value.status();
  } else {
    instance.bind_ip = value.value();
  }
  if (const auto value = requireValue<std::string>(table, "dest_ip", "instances[]"); !value.ok()) {
    return value.status();
  } else {
    instance.dest_ip = value.value();
  }
  instance.data_enabled = getOptionalValue<bool>(table, "data_enabled", global.default_data_enabled);
  instance.heartbeat_enabled =
      getOptionalValue<bool>(table, "heartbeat_enabled", global.default_heartbeat_enabled);
  if (const auto value = requireValue<std::int64_t>(table, "source_id", "instances[]"); !value.ok()) {
    return value.status();
  } else {
    instance.source_id = value.value();
  }
  instance.dest_id = getOptionalValue<std::int64_t>(table, "dest_id", global.default_dest_id);
  instance.data_profile = getOptionalValue<std::string>(table, "data_profile", "");
  instance.heartbeat_profile = getOptionalValue<std::string>(table, "heartbeat_profile", "");
  instance.shared_src_port =
      getOptionalValue<std::int64_t>(table, "shared_src_port", network_defaults.data_src_port);
  instance.shared_dst_port =
      getOptionalValue<std::int64_t>(table, "shared_dst_port", network_defaults.data_dst_port);
  instance.join_barrier_group =
      getOptionalValue<bool>(table, "join_barrier_group", instance.role != "experiment");

  if (!isAllowedString(instance.role, {"face0", "face1", "face2", "experiment"})) {
    return makeError(AppError::kInvalidArgument, "role must be one of face0/face1/face2/experiment");
  }
  if (!isValidIpv4(instance.bind_ip)) {
    return makeError(AppError::kInvalidArgument, "bind_ip is not a valid IPv4 address");
  }
  if (!isValidIpv4(instance.dest_ip)) {
    return makeError(AppError::kInvalidArgument, "dest_ip is not a valid IPv4 address");
  }
  if (instance.role == "face0" && instance.source_id != 0x11) {
    return makeError(AppError::kInvalidArgument, "source_id must be 0x11 for role face0");
  }
  if (instance.role == "face1" && instance.source_id != 0x12) {
    return makeError(AppError::kInvalidArgument, "source_id must be 0x12 for role face1");
  }
  if (instance.role == "face2" && instance.source_id != 0x13) {
    return makeError(AppError::kInvalidArgument, "source_id must be 0x13 for role face2");
  }
  if (instance.role == "experiment" && (instance.source_id < 0xF0 || instance.source_id > 0xFE)) {
    return makeError(AppError::kInvalidArgument, "source_id must be in 0xF0..0xFE for experiment");
  }
  if (instance.role == "experiment" && instance.join_barrier_group) {
    return makeError(AppError::kInvalidArgument, "experiment must not join barrier group");
  }
  if (instance.data_enabled && instance.data_profile.empty()) {
    return makeError(AppError::kInvalidArgument, "data_profile is required when data_enabled=true");
  }
  if (instance.heartbeat_enabled && instance.heartbeat_profile.empty()) {
    return makeError(AppError::kInvalidArgument, "heartbeat_profile is required when heartbeat_enabled=true");
  }

  return instance;
}

}  // namespace

support::Result<AppConfig> validateAndBuildConfig(const toml::table& root) {
  static const std::set<std::string> kTopLevelKeys{
      "schema_version", "global", "runtime", "network_defaults", "logging", "profiles", "instances"};

  if (const auto status = validateKnownKeys(root, kTopLevelKeys, "root"); !status.ok()) {
    return status;
  }

  AppConfig config;
  if (const auto value = requireValue<std::string>(root, "schema_version", "root"); !value.ok()) {
    return value.status();
  } else {
    config.schema_version = value.value();
  }
  if (config.schema_version != "1.0") {
    return makeError(AppError::kInvalidArgument, "schema_version must be 1.0");
  }

  const auto* global = root["global"].as_table();
  if (global == nullptr) {
    return makeError(AppError::kInvalidArgument, "global table is required");
  }
  static const std::set<std::string> kAllowedGlobalKeys{
      "app_name", "default_dest_id", "control_epoch", "default_timestamp_mode",
      "sequence_start_data", "sequence_start_heartbeat", "default_data_enabled",
      "default_heartbeat_enabled"};
  if (const auto status = validateKnownKeys(*global, kAllowedGlobalKeys, "global"); !status.ok()) {
    return status;
  }
  config.global.app_name = getOptionalValue<std::string>(*global, "app_name", config.global.app_name);
  config.global.default_dest_id =
      getOptionalValue<std::int64_t>(*global, "default_dest_id", config.global.default_dest_id);
  if (const auto value = requireValue<std::int64_t>(*global, "control_epoch", "global"); !value.ok()) {
    return value.status();
  } else {
    config.global.control_epoch = value.value();
  }
  config.global.default_timestamp_mode =
      getOptionalValue<std::string>(*global, "default_timestamp_mode", config.global.default_timestamp_mode);
  config.global.sequence_start_data =
      getOptionalValue<std::int64_t>(*global, "sequence_start_data", config.global.sequence_start_data);
  config.global.sequence_start_heartbeat = getOptionalValue<std::int64_t>(
      *global, "sequence_start_heartbeat", config.global.sequence_start_heartbeat);
  config.global.default_data_enabled =
      getOptionalValue<bool>(*global, "default_data_enabled", config.global.default_data_enabled);
  config.global.default_heartbeat_enabled =
      getOptionalValue<bool>(*global, "default_heartbeat_enabled", config.global.default_heartbeat_enabled);

  if (const auto* runtime = root["runtime"].as_table()) {
    static const std::set<std::string> kAllowedRuntimeKeys{
        "run_duration_s", "startup_mode", "experiment_control_mode", "stats_period_ms",
        "shutdown_grace_ms", "config_check_only"};
    if (const auto status = validateKnownKeys(*runtime, kAllowedRuntimeKeys, "runtime"); !status.ok()) {
      return status;
    }
    config.runtime.run_duration_s =
        getOptionalValue<std::int64_t>(*runtime, "run_duration_s", config.runtime.run_duration_s);
    config.runtime.startup_mode =
        getOptionalValue<std::string>(*runtime, "startup_mode", config.runtime.startup_mode);
    config.runtime.experiment_control_mode = getOptionalValue<std::string>(
        *runtime, "experiment_control_mode", config.runtime.experiment_control_mode);
    config.runtime.stats_period_ms =
        getOptionalValue<std::int64_t>(*runtime, "stats_period_ms", config.runtime.stats_period_ms);
    config.runtime.shutdown_grace_ms =
        getOptionalValue<std::int64_t>(*runtime, "shutdown_grace_ms", config.runtime.shutdown_grace_ms);
    config.runtime.config_check_only =
        getOptionalValue<bool>(*runtime, "config_check_only", config.runtime.config_check_only);
  }

  if (const auto* network_defaults = root["network_defaults"].as_table()) {
    static const std::set<std::string> kAllowedNetworkKeys{
        "data_src_port", "data_dst_port", "socket_sndbuf_bytes", "dscp_hint"};
    if (const auto status = validateKnownKeys(*network_defaults, kAllowedNetworkKeys, "network_defaults");
        !status.ok()) {
      return status;
    }
    config.network_defaults.data_src_port =
        getOptionalValue<std::int64_t>(*network_defaults, "data_src_port", config.network_defaults.data_src_port);
    config.network_defaults.data_dst_port =
        getOptionalValue<std::int64_t>(*network_defaults, "data_dst_port", config.network_defaults.data_dst_port);
    config.network_defaults.socket_sndbuf_bytes = getOptionalValue<std::int64_t>(
        *network_defaults, "socket_sndbuf_bytes", config.network_defaults.socket_sndbuf_bytes);
    config.network_defaults.dscp_hint =
        getOptionalValue<std::string>(*network_defaults, "dscp_hint", config.network_defaults.dscp_hint);
  }

  if (const auto* logging = root["logging"].as_table()) {
    static const std::set<std::string> kAllowedLoggingKeys{
        "level", "dir", "console_enable", "file_enable", "rotate_size_mb", "rotate_keep_files",
        "dump_effective_config"};
    if (const auto status = validateKnownKeys(*logging, kAllowedLoggingKeys, "logging"); !status.ok()) {
      return status;
    }
    config.logging.level = getOptionalValue<std::string>(*logging, "level", config.logging.level);
    config.logging.dir = getOptionalValue<std::string>(*logging, "dir", config.logging.dir);
    config.logging.console_enable =
        getOptionalValue<bool>(*logging, "console_enable", config.logging.console_enable);
    config.logging.file_enable =
        getOptionalValue<bool>(*logging, "file_enable", config.logging.file_enable);
    config.logging.rotate_size_mb =
        getOptionalValue<std::int64_t>(*logging, "rotate_size_mb", config.logging.rotate_size_mb);
    config.logging.rotate_keep_files =
        getOptionalValue<std::int64_t>(*logging, "rotate_keep_files", config.logging.rotate_keep_files);
    config.logging.dump_effective_config =
        getOptionalValue<bool>(*logging, "dump_effective_config", config.logging.dump_effective_config);
  }

  if (const auto* profiles = root["profiles"].as_table()) {
    static const std::set<std::string> kAllowedProfileGroups{"data", "heartbeat"};
    if (const auto status = validateKnownKeys(*profiles, kAllowedProfileGroups, "profiles"); !status.ok()) {
      return status;
    }

    if (const auto* data_profiles = (*profiles)["data"].as_table()) {
      for (const auto& [key, node] : *data_profiles) {
        const auto* profile_table = node.as_table();
        if (profile_table == nullptr) {
          return makeError(AppError::kInvalidArgument, "profiles.data entries must be tables");
        }
        if (auto profile = parseDataProfile(*profile_table); !profile.ok()) {
          return profile.status();
        } else {
          config.data_profiles.emplace(std::string(key.str()), std::move(profile.value()));
        }
      }
    }

    if (const auto* heartbeat_profiles = (*profiles)["heartbeat"].as_table()) {
      for (const auto& [key, node] : *heartbeat_profiles) {
        const auto* profile_table = node.as_table();
        if (profile_table == nullptr) {
          return makeError(AppError::kInvalidArgument, "profiles.heartbeat entries must be tables");
        }
        if (auto profile = parseHeartbeatProfile(*profile_table); !profile.ok()) {
          return profile.status();
        } else {
          config.heartbeat_profiles.emplace(std::string(key.str()), std::move(profile.value()));
        }
      }
    }
  }

  const auto* instances = root["instances"].as_array();
  if (instances == nullptr || instances->empty()) {
    return makeError(AppError::kInvalidArgument, "instances array is required");
  }

  std::set<std::string> names;
  std::set<std::string> bind_ips;
  std::set<std::int64_t> source_ids;
  for (const auto& node : *instances) {
    const auto* instance_table = node.as_table();
    if (instance_table == nullptr) {
      return makeError(AppError::kInvalidArgument, "instances entries must be tables");
    }

    if (auto instance = parseInstance(*instance_table, config.global, config.network_defaults); !instance.ok()) {
      return instance.status();
    } else {
      const auto& parsed = instance.value();
      if (!names.insert(parsed.name).second) {
        return makeError(AppError::kInvalidArgument, "instance name must be unique");
      }
      if (!bind_ips.insert(parsed.bind_ip).second) {
        return makeError(AppError::kInvalidArgument, "bind_ip must be unique");
      }
      if (!source_ids.insert(parsed.source_id).second) {
        return makeError(AppError::kInvalidArgument, "source_id must be unique");
      }
      if (parsed.data_enabled && !config.data_profiles.contains(parsed.data_profile)) {
        return makeError(AppError::kInvalidArgument, "data_profile reference does not exist");
      }
      if (parsed.heartbeat_enabled && !config.heartbeat_profiles.contains(parsed.heartbeat_profile)) {
        return makeError(AppError::kInvalidArgument, "heartbeat_profile reference does not exist");
      }
      config.instances.push_back(parsed);
    }
  }

  return config;
}

}  // namespace radar_sender::config
