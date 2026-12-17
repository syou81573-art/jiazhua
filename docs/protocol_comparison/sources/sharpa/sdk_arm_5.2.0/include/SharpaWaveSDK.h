#ifndef SHARPA_SDK_H
#define SHARPA_SDK_H

#include <stdint.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include <any>
#include <array>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <tuple>
#include <utility>

#include "def.h"

#define SHARPA_SDK_VERSION "5.2.0"
/**
 * @file SharpaWaveSDK.h
 * @brief All-in-one header file for SharpaWaveSDK
 *
 * This header file contains all necessary declarations and definitions for
 * using libSharpaHand.so. Users can simply include this single header to access
 * all SharpaWaveSDK functionality.
 *
 * Usage:
 * @code
 * #include "SharpaWaveSDK.h"
 *
 * auto manager = sharpa::SharpaWaveManager::get_instance();
 * // Get available devices
 * auto devices = manager.get_all_devices();
 *
 * // Connect to a device
 * auto& wave = manager.connect("HAND-L-0001");
 *
 * // Get device state
 * auto state = wave.get_states();
 *
 * // Set joint positions
 * std::vector<float> angles = {0.1f, 0.2f, 0.3f, ...};
 * wave.set_joint_position(angles);
 *
 * // Use tactile functionality
 * auto frame = wave.fetch_tactile_frame(0);
 *
 * @endcode
 */


namespace sharpa {
// Enums
enum class DeviceType {
  HAND = 0,       ///< 0: Robotic hand (default)
  GLOVE = 1,      ///< 1: Sensor glove
  UNKNOWN = 0xFF  ///< 0xFF: Undetermined device type
};

enum class HandSide {
  LEFT = 0,  ///< 0: Left-handed configuration
  RIGHT = 1  ///< 1: Right-handed configuration
};

enum class WallClockSyncMethod : uint16_t {
  NONE = 0,   ///< Disable Hand wall-clock synchronization.
  HTTPS = 1,  ///< One-shot UTC set followed by free-running local time.
  NTP = 2,    ///< Continuous NTP synchronization.
  PTP = 3,    ///< IEEE 1588 PTP synchronization.
  GPTP = 4,   ///< IEEE 802.1AS/gPTP synchronization.
};

enum class WallClockSyncState : uint8_t {
  DISABLED = 0,      ///< Method is NONE and no wall-clock writer is active.
  SWITCHING = 1,     ///< The Hand is replacing the current sync method.
  ACQUIRING = 2,     ///< A method is running but has not reached validity.
  LOCKED = 3,        ///< A continuous source currently meets validity limits.
  FREE_RUNNING = 4,  ///< HTTPS set succeeded; the local clock now runs freely.
  HOLDOVER = 5,      ///< A previously valid continuous source is temporarily lost.
  UNSYNCED = 6,      ///< No valid synchronization has been established.
  FAULT = 7,         ///< Wall-clock synchronization failed.
};

enum class TimeAccuracyClass : uint8_t {
  INVALID = 0,
  UNKNOWN = 1,
  COARSE = 2,
  LT_100_MILLISECOND = 3,
  LT_10_MILLISECOND = 4,
  LT_1_MILLISECOND = 5,
  LT_100_MICROSECOND = 6,
  LT_10_MICROSECOND = 7,
};

enum class WallClockSyncErrorCode : int32_t {
  NONE = 0,                  ///< No wall-clock synchronization error has been recorded.
  INVALID_CONFIG = 1,       ///< Method/profile/domain/source combination is invalid.
  START_FAILED = 2,         ///< A required synchronization process failed to start.
  PROCESS_EXITED = 3,       ///< A managed synchronization process exited unexpectedly.
  HEALTH_FAULT = 4,         ///< Source freshness, offset, or delay checks failed.
  STOP_FAILED = 5,          ///< The active managed writer could not be stopped.
  WRITER_CONFLICT = 6,      ///< Another component is also writing the Hand wall clock.
  EXTERNAL_STOP_FAILED = 7, ///< A conflicting external writer could not be stopped.
  PERSISTENCE_FAILED = 8,   ///< Configuration, generation, or transaction persistence failed.
  // Value 9 is reserved.
  HTTPS_REJECTED = 10,      ///< The one-shot HTTPS transaction was rejected.
};

struct TimeSyncProtocolVersion {
  uint16_t major = 1;
  uint16_t minor = 0;
};

struct NtpConfig {
  std::string server_address;
  int8_t min_poll_exponent = 6;
  int8_t max_poll_exponent = 10;
  bool iburst = true;
};

enum class PtpNetworkTransport : uint8_t {
  UDP_IPV4 = 0,
  L2 = 1,
};

enum class PtpDelayMechanism : uint8_t {
  E2E = 0,
  P2P = 1,
};

enum class PtpUpstreamSelectionMode : uint8_t {
  STANDARD = 0,
  STATIC_SINGLE_UPSTREAM = 1,
};

enum class PtpUtcOffsetPolicy : uint8_t {
  FROM_TIME_PROPERTIES = 0,
  UPSTREAM_IS_UTC = 1,
};

struct PtpCommonConfig {
  uint8_t domain_number = 0;
  PtpUtcOffsetPolicy utc_offset_policy =
      PtpUtcOffsetPolicy::FROM_TIME_PROPERTIES;
  PtpUpstreamSelectionMode upstream_selection_mode =
      PtpUpstreamSelectionMode::STANDARD;
  int8_t log_sync_interval = 0;
  int8_t log_announce_interval = 1;
  uint8_t sync_receipt_timeout = 3;
  uint8_t announce_receipt_timeout = 3;
};

struct PtpConfig {
  PtpCommonConfig common;
  PtpNetworkTransport network_transport = PtpNetworkTransport::UDP_IPV4;
  PtpDelayMechanism delay_mechanism = PtpDelayMechanism::E2E;
  int8_t log_min_delay_req_interval = 0;
  int8_t log_min_pdelay_req_interval = 0;
};

struct GptpConfig {
  PtpCommonConfig common;
  int8_t log_min_pdelay_req_interval = 0;
  uint32_t neighbor_prop_delay_threshold_ns = 800;
};

template <typename T>
struct NumericRange {
  T min{};
  T max{};
};

struct NtpConfigCapabilities {
  uint16_t max_server_address_bytes = 127;
  NumericRange<int8_t> poll_exponent_range;
};

struct PtpCommonConfigCapabilities {
  NumericRange<uint8_t> domain_number_range;
  uint8_t transmit_minor_version = 0;
  std::vector<PtpUtcOffsetPolicy> utc_offset_policies;
  std::vector<PtpUpstreamSelectionMode> upstream_selection_modes;
  NumericRange<int8_t> log_sync_interval_range;
  NumericRange<int8_t> log_announce_interval_range;
  NumericRange<uint8_t> sync_receipt_timeout_range;
  NumericRange<uint8_t> announce_receipt_timeout_range;
};

struct PtpTransportCapabilities {
  PtpNetworkTransport network_transport = PtpNetworkTransport::UDP_IPV4;
  std::vector<PtpDelayMechanism> delay_mechanisms;
};

struct PtpConfigCapabilities {
  PtpCommonConfigCapabilities common;
  std::vector<PtpTransportCapabilities> transports;
  NumericRange<int8_t> log_min_delay_req_interval_range;
  NumericRange<int8_t> log_min_pdelay_req_interval_range;
};

struct GptpConfigCapabilities {
  PtpCommonConfigCapabilities common;
  NumericRange<int8_t> log_min_pdelay_req_interval_range;
  NumericRange<uint32_t> neighbor_prop_delay_threshold_ns_range;
};

enum class TimeSyncStreamType : uint8_t {
  JOINT = 0,
  TACTILE = 1,
  ESKIN = 2,
  IMU = 3,
  DEBUG = 4,
};

// Physical acquisition reference point to the Hand timestamp, per data stream.
// This is separate from clock synchronization / mono mapping uncertainty.
struct StreamTimingCapability {
  TimeSyncStreamType stream_type = TimeSyncStreamType::JOINT;
  TimeAccuracyClass accuracy = TimeAccuracyClass::INVALID;
  // 0 means no quantitative bound is available, never a zero-error guarantee.
  uint32_t capture_to_stamp_error_upper_bound_us = 0;
};

struct WallClockSyncCapabilities {
  TimeSyncProtocolVersion version{};
  std::vector<WallClockSyncMethod> supported_methods;
  std::optional<NtpConfigCapabilities> ntp;
  std::optional<PtpConfigCapabilities> ptp;
  std::optional<GptpConfigCapabilities> gptp;
  // Empty means no records were supplied; UNKNOWN records remain UNKNOWN.
  std::vector<StreamTimingCapability> stream_timing;
};

struct NoWallClockSyncConfig {};
struct HttpsWallClockSyncConfig {};

using WallClockSyncSelection =
    std::variant<NoWallClockSyncConfig, HttpsWallClockSyncConfig, NtpConfig,
                 PtpConfig, GptpConfig>;

struct WallClockSyncConfigRequest {
  TimeSyncProtocolVersion version{};
  WallClockSyncSelection selection;
};

struct WallClockSyncConfigSnapshot {
  TimeSyncProtocolVersion version{};
  WallClockSyncSelection configured;
  uint64_t config_revision = 0;
};

struct WallClockSyncStatus {
  TimeSyncProtocolVersion version{};
  uint64_t config_revision = 0;
  uint64_t applied_revision = 0;
  WallClockSyncState state = WallClockSyncState::DISABLED;
  TimeAccuracyClass accuracy = TimeAccuracyClass::INVALID;
  uint32_t wall_generation = 0;
  WallClockSyncErrorCode last_error = WallClockSyncErrorCode::NONE;
  std::string active_source;
  bool gptp_as_capable = false;
};

/**
 * @brief Control Source
 * @details Control Source is used to filter udp packet by content,
 *          Unmatched control source packet will be dropped
 */
enum class ControlSource {
  APP = 0,      ///< 0: Controlled by master device
  GLOVE = 1,      ///< 1: COntrolled by Glove
  SDK = 4,         ///< 4: Controlled via SDK API
  IDLE = 7  ///< 7: IDLE
};

/**
 * @brief Control mode enum (values match firmware / protocol).
 * @details
 *          ZERO_FORCE (10): zero force mode — low apparent torque so joints can be moved by hand;
 *          protocol / firmware still use numeric id 10.
 *          POSITION: position control.
 *          MIT: MIT-style impedance control (legacy force-style mode id 11).
 *          ADMITTANCE: admittance control.
 *          UNKNOWN: unknown.
 */
enum class ControlMode {
  ZERO_FORCE = 10,  ///< 10: Zero force mode
  POSITION = 13,    ///< 13: Position control mode
  ADMITTANCE = 14,  ///< 14: Admittance control mode
  MIT = 15,         ///< 15: MIT impedance / legacy force control
  UNKNOWN = 0xFF    ///< 0xFF: Unknown control mode
};

/**
 * @brief Error code enum
 * @details Error code is generated with communication with hardware,
 *        thus mainly caused by tcp connection and packet reception.
 */

enum class ErrorCode : int {
  SUCCESS = 0x00,                             ///< 0x00: Operation successful
  INVALID_INPUT_PARAMETER = 0x01,              ///< 0x01: Invalid parameter passed
  FAILURE_TO_CONNECT_TO_SERVER = 0x02,         ///< 0x02: Connection failure
  NO_VALID_DATA_RETURNED = 0x03,              ///< 0x03: No response data received
  SERVER_DOES_NOT_HAVE_ENOUGH_MEMORY = 0x04,  ///< 0x04: Device memory full
  SERVER_DOES_NOT_SUPPORT_THIS_COMMAND_YET = 0x05, ///< 0x05: Unsupported command
  SERVER_FAILS_TO_COMMUNICATE_WITH_DRIVER = 0x06,  ///< 0x06: Internal communication failure
  INNER_ERROR = 0x07,                         ///< 0x07: Internal system error
  SAVE_PARAM_TO_FLASH_ERROR = 0x08,            ///< 0x08: Flash write failure
  INVALID_HEADER = 0x09,                       ///< 0x09: Protocol header invalid
  PAYLOAD_TOO_LARGE = 0x0A,                    ///< 0x0A: Data exceeds max size
  INCOMPLETE_PAYLOAD = 0x0B,                  ///< 0x0B: Partial data received
  CRC_ERROR = 0x0C,                           ///< 0x0C: Checksum validation failed
  OPERATION_NOT_ALLOWED = 0x0D,                ///< 0x0D: Command not permitted
  TCP_SEND_FAILED = 0x10,                     ///< 0x10: TCP transmission failure
  TCP_RECV_FAILED = 0x11,                     ///< 0x11: TCP reception failure
  INVALID_RESPONSE = 0x12,                    ///< 0x12: Malformed response
  TACTILE_NOT_SUPPORTED = 0x13,               ///< 0x13: Tactile feature not supported by firmware
  BUSY = 0x14, ///< 0x14: Configuration application in progress
  PROTOCOL_INCOMPATIBLE =
      0x15, ///< 0x15: Time-sync protocol version is unsupported
  CONFIG_NOT_EXPRESSIBLE =
      0x16, ///< 0x16: Current device config cannot be represented
  PERSISTENCE_FAILED = 0x17, ///< 0x17: Time-sync config was not durably stored
  RESULT_UNCERTAIN =
      0x18, ///< 0x18: Config may have been stored; query before retrying
  UNKNOWN_RSP_CODE = 0xFF,                    ///< 0xFF: Unknown response code
};

/**
 * @brief Fault code enum, fault code source from hardware & software
 * @details Uses 16-bit module-based codes (0x01xx–0x08xx). Legacy 8-bit values (1–254 except
 *          reserved) are no longer enumerated here; map them in your stack or treat as UNKNOWN_ERROR.
 *          UNKNOWN_ERROR (255) remains for unclassified / legacy unknown.
 */
enum class FaultCode : int {
  NORMAL = 0,        ///< Normal
  UNKNOWN_ERROR = 255,  ///< Unknown or unclassified (incl. legacy 8-bit not mapped)

