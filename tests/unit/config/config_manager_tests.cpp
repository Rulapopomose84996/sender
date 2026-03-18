#include <gtest/gtest.h>

#include "config/config_manager.h"

namespace {

TEST(BuildSmoke, UnitTestExecutableBuilds) {
  SUCCEED();
}

TEST(ConfigManagerTest, ParsesValidMinimalConfig) {
  const auto config_text = R"(
schema_version = "1.0"

[global]
app_name = "radar_signal_source_v1"
default_dest_id = 0x01
control_epoch = 1
default_timestamp_mode = "system_ms"
sequence_start_data = 1
sequence_start_heartbeat = 1
default_data_enabled = true
default_heartbeat_enabled = true

[runtime]
run_duration_s = 0
startup_mode = "barrier"
experiment_control_mode = "independent"
stats_period_ms = 1000
shutdown_grace_ms = 3000
config_check_only = false

[network_defaults]
data_src_port = 9999
data_dst_port = 9999
socket_sndbuf_bytes = 8388608
dscp_hint = "best_effort"

[logging]
level = "info"
dir = "./logs"
console_enable = true
file_enable = true
rotate_size_mb = 100
rotate_keep_files = 10
dump_effective_config = true

[profiles.data.face_base]
enable = true
rate_mode = "bitrate"
rate_mbps = 2000.0
timestamp_mode = "system_ms"
logic_time_start_ms = 0
logic_time_step_ms = 1
frame_counter_mode = "increment"
frame_counter_start = 0
cpi_count_base = 0
beam_id = 0
pulse_index = 0
sample_count = 160
health_summary = 0
data_timestamp_mode = "same_as_common_header"
channel_mask = 0x0003
raw_mode = "iq_constant"
iq_i_const = 1024
iq_q_const = -1024

[profiles.data.face_base.snapshot]
azimuth_angle_raw = 0
elevation_angle_raw = 0
work_freq_index = 0
mgc_gain_raw = 0
signal_bandwidth_raw = 0
pulse_width_raw = 0
pulse_period_raw = 0
accumulation_count = 1
tilt_sensor_x_raw = 0
tilt_sensor_y_raw = 0
heading_angle_raw = 0
bds_longitude_raw = 0
bds_latitude_raw = 0
bds_altitude_raw = 0

[profiles.heartbeat.hb_face]
enable = true
hz = 1.0
timestamp_mode = "system_ms"
logic_time_start_ms = 0
logic_time_step_ms = 1000
system_status_alive = 0
system_status_state = 0
core_temp_x10_c = 320
panel_temp_x10_c = 300
op_mode = 0
time_coord_source = 2
device_number = 1
time_offset_ns = 0
error_counter_rx_control = 0
error_counter_tx_drop = 0
error_counter_crc = 0
error_counter_reboot = 0
lo_lock_flags = 0
supply_current_raw = 0
tr_comm_status = 0
voltage_stability_flags = 0

[[instances]]
name = "face0"
enable = true
role = "face0"
physical_port_index = 0
bind_ip = "10.0.1.11"
dest_ip = "10.0.0.1"
data_enabled = true
heartbeat_enabled = true
source_id = 0x11
dest_id = 0x01
data_profile = "face_base"
heartbeat_profile = "hb_face"
shared_src_port = 9999
shared_dst_port = 9999
join_barrier_group = true
)";

  radar_sender::config::ConfigManager manager;
  const auto result = manager.loadFromString(config_text);

  ASSERT_TRUE(result.ok()) << result.status().message();
  const auto& config = result.value();
  ASSERT_EQ(config.instances.size(), 1u);
  ASSERT_EQ(config.data_profiles.size(), 1u);
  ASSERT_EQ(config.heartbeat_profiles.size(), 1u);
  EXPECT_EQ(config.schema_version, "1.0");
  EXPECT_EQ(config.instances.front().name, "face0");
  EXPECT_EQ(config.instances.front().source_id, 0x11);
  EXPECT_EQ(config.data_profiles.at("face_base").derived.payload_len, 1360u);
  EXPECT_EQ(config.data_profiles.at("face_base").derived.udp_payload_bytes, 1392u);
}

TEST(ConfigManagerTest, RejectsMissingProfileReference) {
  const auto config_text = R"(
schema_version = "1.0"

[global]
control_epoch = 1

[runtime]
startup_mode = "barrier"

[network_defaults]

[logging]

[profiles.data.face_base]
rate_mode = "pps"
pps = 1000
sample_count = 160
channel_mask = 0x0001
raw_mode = "fixed"

[profiles.data.face_base.snapshot]
azimuth_angle_raw = 0
elevation_angle_raw = 0
work_freq_index = 0
mgc_gain_raw = 0
signal_bandwidth_raw = 0
pulse_width_raw = 0
pulse_period_raw = 0
accumulation_count = 1
tilt_sensor_x_raw = 0
tilt_sensor_y_raw = 0
heading_angle_raw = 0
bds_longitude_raw = 0
bds_latitude_raw = 0
bds_altitude_raw = 0

[[instances]]
name = "face0"
role = "face0"
bind_ip = "10.0.1.11"
dest_ip = "10.0.0.1"
source_id = 0x11
data_enabled = true
heartbeat_enabled = true
data_profile = "face_base"
heartbeat_profile = "missing_profile"
)";

  radar_sender::config::ConfigManager manager;
  const auto result = manager.loadFromString(config_text);

  ASSERT_FALSE(result.ok());
  EXPECT_EQ(result.status().code(), radar_sender::support::AppError::kInvalidArgument);
  EXPECT_NE(result.status().message().find("heartbeat_profile"), std::string::npos);
}