  // 01_System (module = 0x01)
  ERROR_SYSTEM_LOAD_HIGH = 0x0101,                ///< Warning System load high
  ERROR_SYSTEM_USERDATA_SPACE_LOW = 0x0102,       ///< Warning userdata free space low (<20MB)
  ERROR_SYSTEM_USERDATA_INODE_LOW = 0x0103,       ///< Warning userdata free inodes low (<100)
  ERROR_SYSTEM_FIRMWARE_VERSION_LOW = 0x0104,    ///< Warning system firmware version low
  ERROR_SYSTEM_USERDATA_SPACE_CRIT = 0x0141,      ///< Error userdata free space critical (<5MB)
  ERROR_SYSTEM_USERDATA_INODE_CRIT = 0x0142,      ///< Error userdata free inodes critical (<25)
  ERROR_SYSTEM_APP_OTA_KEY_MISSING = 0x0143,      ///< Error missing App OTA key (W02/W02T; sub:1=pub 2=aes 3=both)
  ERROR_SYSTEM_ZERO_ERROR = 0x0181,               ///< Critical System zero error
  ERROR_SYSTEM_CALIB_PARAM_LOAD_FAILED = 0x0182,  ///< Critical System calibration parameter load failed
  ERROR_SYSTEM_MOTION_CTRL_THREAD_HANG = 0x0183,  ///< Critical System motion control thread hang

  // 02_BatteryControl (module = 0x02)
  ERROR_POWER_MCU_VERSION_LOW = 0x0201,         ///< Warning Hub MCU version low
  ERROR_POWER_MCU_COMMUNICATION_ERROR = 0x0202, ///< Warning Hub MCU communication error
  ERROR_POWER_LOW_VOLTAGE = 0x0203,             ///< Warning Power low voltage
  ERROR_POWER_LOW_VOLTAGE_FLAPPING = 0x0204,    ///< Warning Power low voltage flapping
  ERROR_POWER_HW_SHORT_PROTECTION = 0x0205,     ///< Warning Hardware short-circuit protection
  ERROR_POWER_UNDERVOLTAGE_THRESHOLD = 0x0240,  ///< Error Power undervoltage threshold
  ERROR_POWER_HAND_OVERCURRENT = 0x0241,        ///< Error Whole-hand overcurrent protection
  ERROR_POWER_HW_SHORT_PROTECTION_REPEATED = 0x0242,  ///< Error Hardware short-circuit protection boot cumulative trip (power cut)
  ERROR_POWER_MOTOR_POWER_OFF_FAILED = 0x0243,  ///< Error Motor power off failed
  ERROR_POWER_OVER_CURRENT = 0x0280,            ///< Critical Power over current
  ERROR_POWER_OVER_VOLTAGE = 0x0281,            ///< Critical Power over voltage

  // 03_Motor (module = 0x03)
  ERROR_MOTOR_GEAR_RATIO_WARNING = 0x0301,    ///< Warning Motor gear ratio warning
  ERROR_MOTOR_ANGLE_DEVIATION_WARNING = 0x0302,   ///< Warning Motor angle deviation over 10 degrees
  ERROR_MOTOR_PROGRAM_WAIT = 0x0308,         ///< Warning Motor program update pending / bootloader wait
  ERROR_MOTOR_SW = 0x0340,                   ///< Error Motor software error
  ERROR_MOTOR_OVERVOLTAGE = 0x0341,          ///< Error Motor overvoltage protection
  ERROR_MOTOR_UNDERVOLTAGE = 0x0342,         ///< Error Motor undervoltage protection (raw code during clear window)
  ERROR_MOTOR_UV_INIT_CLEAR_FAILED = 0x0346, ///< Error Motor undervoltage still set after init clear
  ERROR_MOTOR_UV_RUNTIME = 0x0347,           ///< Error Motor undervoltage during run
  ERROR_MOTOR_OVERHEAT = 0x0343,             ///< Error Motor overheat protection
  ERROR_MOTOR_START_FAIL = 0x0344,           ///< Error Motor start fail
  ERROR_MOTOR_SPEED_FB = 0x0345,             ///< Error Motor speed feedback error
  ERROR_MOTOR_ENC_HS = 0x0348,               ///< Error Motor high speed encoder error
  ERROR_MOTOR_ENC_LS = 0x0349,               ///< Error Motor low speed encoder error
  ERROR_MOTOR_ALIGN = 0x034C,                ///< Error Motor alignment error
  ERROR_MOTOR_UNKNOWN = 0x0350,              ///< Error Motor unknown error
  ERROR_MOTOR_COMMUNICATION_ERROR = 0x0351,  ///< Error Motor communication error/offline
  ERROR_MOTOR_GEAR_RATIO_ERROR = 0x0352,     ///< ERROR High/Low motor ratio error > 50%
  ERROR_MOTOR_ANGLE_DEVIATION_ERROR = 0x0353,         ///< ERROR High/Low motor gap over 15 degrees
  ERROR_JOINT_FORCE_FEEDBACK_ACQUIRE = 0x0363,        ///< Error Joint and force feedback acquisition abnormal

  // 04_Strain (module = 0x04)
  ERROR_STRAIN_PHYSICAL_DAMAGE_SUSPECT = 0x0401,  ///< WARNING Physical damage suspected
  ERROR_STRAIN_FORCE_OUT_OF_RANGE = 0x0402,       ///< WARNING Force/torque out of range
  ERROR_STRAIN_WIRE_BREAK = 0x0403,               ///< ERROR Strain gauge wire break / open circuit
  ERROR_STRAIN_CALIB_PARAM_ERROR = 0x0440,        ///< Error Strain calibration parameter error
  ERROR_STRAIN_SAMPLING_ABNORMAL = 0x0441,        ///< Error Strain sampling abnormal

  // 05_Motion Control (module = 0x05)
  ERROR_JOINT_LIMIT_EXCEEDED = 0x0501,                 ///< WARNING Joint angle limit exceeded
  ERROR_VELOCITY_LIMIT_EXCEEDED = 0x0502,              ///< WARNING Joint velocity limit exceeded
  ERROR_TORQUE_LIMIT_EXCEEDED = 0x0503,                ///< WARNING Joint torque limit exceeded
  ERROR_CONTROL_JITTER_OVER_LIMIT = 0x0504,            ///< WARNING Control jitter over limit
  ERROR_CONTROL_TASK_TIMEOUT = 0x0505,                 ///< WARNING Control task timeout
  ERROR_LOW_SPEED_MIDPOINT_UNCALIBRATED_WARN = 0x0506, ///< WARNING Low-speed midpoint uncalibrated
  ERROR_LOW_SPEED_CONFIG_INVALID_WARN = 0x0507,        ///< WARNING Low-speed mode config/preflight invalid
  ERROR_LOW_SPEED_MIDPOINT_UNCALIBRATED = 0x0540,      ///< ERROR Low-speed midpoint uncalibrated (blocks low-speed enable)
  ERROR_LOW_SPEED_CONFIG_INVALID = 0x0541,             ///< ERROR Low-speed mode config/preflight invalid (blocks low-speed enable)
  ERROR_STARTUP_LS_FAULT_SELF_CALIB_REQUIRED = 0x0542, ///< ERROR Startup LS encoder fault (manual self-calibration required)

  // 06_Temperature Management (module = 0x06)
  ERROR_TEMP_WARM = 0x0601,             ///< WARNING: temperature 70–80 °C
  ERROR_TEMP_HOT = 0x0602,              ///< WARNING: temperature 80–90 °C
  ERROR_TEMP_VERY_HOT = 0x0603,         ///< WARNING: temperature above 90 °C
  ERROR_TEMP_COOLING_FAILURE = 0x0640,  ///< ERROR Cooling system failure

  // 07_Tactile (module = 0x07)
  ERROR_TOUCH_CONFIG_READ_ERROR = 0x0701,    ///< ERROR Touch configuration read error
  ERROR_TOUCH_CONFIG_WRITE_ERROR = 0x0702,   ///< ERROR Touch configuration write error
  ERROR_TOUCH_FLASH_READ_ERROR = 0x0703,     ///< ERROR Touch flash read error
  ERROR_TOUCH_FLASH_WRITE_ERROR = 0x0704,    ///< ERROR Touch flash write error
  ERROR_TOUCH_CONFIG_UNPACK_ERROR = 0x0705,  ///< ERROR Touch configuration unpack error
  ERROR_TOUCH_CONFIG_INVALID = 0x0706,       ///< ERROR Touch configuration invalid
  WARNING_TOUCH_SENSOR_CONNECTION_UNSTABLE = 0x0707,  ///< WARNING Touch sensor connection unstable
  ERROR_TOUCH_FPS_LOW = 0x0708,              ///< ERROR Touch channel frame rate too low
  ERROR_TOUCH_UDP_SEND_STALL = 0x0709,       ///< ERROR Touch stream UDP send stall
  ERROR_TOUCH_G0_I6_CFG_READ = 0x070A,       ///< ERROR Touch model version config read error
  ERROR_TOUCH_ELASTOMER_PARTS_MATCH_FAILED =
      0x070B,  ///< ERROR Touch elastomer read or match failed
  ERROR_TOUCH_SENSOR_NOT_DETECTED = 0x0740,  ///< ERROR Touch sensor not detected
  ERROR_TOUCH_SENSOR_MCU1_COMMUNICATION_ERROR =
      0x0741,                                   ///< ERROR Touch sensor MCU1 communication error
  ERROR_TOUCH_NPU_MODEL_FILE_MISSING = 0x0742,  ///< ERROR Touch NPU model file missing
  ERROR_TOUCH_SENSOR_I2C_COMMUNICATION_ERROR = 0x0743,  ///< ERROR Touch sensor I2C communication error
  ERROR_TOUCH_V4L2_BUF_STALL = 0x0744,       ///< ERROR Touch raw image capture abnormal
  ERROR_TOUCH_RAW_ENCODER_STALL = 0x0745,    ///< ERROR Touch raw image processing abnormal
  ERROR_TOUCH_DEFORM_ENCODER_STALL = 0x0746, ///< ERROR Touch inference image processing abnormal
  ERROR_TOUCH_HW_VERIFY_FAILED = 0x0747,     ///< ERROR Touch hardware verification failed
  ERROR_TOUCH_ELASTOMER_PARTS_CFG_INVALID =
      0x0748,  ///< ERROR Touch fingertip platform / elastomer parts config invalid
  // MIPI/VICAP near-cause (reserved; firmware logs only, not via get_fault_code)
  ERROR_TOUCH_MIPI_BREAKER_FIRED = 0x0749,   ///< ERROR MIPI rkcif breaker auto-reset fired
  ERROR_TOUCH_MIPI_STUCK = 0x074A,           ///< ERROR MIPI rkcif stream stuck
  ERROR_TOUCH_MIPI_IOMMU_PF = 0x074B,        ///< ERROR MIPI IOMMU page fault
  ERROR_TOUCH_MIPI_BREAKER_LIMITED = 0x074C, ///< ERROR MIPI breaker reset rate-limited

  // 09_Network (module = 0x09)
  ERROR_NETWORK_LINK_DOWN = 0x0901,           ///< WARNING Ethernet cable unplugged / carrier down
  ERROR_NETWORK_SPEED_ABNORMAL = 0x0902,     ///< WARNING Ethernet speed not 1000Mbps
  ERROR_NETWORK_DUPLEX_HALF = 0x0903,        ///< WARNING Ethernet half duplex
  ERROR_NETWORK_AUTONEG_ABNORMAL = 0x0904,   ///< WARNING Ethernet autoneg off / no 1000Full advertise
  ERROR_NETWORK_RX_ERR_BURST = 0x0905,       ///< WARNING Ethernet RX error burst
  ERROR_NETWORK_TX_ERR_BURST = 0x0906,       ///< WARNING Ethernet TX error burst
  ERROR_NETWORK_LINK_DOWN_LATCHED = 0x0907,  ///< WARNING Had carrier down (sticky; TCP clear)
  ERROR_NETWORK_JOINT_REPORT_FPS_LOW = 0x090E,  ///< WARNING Joint state report rate below 470 fps
  ERROR_NETWORK_PHY_ERROR = 0x0940,          ///< ERROR Ethernet PHY/link status unreadable
  ERROR_NETWORK_ADMIN_DOWN = 0x0941,         ///< ERROR Ethernet interface admin down
  ERROR_NETWORK_UNEXPECTED_PHY = 0x0942,     ///< ERROR Unexpected / unreadable PHY ID