TEST(ConfigManagerTest, RejectsInvalidIpv4Address) {
  const auto config_text = R"(
schema_version = "1.0"

[global]
control_epoch = 1

[runtime]
startup_mode = "barrier"

[network_defaults]

[logging]

[profiles.data.face_base]
rate_mode = "pps"
pps = 1000
sample_count = 160
channel_mask = 0x0001
raw_mode = "fixed"

[profiles.data.face_base.snapshot]
azimuth_angle_raw = 0
elevation_angle_raw = 0
work_freq_index = 0
mgc_gain_raw = 0
signal_bandwidth_raw = 0
pulse_width_raw = 0
pulse_period_raw = 0
accumulation_count = 1
tilt_sensor_x_raw = 0
tilt_sensor_y_raw = 0
heading_angle_raw = 0
bds_longitude_raw = 0
bds_latitude_raw = 0
bds_altitude_raw = 0

[[instances]]
name = "face0"
role = "face0"
bind_ip = "not-an-ip"
dest_ip = "10.0.0.1"
source_id = 0x11
data_enabled = true
heartbeat_enabled = false
data_profile = "face_base"
)";

  radar_sender::config::ConfigManager manager;
  const auto result = manager.loadFromString(config_text);

  ASSERT_FALSE(result.ok());
  EXPECT_EQ(result.status().code(), radar_sender::support::AppError::kInvalidArgument);
  EXPECT_NE(result.status().message().find("bind_ip"), std::string::npos);
}

TEST(ConfigManagerTest, RejectsSourceIdRoleMismatch) {
  const auto config_text = R"(
schema_version = "1.0"

[global]
control_epoch = 1

[runtime]
startup_mode = "barrier"

[network_defaults]

[logging]

[profiles.data.face_base]
rate_mode = "pps"
pps = 1000
sample_count = 160
channel_mask = 0x0001
raw_mode = "fixed"

[profiles.data.face_base.snapshot]
azimuth_angle_raw = 0
elevation_angle_raw = 0
work_freq_index = 0
mgc_gain_raw = 0
signal_bandwidth_raw = 0
pulse_width_raw = 0
pulse_period_raw = 0
accumulation_count = 1
tilt_sensor_x_raw = 0
tilt_sensor_y_raw = 0
heading_angle_raw = 0
bds_longitude_raw = 0
bds_latitude_raw = 0
bds_altitude_raw = 0

[[instances]]
name = "face0"
role = "face0"
bind_ip = "10.0.1.11"
dest_ip = "10.0.0.1"
source_id = 0x12
data_enabled = true
heartbeat_enabled = false
data_profile = "face_base"
)";

  radar_sender::config::ConfigManager manager;
  const auto result = manager.loadFromString(config_text);

  ASSERT_FALSE(result.ok());
  EXPECT_EQ(result.status().code(), radar_sender::support::AppError::kInvalidArgument);
  EXPECT_NE(result.status().message().find("source_id"), std::string::npos);
}

TEST(ConfigManagerTest, RejectsPayloadLengthOverProtocolLimit) {
  const auto config_text = R"(
schema_version = "1.0"

[global]
control_epoch = 1

[runtime]
startup_mode = "barrier"

[network_defaults]

[logging]

[profiles.data.face_base]
rate_mode = "pps"
pps = 1000
sample_count = 9000
channel_mask = 0x000F
raw_mode = "fixed"

[profiles.data.face_base.snapshot]
azimuth_angle_raw = 0
elevation_angle_raw = 0
work_freq_index = 0
mgc_gain_raw = 0
signal_bandwidth_raw = 0
pulse_width_raw = 0
pulse_period_raw = 0
accumulation_count = 1
tilt_sensor_x_raw = 0
tilt_sensor_y_raw = 0
heading_angle_raw = 0
bds_longitude_raw = 0
bds_latitude_raw = 0
bds_altitude_raw = 0

[[instances]]
name = "face0"
role = "face0"
bind_ip = "10.0.1.11"
dest_ip = "10.0.0.1"
source_id = 0x11
data_enabled = true
heartbeat_enabled = false
data_profile = "face_base"
)";

  radar_sender::config::ConfigManager manager;
  const auto result = manager.loadFromString(config_text);

  ASSERT_FALSE(result.ok());
  EXPECT_EQ(result.status().code(), radar_sender::support::AppError::kOutOfRange);
  EXPECT_NE(result.status().message().find("PayloadLen"), std::string::npos);
}

}  // namespace