  // 08_SOFTWARE (module = 0x08)
  SW_CONFIGURED_ERROR = 0x0800,                ///< ERROR [lifecycle]Configured error
  SW_DEVICE_CONNECT_ERROR = 0x0801,            ///< ERROR [lifecycle]Device connect error
  SW_RUNNING_ERROR = 0x0802,                   ///< ERROR [lifecycle]Running error
  SW_STOP_ERROR = 0x0803,                      ///< ERROR [lifecycle]Stop error
  SW_HAND_CONSTRUCTION_ERROR = 0x0811,         ///< ERROR [hand]Hand construction error
  SW_HAND_INITIALIZE_ERROR = 0x0812,           ///< ERROR [hand]Hand initialize error
  SW_TOUCH_CONSTRUCTION_ERROR = 0x0815,        ///< ERROR [touch]Touch construction error
  SW_TOUCH_INITIALIZE_ERROR = 0x0816,          ///< ERROR [touch]Touch initialize error
  SW_TOUCH_HOST_IP_INVALID = 0x0817,           ///< ERROR [touch]Touch host IP invalid
  SW_TOUCH_HOST_PORT_OCCUPIED = 0x0818,        ///< ERROR [touch]Touch host port occupied
  SW_TOUCH_HOST_LISTEN_FAULT = 0x0819,        ///< ERROR [touch]Touch host listen fault
  SW_CONTROL_MODE_NOT_SUPPORTED = 0x0821,      ///< ERROR [function]Control mode not supported
  SW_SEND_HEARTBEAT_PACKET_FAILED = 0x0822,    ///< ERROR [function]Send heartbeat packet failed
  SW_JOINT_RX_FPS_LOW = 0x0823,                ///< WARNING [function]Received joint state rate below 470 fps
  SW_HARDWARE_VERSION_MISMATCH = 0x0830,       ///< ERROR [function]Hardware version mismatch
  SW_FIRMWARE_VERSION_MISMATCH = 0x0831,     ///< WARNING [function]Firmware version mismatch
  SW_FIRMWARE_VERSION_CONFIG_NOT_FOUND = 0x0832,  ///< WARNING [function]Firmware version config file not found
};

/** Feature capability bitmask (uint8_t); each bit indicates an optional capability. */
static constexpr uint8_t FEATURE_FINGERTIP_TACTILE = (1u << 0);  ///< Bit 0: fingertip tactile

/**
 * @brief Device status structure, status source from heartbeat packet
 * @details Device status structure for temperature, battery, error code,
 *          error joint, and temperature levels.
 */
struct DeviceStatus {
  float temperature;
  uint8_t battery;
  uint16_t error_code;
  uint32_t error_joint;
  uint64_t temperature_levels;
};

/**
 * @brief Device information structure, info source from heartbeat packet
 * @details Device information structure for manufacturer, pn, sn, firmware version,
 *          paired sn, control mode, control source, hand side, device type, mac, ip,
 *          tcp port, udp port, status, and feature_config.
 */
struct DeviceInfo {
  std::string manufacturer;
  std::string pn;
  std::string sn;
  std::string firmware_version;
  std::string paired_sn;
  ControlMode control_mode = ControlMode::UNKNOWN;
  ControlSource control_source = ControlSource::IDLE;
  HandSide hand_side = HandSide::RIGHT;
  DeviceType device_type = DeviceType::UNKNOWN;
  std::string mac;
  std::string ip;
  uint16_t tcp_port;
  uint16_t udp_port;
  DeviceStatus status;

  /** Feature bitmap (protocol id 20, heartbeat V2); see FEATURE_* constants. */
  uint8_t feature_config = 0;

  /** Returns the raw feature bitmap from the last heartbeat. */
  uint8_t get_feature_config() const { return feature_config; }
  /** True if fingertip tactile is supported (FEATURE_FINGERTIP_TACTILE). */
  bool has_fingertip_tactile() const {
    return (feature_config & FEATURE_FINGERTIP_TACTILE) != 0;
  }

  std::string to_json_string() const;
};

/**
 * @brief Single motor lifetime entry.
 * @details UID all zeros means this slot is invalid.
 */
struct MotorLivetimeEntry {
  std::array<uint8_t, 12> uid{};
  uint64_t live_secs = 0;
  bool is_valid() const {
    for (auto b : uid) {
      if (b != 0) return true;
    }
    return live_secs > 0;
  }
};

/**
 * @brief Single fingertip channel lifetime entry.
 * @details right hand channels: 0-4, left hand channels: 5-9, invalid: -1.
 */
struct FingerLivetimeEntry {
  int8_t channel_id = -1;
  uint64_t live_secs = 0;
  bool is_valid() const { return channel_id >= 0; }
};

/**
 * @brief Hardware cumulative lifetime for motors + fingertips.
 */
struct HardWareLiveTimeRes {
  std::vector<MotorLivetimeEntry> motors;
  std::vector<FingerLivetimeEntry> fingers;

  std::vector<FingerLivetimeEntry> right_hand_fingers() const {
    std::vector<FingerLivetimeEntry> out;
    for (const auto& f : fingers) {
      if (f.channel_id >= 0 && f.channel_id <= 4) out.push_back(f);
    }
    return out;
  }

  std::vector<FingerLivetimeEntry> left_hand_fingers() const {
    std::vector<FingerLivetimeEntry> out;
    for (const auto& f : fingers) {
      if (f.channel_id >= 5 && f.channel_id <= 9) out.push_back(f);
    }
    return out;
  }
};

/**
 * @brief Motor firmware upgrade status returned by get_motor_update_process().
 * @details motor_id uses 0-21 for motors; 0xFF means invalid/unknown.
 */
struct MotorUpgradeStatus {
  int32_t uart = 0;
  uint8_t slaveID = 0;
  std::string targetVersion;
  bool isActive = false;
  int32_t progress = -1;  // -1 unknown/not started, 100 done, 101 failed.
  std::string errorMessage;
  uint8_t motor_id = 0xFF;

  std::string to_string() const {
    return "MotorUpgradeStatus(uart=" + std::to_string(uart) +
           ", slave_id=" + std::to_string(static_cast<int>(slaveID)) +
           ", motor_id=" + std::to_string(static_cast<int>(motor_id)) +
           ", target_version=" + targetVersion +
           ", is_active=" + (isActive ? "true" : "false") +
           ", progress=" + std::to_string(progress) +
           ", error_message=" + errorMessage + ")";
  }
};

/**
 * @brief Error structure, describe error with driver - firmware
 *         ptc communication error code and message
 * @details Error structure for error code enum and message
 */
struct Error {
  int code = 0;
  std::string message;

  Error(int code = 0, const std::string& msg = "")
      : code(code),
        message(code != 0
                    ? ("[" + std::to_string(code) + "] " +
                       (msg.empty() ? "Unknown error" : msg))
                    : msg) {}
  std::string to_string() const {
    return "Error " + std::to_string(code) + ": " + message;
  }

  operator bool() const {
      return code == 0;
  }
};

/** Single echo-paired RTT sample (mirrors hand_sdk State.h). */
struct LatencySample {
  uint8_t echo = 0;
  uint64_t rtt_us = 0;
  uint64_t one_way_us = 0;    // rtt_us / 2
  uint64_t send_time_us = 0;  // host send time
  uint64_t recv_time_us = 0;  // host recv time
};

/** Last completed 0–255 echo cycle latency stats (mirrors hand_sdk State.h). */
struct CommunicationLatency {
  bool valid = false;
  uint64_t mean_rtt_us = 0;
  uint64_t min_rtt_us = 0;
  uint64_t max_rtt_us = 0;
  uint32_t sample_count = 0;
  uint64_t mean_one_way_us = 0;  // mean_rtt_us / 2
};

enum class FrameTimeState : uint8_t {
  UNSUPPORTED = 0,
  INVALID = 1,
  ACQUIRING = 2,
  VALID = 3,
  STALE = 4,
};

/** Per-frame microsecond timestamps; acquisition values require VALID or STALE state. */
struct FrameTimeV1 {
  uint64_t host_recv_mono_us = 0;
  uint64_t host_recv_wall_us = 0;
  uint64_t acquire_host_mono_us = 0;
  uint64_t acquire_hand_wall_us = 0;
  uint8_t wall_generation = 0;
  FrameTimeState host_mono_state = FrameTimeState::UNSUPPORTED;
  FrameTimeState hand_wall_state = FrameTimeState::UNSUPPORTED;
  TimeAccuracyClass host_mono_accuracy = TimeAccuracyClass::INVALID;
  TimeAccuracyClass hand_wall_accuracy = TimeAccuracyClass::INVALID;
};

/**
 * @brief State structure, source from joint packet
 */
struct State {
  /** Best-effort Hand Unix microseconds; see time for validity and accuracy. */
  uint64_t timestamp = 0;
  uint16_t sequence = 0;
  /** Firmware echo byte for communication latency measurement. */
  uint8_t latency_echo = 0;
  /** Host receive time of this state packet (system_clock µs) */
  uint64_t host_recv_time_us = 0;
  FrameTimeV1 time;
  std::vector<float> angles;
  std::vector<float> velocities;
  std::vector<float> torques;

  State() = default;
  State(const uint64_t &timestamp, const uint16_t &sequence,
        const std::vector<float> &angles, const std::vector<float> &velocities,
        const std::vector<float> &torques, uint8_t latency_echo = 0,
        uint64_t host_recv_time_us = 0)
      : timestamp(timestamp),
        sequence(sequence),
        latency_echo(latency_echo),
        host_recv_time_us(host_recv_time_us),
        angles(angles),
        velocities(velocities),
        torques(torques) {}
};

namespace tactile {
/**
 * @brief tactile frame as flat buffers (no shared_ptr); full tactile Frame see def.h
 */
struct CompactFrame {
  CompactFrame() : frame_id(0), channel(-1), ts(0.0), rate(0.0),
                   raw_shape(std::vector<size_t>()),
                   deform_shape(std::vector<size_t>()),
                   deform3_shape(std::vector<size_t>()),
                   deform3_se_shape(std::vector<size_t>()),
                   f6_shape(std::vector<size_t>()),
                   contact_point_shape(std::vector<size_t>()),
                   dist_force_shape(std::vector<size_t>()) {}

  int frame_id;
  /** channel, see Touch constructor */
  int channel;
  /** time stamp */
  double ts;
  /** Callback arrival rate (Hz), counted before any delivery throttle. */
  double rate;
  Shape raw_shape, deform_shape, deform3_shape, deform3_se_shape, f6_shape,
      contact_point_shape, dist_force_shape;
  std::vector<uint8_t> raw_data;
  std::vector<uint8_t> deform_data;
  /** Host distributed-force model emits DEFORM3 (float HxWx3) instead of DEFORM. */
  std::vector<float> deform3_data;
  /** Board-side DEFORM3 arrives JPEG-encoded and decodes to uint8 HxWx3. Kept apart from
   *  deform_data so a 3-channel block is never mistaken for the single-channel DEFORM. */
  std::vector<uint8_t> deform3_u8_data;
  /** SE board-side deform: downsampled 60x60x3 uint8, key DEFORM3_SE. */
  std::vector<uint8_t> deform3_se_data;
  std::vector<float> f6_data;
  std::vector<float> contact_point_data;
  /** Distributed force field (typically 60x60x3); present when use_dist_force_model is on. */
  std::vector<float> dist_force_data;
  FrameTimeV1 time;
};

/**
 * @brief ESKIN frame as a flat buffer.
 * @details ESKIN channels are 10 (right hand) and 11 (left hand).
 * - values: ELECSKIN_FORCE (float, newtons). If the board prefixes 4 metadata
 *   floats (length == point_count + 4), they are stripped; a bare point_count
 *   payload is left unchanged (same rule as wave02-poc tactile examples).
 * - raw_values: ELECSKIN (uint8). tactile_sdk already strips ELECSKIN metadata
 *   on the wire; if a count+4 payload still appears, the same strip rule applies.
 */
struct EskinCompactFrame {
  EskinCompactFrame()
      : frame_id(0), channel(-1), ts(0.0), eskin_shape(std::vector<size_t>()),
        raw_shape(std::vector<size_t>()) {}

  int frame_id;
  int channel;
  double ts;
  Shape eskin_shape;
  std::vector<float> values;       ///< ELECSKIN_FORCE per point
  Shape raw_shape;
  std::vector<uint8_t> raw_values; ///< ELECSKIN per point (raw ADC)
  FrameTimeV1 time;
};
}  // namespace tactile

/**
 * @brief Configuration for SharpaWave construction and connect().
 * @details Used with `SharpaWave(sn, config)` or `SharpaWaveManager::connect(sn, config)`.
 *          If `tactile_config_file` is non-empty and tactile is not disabled, the path and JSON
 *          are validated during construction; invalid input throws std::invalid_argument.
 */
struct SharpaWaveConfig {
  bool disable_tactile = false;      ///< Disable tactile sensor initialization
  bool disable_sync_time = false;   ///< Disable time synchronization during start
  /// Optional tactile pipeline JSON path; empty uses built-in defaults at start().
  std::string tactile_config_file;
};

/**
 * Optional compact-callback delivery. Default (every frame, all buffers)
 * keeps customer data collection unchanged. Display paths such as Pilot may
 * opt in; this does not change tactile_sdk inference or fetch_tactile_frame.
 */
struct TactileCallbackDelivery {
  /** 0 = invoke on every frame. >0 caps Python/C++ compact callbacks per channel. */
  double max_deliver_hz = 0;
  /** Skip copying RAW. DIST_FORCE / DEFORM / F6 are still copied. */
  bool omit_raw = false;
};

/**
 * @brief SharpaWave class that combines SharpaHand and Touch functionality
 *
 * This class provides a unified interface for both hand control and tactile
 * sensing. It contains both SharpaHand and Touch as public members.
 */
class SharpaWave {
 public:
  SharpaWave(const std::string &sn);
  /// @param config If tactile is enabled and tactile_config_file is set, file and JSON are validated during construction; throws std::invalid_argument on failure.
  SharpaWave(const std::string &sn, const SharpaWaveConfig &config);
  ~SharpaWave();
   // ============================== lifecycle ==============================
  /// \name lifecycle
  /// @{
  /// Methods for managing the device lifecycle including startup, shutdown, and status checking.
  Error reboot();
  /// Run lifecycle operations on a control thread, outside SDK callbacks.
  bool start();
  bool is_tactile_ready() const;
  bool is_hand_ready() const;
  /// Returns false from a callback thread or if producers could not be stopped.
  bool stop();
  /// Callback-thread requests are ignored; failed shutdown keeps the object alive.
  void destroy();
  /// @return true after destroy() has released the hand and impl; references are invalid until manager reconnects.
  bool is_destroyed() const;
  /**
   * @brief Try to fix tactile port conflict by switching to an alternate port from the pool.
   * @return true if tactile started successfully on an alternate port, false otherwise.
   */
  bool retry_tactile_alternate_port();
  /**
   * @brief Get list of alternate ports that will be tried by retry_tactile_alternate_port().
   * For display only; ports are not checked for availability.
   * @return Port numbers (excluding current port) in try order.
   */
  std::vector<int> get_tactile_alternate_ports() const;
  /**
   * @brief Probe host bind and return first available port from pool (excluding current and exclude list).
   * @param exclude Port numbers to skip when probing.
   * @return Port number if one is available, 0 otherwise.
   */
  int get_next_available_tactile_port(const std::vector<int>& exclude) const;
  /**
   * @brief Try to bind tactile to the given port only. Does not retry other ports.
   * @param port Port to bind to.
   * @return true if bind and start succeeded, false otherwise.
   */
  bool bind_tactile_port(int port);
  /**
   * Heartbeat-advertised host listen ports (joint/debug/tactile).
   * Joint/debug sockets are rebound when these change; tactile follows align_tactile_stream.
   */
  std::string get_stream_listen_ports_json() const;
  /**
   * Rebind the tactile receiver to host_ip:port when it differs, then set the
   * board stream_port and imu_port (and dest_ip) to that same target.
   */
  Error align_tactile_stream(const std::string& host_ip, int port);
  /// @}
  // ============================== Hardware/Firmware ==============================
  /// \name Hardware/Firmware
  /// @{
  /// Methods for accessing device information, updating firmware, and managing hardware settings.
  /**
   * @brief structure device info source from heartbeat packet
   * @return DeviceInfo device info
   */
  DeviceInfo get_device_info() const;

  /**
   * @brief Query hardware variant from firmware GET_HAND_VARIANT.
   * @details Returns "W01", "W01-SE", "W02", "W02-T", "W02-DT", or
   *          "Unknown". The BSP migration path retains its own legacy W01
   *          port fallback when old firmware cannot answer this query.
   */
  std::string get_hand_variant() const;

  /** ESKIN layout tag derived from GET_HAND_VARIANT; empty for non-W02 hands. */
  std::string get_tactile_wave_tag() const;

   /**
   * @brief Synchronize device time with the host clock (microsecond precision)
   * @details Prefer HTTPS time-sync v2 (RTT/2 compensation); fallback to v1 with
   *          ISO-8601 fractional seconds (e.g. "2024-01-01T12:00:00.123456Z").
   *          With wall-clock configuration support, each explicit call requests
   *          a fresh HTTPS sample. Repeated synchronization requires firmware support.
   * @return Error error code
   */
   Error sync_time();
  /**
   * @brief Query Hand wall-clock capabilities without changing configuration.
   * @return Error and a read-only capability snapshot. Unsupported firmware
   *         returns an error while legacy control and data APIs remain usable.
   */
  std::pair<Error, WallClockSyncCapabilities>
  get_wall_clock_sync_capabilities() const;
  std::pair<Error, WallClockSyncConfigSnapshot>
  get_wall_clock_sync_config() const;
  /**
   * @brief Query the current Hand wall-clock status.
   * @details The result describes the query instant and must not be applied
   *          retroactively to already-recorded frames.
   */
  std::pair<Error, WallClockSyncStatus> get_wall_clock_sync_status() const;
  /**
   * @brief Submit a global Hand wall-clock configuration.
   * @details Success means the request was accepted, not that the source is
   *          locked. Poll get_wall_clock_sync_status() until the returned
   *          revision is applied and state/accuracy are suitable.
   */
  std::pair<Error, WallClockSyncStatus> set_wall_clock_sync_config(
      const WallClockSyncConfigRequest &request);
  /**
   * @brief get device info in json string
   * @return std::string device info in json string
   */
  std::string get_device_info_json() const;
  /**
   * @brief set device IP address
   * @param ip_address device IP address
   * @details device will reboot after this function call,
   * and you should reconnect to the device after reboot,
   * @return Error error(code, message)
   */
  Error set_device_ip(const std::string& ip_address);

  /**
   * @brief Upload motor/strain firmware hex to the device motor-upgrade folder.
   * @details Accepted filenames include MotorDriver_x.x.x.hex and SG_4CH_x.x.x.hex.
   * @param hex_path Local .hex file path.
   * @param progress_callback Optional upload progress callback (0-100).
   * @return Error error(code, message)
   */
  Error upload_motor_firmware(
      const std::string& hex_path,
      std::function<void(int)> progress_callback = nullptr);

  /**
   * @brief Upload one V2 A/B motor OTA artifact to the device staging directory.
   * @details Only MotorDriver_x.y.z.bin and MotorDriver_x.y.z.elf are accepted.
   * Uploading only stages the artifact; it does not start OTA or command a
   * motor. Upload the matching BIN and ELF before start_motor_update().
   * @param artifact_path Local .bin or .elf artifact path.
   * @param progress_callback Optional upload progress callback (0-100).
   * @return Error error(code, message)
   */
  Error upload_motor_ota_artifact(
      const std::string& artifact_path,
      std::function<void(int)> progress_callback = nullptr);

  /**
   * @brief Upgrade hand firmware from a local package (APP / BSP / Full).
   * @details Content-first dispatch:
   * - W01SIG01 / W02SIG01 / W2TSIG01 → upgrade_app_from_file
   * - WV01FUL1 / W2SDFUL1 / W2TPFUL1 → BSP then APP across reconnect
   * - classic .img → BSP migration path; unknown .bin is rejected
   *
   * APP/Full require app_ota_capable and a matching product identity. W01
   * legacy firmware must first upgrade with the current classic BSP image. W02T
   * uses BSP/App ports 48371/48372; W02-DT is the same firmware line.
   */
  Error upgrade_firmware_from_file(
      const std::string& firmware_path,
      std::function<void(const std::string&, int)> progress_callback = nullptr);

  /**
   * @brief Reserved; platform-only archives are not a customer package type.
   */
  Error upgrade_platform_from_file(
      const std::string& package_path,
      std::function<void(int)> progress_callback = nullptr);

  /**
   * @brief Upgrade APP/MCU from a product-sealed package.
   * @details Checks app_ota_capable, product/filename hint, then uploads to the
   * APP OTA port and follows device plan progress IDs.
   */
  Error upgrade_app_from_file(
      const std::string& package_path,
      std::function<void(const std::string&, int)> progress_callback = nullptr);

  /**
   * @brief Upgrade Hub MCU firmware from a local binary file.
   * @details Customer-facing API over PM_CTL subcmd 0x0006. The SDK appends a
   * little-endian CRC32 to the firmware bytes, pages the payload (1024 B), and
   * sends each page to the device. Progress callback reports upload percent
   * (0-100).
   * @param firmware_path Local Hub MCU firmware path.
   * @param progress_callback Optional upload progress callback (0-100).
   * @return Error error(code, message)
   */
  Error upgrade_hub_mcu_from_file(
      const std::string& firmware_path,
      std::function<void(int)> progress_callback = nullptr);

  /**
   * @brief Query Hub MCU version string (PM_CTL subcmd 0x0007).
   */
  std::pair<Error, std::string> get_hub_mcu_version() const;

  /**
   * @brief Query BSP firmware version string (CMD 0x8094).
   * @details Reads /etc/sharpa/bsp_firmware_version.txt on the device rootfs.
   */
  std::pair<Error, std::string> get_bsp_firmware_ver() const;

  /**
   * @brief Query on-device long-task progress (CMD 0x001A).
   * @param task_id e.g. "bsp_ota", "bsp_ota_flash", "app_ota_capable",
   *        "app_ota_cursor", "app_ota_hub" / "app_ota_motor" / ...
   * @return progress -2 missing, -1 failed, 0..100 otherwise
   */
  std::pair<Error, int32_t> get_task_progress(const std::string& task_id) const;

  /** APP OTA apply plan JSON (CMD 0x001C). */
  std::pair<Error, std::string> get_app_ota_plan() const;

  /**
   * @brief Last APP OTA result (incl. Full MCU phase) summary JSON (CMD 0x001D, wave_last_app_ota_result/1).
   * @details ok=true / failed=[] ⇒ never upgraded or last apply fully soft-succeeded.
   *          ok=false / failed=["eskin_mcp",...] ⇒ retry same package for those comps.
   */
  std::pair<Error, std::string> get_last_app_ota_result() const;

  /**
   * @brief Factory write App OTA keys (CMD 0x0021) to board /userdata/cfg/.
   * @details W02/W02T require factory-provisioned keys. Clears sticky 0x0143
   * when both files exist. W01 can also receive keys from its BSP.
   */
  Error set_app_ota_keys(const std::string& pub_pem, const std::string& aes_key);

  /** Read local files then call set_app_ota_keys. */
  Error set_app_ota_keys_from_files(const std::string& pub_pem_path,
                                    const std::string& aes_key_path);

  std::pair<Error, std::vector<std::string>> get_all_motor_versions() const;
  std::pair<Error, std::vector<std::string>> get_all_strain_versions() const;
  std::pair<Error, std::string> get_current_motor_version(uint8_t motor_id) const;
  std::pair<Error, std::string> get_latest_motor_version() const;
  std::pair<Error, std::string> get_latest_strain_version() const;

  /**
   * @brief Start motor/strain upgrade for one device.
   * @details motor_id 0-21 are motors; 32-36 are strain channels supported by firmware.
   */
  Error start_motor_update(uint8_t motor_id, const std::string& version);

  /**
   * @brief Batch upgrade motors with potentially different target versions.
   * @details Only supports motor IDs 0-21. The result map is per-motor final verification.
   */
  std::pair<Error, std::map<uint8_t, bool>> batch_motor_update(
      const std::vector<std::pair<uint8_t, std::string>>& targets);

  std::pair<Error, MotorUpgradeStatus> get_motor_update_process(uint8_t motor_id) const;

  /// @}
  // ============================== Joint Control ==============================
  /// \name Joint Control
  /// @{
  /// Methods for controlling joint positions, velocities, and accessing joint state information.

  /**
   * @brief get joint state
   * @return State joint state
   */
  State get_states() const;
  /**
   * @brief set joint position
   * @details In MIT mode, update position while retaining a valid command's velocity,
   * feedforward torque and PD. With no valid command, use zero velocity/torque and
   * firmware-default PD. MIT ignores SDK interpolation; invalidated commands are not reused.
   *
   * @param angles_rad joint angles in rad
   * @param interpolate whether to use interpolation (default as direct mode)
   * @return Error error(code, message)
   */
  Error set_joint_position(const std::vector<float> &angles_rad, bool interpolate = false);
  /**
   * @brief Set joint positions in radians
   * @param angles_rad joint angles in radians
   * @param interpolate whether to use interpolation (default as direct mode)
   * @return Error error(code, message)
   */
  Error set_joint_position_rad(const std::vector<float> &angles_rad, bool interpolate = false);
  /**
   * @brief Set joint positions in degrees
   * @param angles_degree joint angles in degrees
   * @param interpolate whether to use interpolation (default as direct mode)
   * @return Error error(code, message)
   */
  Error set_joint_position_degree(const std::vector<float> &angles_degree, bool interpolate = false);
  /**
   * @brief MIT mode control: set position, velocity and feedforward torque together
   * @param angles_rad target joint angles (rad)
   * @param velocities target velocities (rad/s)
   * @param torques feedforward torques (Nm)
   * @param kp optional HAND V1 joint-side stiffness (Nm/rad), W02:21 / W01:22 slots
   * @param kd optional HAND V1 joint-side damping (Nm s/rad); provide both or neither
   * Omitted PD is sent as NaN; firmware picks the default bank per cycle (W01 and W02).
   * Explicit runtime PD is never persisted; SDK only forwards it. PD is computed on the main controller (W01 and W02).
   * @return Error error(code, message)
   */
  Error set_mit_control(const std::vector<float> &angles_rad,
                       const std::vector<float> &velocities,
                       const std::vector<float> &torques,
                       const std::vector<float> &kp = {},
                       const std::vector<float> &kd = {});
  /**
   * @brief convient interface source from get_states
   * @return std::pair<Error, std::vector<float>> error and joint position in rad
   */
  std::pair<Error, std::vector<float>> get_joint_position_rad() const;
  /**
   * @brief convient interface source from get_states
   * @return std::pair<Error, std::vector<float>> error and joint position in degree
   */
  std::pair<Error, std::vector<float>> get_joint_position_degree() const;
  /// @}
  // ============================== Common Motor Setting ==============================
  /// \name Common Motor Setting
  /// @{
  /// Methods for configuring motor enable state, control mode, and control source.
  /**
   * @brief set enable state
   * @param enable True == Running mode, False == Setting mode
   * @details new state may take about 70ms to take effect
   * @return Error error(code, message)
   */
  Error set_enable_state(bool enable);
  /**
   * @brief get enable state
   * @return std::pair<Error, bool> error and enable state
   */
  std::pair<Error, bool> get_enable_state() const;
  /**
   * @brief set MCU enable state
   * @param enable True to enable MCU, false to disable MCU
   * @details PM_CTL subcmd 0x0001; SDK sends value 1 for enable, 0 for disable.
   * @return Error error(code, message)
   */
  Error set_mcu_enable(bool enable);
  /**
   * @brief get MCU enable state
   * @details PM_CTL subcmd 0x0008; device returns 1 for enabled, 0 for disabled.
   * @return std::pair<Error, bool> error and MCU enable state
   */
  std::pair<Error, bool> get_mcu_enable() const;
  /**
   * @brief Clear hardware short-circuit latch 0x0242 and restore motor power
   * @details PM_CTL subcmd 0x0009. If power-on fails, returns IO error; latch is
   *          already cleared and the command can be retried.
   */
  Error clear_hw_short_protection_latch();
  /**
   * @brief set control mode
   * @param control_mode control mode
   * @details it will take care of enable state, and set enable state to True before return
   * @return Error error(code, message)
   */
  Error set_control_mode(const ControlMode &control_mode);
  /**
   * @brief get control mode
   * @details get cmd will not change enable state
   * @return std::pair<Error, ControlMode> error and control mode
   */
  std::pair<Error, ControlMode> get_control_mode() const;
  /**
   * @brief set control source
   * @param control_source control source
   * @details it will not change enable state;
   *          it will sync internal state record;
   *          any change of source should call this function first
   * @return Error error(code, message)
   */
  Error set_control_source(const ControlSource &control_source);
  /**
   * @brief get control source
   * @details it will not change enable state
   * @return std::pair<Error, ControlSource> error and control source
   */
  std::pair<Error, ControlSource> get_control_source() const;
  /// @}
  /// @}
  // ============================== Tactile ==============================
  /// \name Tactile
  /// @{
  /// Methods for accessing tactile sensor data, calibration, and configuration.
  /**
     * @brief check if device supports tactile feature
     * @details returns the tactile support status from hand_sdk layer
     * @return bool true if tactile is supported, false otherwise
     */
  bool has_tactile_support() const;
  /**
   * @brief Get the fingertip elastomer type for one channel.
   * @param channel Fingertip channel, right hand 0-4, left hand 5-9.
   * @return The detected type, or std::nullopt if tactile is unavailable,
   *         the channel is invalid or unconfigured, or its type is unresolved.
   * @note Query after start() returns. WAVE01_10, WAVE01_12 and WAVE01_13
   *       distinguish the wave-01 elastomer generations 1.0, 1.2 and 1.3.
   */
  std::optional<tactile::FingertipType> fingertip_type(int channel) const;
  /**
     * @brief tactile packet receiving status
     * @details include packet got, packet loss, frame got, frame loss, start timestamp
     * @return json string
     */
  std::string tactile_summary() const;
  /**
     * @brief fetch one tactile frame
     * @param channel channel to fetch, RIGHT channel(0,5) LEFT channel(5,10)
     * @param timeout maximum time to wait(in seconds)
     * @return a pointer of frame, or nullptr if timeout
     */
  tactile::Frame::Ptr fetch_tactile_frame(int channel, double timeout=-1);
  /**
     * @brief fetch one tactile frame
     * @param channel channel to fetch, RIGHT channel(0,5) LEFT channel(5,10)
     * @param timeout maximum time to wait(in seconds)
     * @return CompactFrame
     */
  tactile::CompactFrame fetch_tactile_frame_compact(int channel, double timeout=-1);
  /**
     * @brief set custom callback function, which will be called once a Frame is produced
     * @param callback callback function, which takes a pointer of Frame
     */
  void set_tactile_callback(std::function<void(tactile::Frame::Ptr)> callback);
  /**
   * @brief Compact-frame callback. Default delivery is every frame, all buffers
   *        (RAW / DEFORM / DIST_FORCE). Optional \p delivery is opt-in for
   *        display paths such as Pilot; customer data collection should omit it.
   */
  void set_tactile_callback_compact(
      std::function<void(const tactile::CompactFrame&)> callback,
      TactileCallbackDelivery delivery = {});
  /** Fetch a batched IMU frame; time describes its newest sample. */
  tactile::ImuFrame fetch_imu_frame(int channel, double timeout=-1);
  void set_imu_callback(
      std::function<void(const tactile::ImuFrame&)> callback);
  /**
   * @brief start ESKIN receiving manually.
   * @details ESKIN is not started by SharpaWave::start(). It binds a separate
   * tactile receiver to channel 10 (right hand) or 11 (left hand).
   * Only W02 FPGA devices are supported; other variants
   * return OPERATION_NOT_ALLOWED.
   */
  Error start_eskin();
  /**
   * @brief stop ESKIN receiving and clear the underlying receiver.
   */
  bool stop_eskin();
  /**
   * @brief check if the manual ESKIN receiver is running.
   */
  bool is_eskin_ready() const;
  /**
   * @brief fetch one ESKIN compact frame from current hand channel.
   * @param timeout maximum time to wait (seconds)
   * @return compact frame; channel is -1 when no frame is available.
   * @note Only W02 FPGA devices; others return an empty frame.
   */
  tactile::EskinCompactFrame fetch_eskin_frame(double timeout=-1);
  /**
   * @brief set custom ESKIN callback. Call before or after start_eskin().
   * @note Only W02 FPGA devices; others ignore the registration.
   */
  void set_eskin_callback_compact(
      std::function<void(const tactile::EskinCompactFrame&)> callback);
  /**
   * @brief map ESKIN data index to physical coordinate.
   * @details Index range is [0, 280] on W02 FPGA (WAVE02_POC). Requires a W02
   *          hand; returns nullopt otherwise.
   */
  std::optional<tactile::EskinCoordinate> eskin_map_coordinate(int index) const;
  /**
   * @brief reset zero state of all tactile sensors(tare sensors)
   * @param num_frames number of frames used to reset zero state in an attempt
   * @param max_retry max retry times of reseting zero state
   * @return if successfully
   */
  bool calib_tactile(int num_frames=20, int max_retry=10);
  /**
   * @brief calibrate electronic skin (eskin) zero offset on the tactile board.
   * @details Calls Touch::eskin_calib_zero(): requires board param
   *          eskin_offset_enable=="1", then sets eskin_offset="1".
   *          Independent of fingertip calib_tactile / update_ini_img.
   * @return true if every configured board accepted the offset write
   */
  bool calib_eskin();
  /**
   * @brief get 3D point location on finger surface, given image coordinates on deform image
   * @param channel channel of finger
   * @param row row index of pixel on deform image
   * @param col column index of pixel on deform image
   * @param tactile_pn optional product PN / override for deform wave type (e.g. offline when hand is absent).
   *        If set: "Wave02" selects WAVE02_POC, "Wave01-SE" / ".se" selects WAVE_SE,
   *        "Wave01-A4" selects WAVE_HA4, otherwise WAVE_HB1.
   *        If not set: uses board fingertip_type when available, else get_hand_variant / PN
   *        (W02 → WAVE02_POC, W01-SE → WAVE_SE, A4 → WAVE_HA4, else WAVE_HB1).
   *        No hand defaults to WAVE_HA4.
   *        SE deform images are 60x60; row/col are in that grid.
   * @return x y z nx ny nz(in finger coordinate system)
   *         nullopt if there is no corresponding 3D point or channel is invalid
   */
  std::optional<std::array<float, 6>> deform_map_uv(
      int channel, size_t row, size_t col,
      std::optional<std::string> tactile_pn = std::nullopt);
  /**
   * @brief map uint8 deform value into float32 value
   * @param value_ui8 deform value in uint8 format
   * @return deform value in float32 format (unit: mm)
   */
  float deform_map_value(uint8_t value_ui8);
  /**
   * @brief Map a three-channel uint8 DEFORM3C value to float values in mm.
   * @param value3_ui8 Three encoded channel values.
   * @return Three decoded deformation values (mm).
   */
  std::array<float, 3> deform3c_map_value(std::array<uint8_t, 3> value3_ui8);
  /// @}
  // ============================== Packet Info ==============================
  /// \name Packet Info
  /// @{
  /// Methods for accessing debug information, packet counters, and raw packet data.
  /**
   * @brief get fault code
   * @details vector indicate with which joint the fault code is associated
   *          some fault code will return empty vector because not associated with joint
   * @return std::map<FaultCode, std::vector<int>> fault code and joint list
   */
  std::map<FaultCode, std::vector<int>> get_fault_code() const;
  /**
   * @brief Clear sticky Ethernet link-down latch 0x0907
   * @details Does not clear live 0x0901 (current carrier down).
   */
  Error clear_network_link_down_latch();
  /// @}
  // ==================== Advanced Motor Control Setting ====================
  /// \name Advanced Motor Control Setting
  /// @{
  /// Advanced methods for fine-tuning motor parameters and general parameter management.
  /**
   * @brief enable collision_protection
   *
   * @param enable true: enable, false: disable
   * @return Error
   */
  Error enable_collision_protection(bool enable);

  /**
   * @brief check if collision protection enabled
   *
   * @return bool
   */
  bool is_collision_protection_enabled() const;

  /**
   * @brief Set current coefficient.
   * @details Forwarded to HandSDK. On SE hardware the value is clamped to
   *          current_coeff <= 0.6 before write. Normal / unknown hardware is
   *          not clamped here.
   */
  Error set_current_coeff(float coeff);
  std::pair<Error, float> get_current_coeff() const;
  /**
   * @brief Set joint speed coefficient.
   * @details Forwarded to HandSDK. On SE hardware the value is clamped to
   *          joint_speed_coeff <= 0.5 before write. Normal / unknown hardware
   *          is not clamped here.
   */
  Error set_speed_coeff(float coeff);
  std::pair<Error, float> get_speed_coeff() const;
  /**
   * @brief general parameter setting interface
   * @param json_str  json string like {"sn":"001", "current":0.2}
   * @details any invalid param key will result in set param operation failure
   *          available params see User Instruction Manual
   * @return Error error(code, message)
   */
  Error set_parameter(const std::string &json_str);
  /**
   * @brief general parameter reading interface
   * @param param_names list of parameter names to read
   * @details available params see User Instruction Manual
   *          get_debug_packet_json returns an encoded JSON string whose time
   *          object contains all FrameTimeV1 fields (enum values as integers).
   *          Acquisition times require VALID or STALE; legacy timestamp stays
   *          best-effort Hand Unix microseconds. Use time for validity and accuracy.
   * @return std::pair<Error, std::string> error and json string
   */

  std::pair<Error, std::string> get_parameter(
      const std::vector<std::string> &param_names) const;
  /// @}
  // 25051203 - apply to firmware version over 0.35.1
  /**
   * @brief Start zero calibration
   * @details start zero calibration task
   * @return Error error(code, message)
   */
  Error start_zero_calibration();
  /**
   * @brief Stop zero calibration
   * @details stop zero calibration task
   * @return Error error(code, message)
   */
  Error stop_zero_calibration();
  /**
   * @brief Read backlash.bin history from device (does not delete the file).
   * @return Error and raw file bytes (header + slots per device firmware).
   */
  std::pair<Error, std::vector<uint8_t>> read_backlash_history() const;
  std::pair<Error, uint16_t> json_store_stat(uint16_t file_code) const;
  std::tuple<Error, uint16_t, std::vector<std::string>> json_store_read(
      uint16_t file_code, uint16_t offset = 0, uint16_t count = 0) const;
  /**
   * @brief Query cumulative hardware lifetime (motors + fingertips).
   * @return std::pair<Error, HardWareLiveTimeRes>
   */
  std::pair<Error, HardWareLiveTimeRes> get_hardware_livetime() const;
  /**
   * @brief Get zero calibration progress
   * @details get zero calibration progress
   * @return std::pair<Error, uint8_t> error and progress (0-100)
   */
  std::pair<Error, uint8_t> get_zero_calibration_progress() const;
  /**
   * @brief Finalize firmware auto zero calibration after it reaches a terminal state.
   * @details Call once when get_zero_calibration_progress reports progress 100 or failure.
   *          Builds a human-readable summary (dof limit diff) and optionally commits backlash.
   *          Idempotent: repeated calls return the cached result for the current session.
   * @param auto_commit_backlash When true, writes backlash from current calibration params.
   * @return Error code 0 on calibration success (even if backlash commit fails); non-zero on
   *         calibration failure or if called before calibration finished.
   */
  Error finalize_zero_calibration(bool auto_commit_backlash = true);
  /// @}

 private:
  std::vector<FaultCode> get_sw_fault_code() const;
  std::pair<Error, std::string> get_recommended_sdk_version() const;

  struct Impl;
  std::unique_ptr<Impl> impl_;

  // SharpaWaveOta.cc is a separate TU; friend lets it reach Impl::hand_ without
  // pulling the full Impl definition into a shared header.
  struct OtaAccess;
  friend struct OtaAccess;
};

/**
 * @brief SharpaWaveManager class that manages SharpaWave devices
 *
 * This class provides management of devices that combine hand control and tactile
 * sensing capabilities. Implementation details are hidden using PIMPL pattern.
 */
class SharpaWaveManager {
 public:
  static SharpaWaveManager &get_instance();

  ~SharpaWaveManager();

  /**
   * @brief Connect to a device and return SharpaWave instance
   * @param device_sn Device serial number
   * @return Reference to SharpaWave instance
   */
  SharpaWave &connect(const std::string &device_sn, bool skip_tactile = false);

  /**
   * @brief Connect with full SharpaWaveConfig (e.g. tactile_config_file for factory builds)
   */
  SharpaWave &connect(const std::string &device_sn, const SharpaWaveConfig &config);

  /**
   * @brief Connect to a device by hand side and return SharpaWave instance
   * @param hand_side Left or right hand
   * @return Reference to SharpaWave instance
   */
  SharpaWave &connect(const HandSide &hand_side, bool skip_tactile = false);

  SharpaWave &connect(const HandSide &hand_side, const SharpaWaveConfig &config);

  /**
   * @brief Device-manager level JSON dispatch (heartbeat / UDP receiver).
   * @details JSON must contain "secret_function": "send_heartbeat_packet" with "ip","port",
   *          or "restart_heart_receiver_with_port" with "port".
   */
  Error set_parameter(const std::string &json_str);

  /**
   * @brief Check if a device is connected as SharpaWave
   * @param device_sn Device serial number
   * @return true if connected as SharpaWave
   */
  bool is_connected(const std::string &device_sn) const;

  /**
   * @brief Get available device serial numbers
   * @return device serial number vector of all received heartbeat packets
   */
  std::vector<std::string> get_all_device_sn() const;
  /**
   * @brief get all devices info
   * @return device info vector of all received heartbeat packets
   */
  std::vector<DeviceInfo> get_all_devices() const;

  /**
   * @brief disconnect a device
   * @details old reference will be invalid after disconnect
   * @param device_sn device serial number
   */
  void disconnect(const std::string &device_sn);
  /**
   * @brief disconnect all devices
   * @details all references will be invalid after disconnect
   */
  void disconnect_all();
 private:
  SharpaWaveManager();
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
}  // namespace sharpa
void setup_cpp_logging(const std::string& log_filepath, bool console_log=true);
#endif  // SHARPA_SDK_H
