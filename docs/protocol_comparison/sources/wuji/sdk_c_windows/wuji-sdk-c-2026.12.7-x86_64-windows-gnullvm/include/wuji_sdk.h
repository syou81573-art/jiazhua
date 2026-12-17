/*
 * Wuji SDK — C API
 *
 * THIS FILE IS AUTO-GENERATED. DO NOT EDIT.
 */

#ifndef WUJI_SDK_H
#define WUJI_SDK_H

#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#define WUJI_HAND_2_JOINT_COUNT 20
#define WUJI_JOINT_ONLINE(mask, i) (((mask) >> (i)) & 1u)

#if defined(__GNUC__) || defined(__clang__)
#define WUJI_DEPRECATED(note) __attribute__((deprecated(note)))
#elif defined(_MSC_VER)
#define WUJI_DEPRECATED(note) __declspec(deprecated(note))
#else
#define WUJI_DEPRECATED(note)
#endif

/* C++17 marks enumerators with [[deprecated]] (MSVC C++ included); GCC >= 6 and Clang use
 * the attribute in C and older C++. __declspec cannot mark an enumerator, so MSVC C gets none. */
#if defined(__cplusplus) && (__cplusplus >= 201703L || (defined(_MSVC_LANG) && _MSVC_LANG >= 201703L))
#define WUJI_DEPRECATED_ENUMERATOR(note) [[deprecated(note)]]
#elif defined(__clang__) || (defined(__GNUC__) && __GNUC__ >= 6)
#define WUJI_DEPRECATED_ENUMERATOR(note) __attribute__((deprecated(note)))
#else
#define WUJI_DEPRECATED_ENUMERATOR(note)
#endif


/**
 * Number of entries `wuji_hand_2_fingertip_online` writes into `out_online`.
 */
#define WUJI_HAND_2_FINGER_COUNT 5

/**
 * Use in `WujiConnectTarget.kind` to connect by serial number.
 * `value` must point to a NUL-terminated serial-number string.
 */
#define WUJI_CONNECT_TARGET_KIND_SN 0

/**
 * Use in `WujiConnectTarget.kind` to connect by network address.
 * `value` must point to a NUL-terminated address string.
 */
#define WUJI_CONNECT_TARGET_KIND_ADDR 1

/**
 * Use in `WujiConnectTarget.kind` to connect by handedness.
 * `value` must be NULL; `handedness` selects the side and `device_type`
 * optionally restricts the device type.
 */
#define WUJI_CONNECT_TARGET_KIND_HANDEDNESS 2

/**
 * Action space result for one EMF receiver pose.
 */
typedef enum WujiActionSpaceStatus {
  /**
   * No valid observation or geometric result for this finger.
   */
  WUJI_ACTION_SPACE_STATUS_NOT_EVALUATED = 0,
  /**
   * Inside the action space, or provisionally inside while switching hand models.
   */
  WUJI_ACTION_SPACE_STATUS_INSIDE = 1,
  /**
   * Outside the action space of the loaded hand model.
   */
  WUJI_ACTION_SPACE_STATUS_OUTSIDE = 2,
} WujiActionSpaceStatus;

/**
 * Named values for the uint8_t control-mode getters and setters.
 * Setters accept MIT_V2, Position, and the deprecated MIT.
 */
typedef enum WujiControlMode {
  WUJI_CONTROL_MODE_OFF = 0,
  /**
   * Deprecated MIT mode; use MIT_V2 for physical joint torque. Previous behavior is preserved.
   */
  WUJI_CONTROL_MODE_MIT WUJI_DEPRECATED_ENUMERATOR("MIT is deprecated; use MIT_V2 (WUJI_CONTROL_MODE_MIT_V2) with physical torque parameters. Legacy behavior is preserved.") = 1,
  WUJI_CONTROL_MODE_POSITION = 2,
  WUJI_CONTROL_MODE_MIT_V2 = 5,
} WujiControlMode;

/**
 * Device type, available during discovery and on connected devices.
 *
 * An unrecognized or future device type maps to `Unknown`.
 */
enum WujiDeviceType
#ifdef __cplusplus
  : uint8_t
#endif // __cplusplus
 {
  /**
   * Unknown, or not recognized by this SDK build.
   */
  WUJI_DEVICE_TYPE_UNKNOWN = 0,
  /**
   * Wuji Glove tactile glove.
   */
  WUJI_DEVICE_TYPE_WUJI_GLOVE = 1,
  /**
   * Wuji Hand 2 dexterous hand.
   */
  WUJI_DEVICE_TYPE_WUJI_HAND_2 = 2,
  /**
   * Wuji Hand (first generation).
   */
  WUJI_DEVICE_TYPE_WUJI_HAND = 3,
};
#ifndef __cplusplus
typedef uint8_t WujiDeviceType;
#endif // __cplusplus

/**
 * Feed-forward terms selected by `wuji_hand_2_set_constant`.
 */
enum WujiFeedForwardMode
#ifdef __cplusplus
  : uint32_t
#endif // __cplusplus
 {
  /**
   * Disable the constant and velocity-table feed-forward terms.
   */
  WUJI_FEED_FORWARD_MODE_OFF = 0,
  /**
   * Enable only the constant feed-forward term.
   */
  WUJI_FEED_FORWARD_MODE_CONSTANT = 1,
  /**
   * Enable only the velocity-table feed-forward term.
   */
  WUJI_FEED_FORWARD_MODE_VELOCITY_TABLE = 2,
  /**
   * Enable the constant and velocity-table feed-forward terms.
   */
  WUJI_FEED_FORWARD_MODE_CONSTANT_AND_VELOCITY_TABLE = 3,
};
#ifndef __cplusplus
typedef uint32_t WujiFeedForwardMode;
#endif // __cplusplus

/**
 * Fingertip sensor model: `Standard` is a normal fingertip sensor, `Thumb` a
 * 40-point thumb node.
 */
typedef enum WujiFingertipSensorModel {
  WUJI_FINGERTIP_SENSOR_MODEL_STANDARD = 0,
  WUJI_FINGERTIP_SENSOR_MODEL_THUMB = 1,
} WujiFingertipSensorModel;

/**
 * Fingertip sensor runtime state: `Calibrating` while a runtime calibration is
 * in progress, `Ready` once complete.
 */
typedef enum WujiFingertipSensorState {
  WUJI_FINGERTIP_SENSOR_STATE_READY = 0,
  WUJI_FINGERTIP_SENSOR_STATE_CALIBRATING = 1,
} WujiFingertipSensorState;

enum WujiFrameKind
#ifdef __cplusplus
  : uint8_t
#endif // __cplusplus
 {
  WUJI_FRAME_KIND_OK = 0,
  WUJI_FRAME_KIND_LAG = 1,
  WUJI_FRAME_KIND_END = 2,
  WUJI_FRAME_KIND_ERROR = 3,
};
#ifndef __cplusplus
typedef uint8_t WujiFrameKind;
#endif // __cplusplus

enum WujiGloveCalibrationState
#ifdef __cplusplus
  : uint8_t
#endif // __cplusplus
 {
  WUJI_GLOVE_CALIBRATION_STATE_UNKNOWN = 0,
  WUJI_GLOVE_CALIBRATION_STATE_WAITING_MOVEMENT = 1,
  WUJI_GLOVE_CALIBRATION_STATE_WAITING_STABLE = 2,
  WUJI_GLOVE_CALIBRATION_STATE_COLLECTING = 3,
  WUJI_GLOVE_CALIBRATION_STATE_DONE = 4,
};
#ifndef __cplusplus
typedef uint8_t WujiGloveCalibrationState;
#endif // __cplusplus

/**
 * Which Wuji hand model the qpos targets. Mirrors the SDK `HandModel`.
 *
 * `wuji_retarget_session_create` takes the discriminant as `int32_t` and
 * validates it — an out-of-range value from C would be UB as a Rust enum.
 * The enum exists to provide the `WUJI_HAND_MODEL_*` constants
 * (force-included via cbindgen.toml).
 */
enum WujiHandModel
#ifdef __cplusplus
  : int32_t
#endif // __cplusplus
 {
  WUJI_HAND_MODEL_WUJI_HAND = 0,
  WUJI_HAND_MODEL_WUJI_HAND2 = 1,
};
#ifndef __cplusplus
typedef int32_t WujiHandModel;
#endif // __cplusplus

/**
 * Handedness used by Wuji device APIs.
 *
 * These values are independent of any wire or device-resource encoding.
 * `Unknown` is only produced by device-level getters (such as
 * `wuji_dev_handedness`) and `WujiDiscoveredDevice.handedness`; functions that take
 * a handedness argument reject it with `WUJI_STATUS_ERR_INVALID_ARG`.
 */
typedef enum WujiHandedness {
  WUJI_HANDEDNESS_LEFT = 0,
  WUJI_HANDEDNESS_RIGHT = 1,
  WUJI_HANDEDNESS_UNKNOWN = 2,
} WujiHandedness;

/**
 * Which URDF the offline pipeline solved with.
 */
typedef enum WujiOfflineUrdfSource {
  WUJI_OFFLINE_URDF_SOURCE_OVERRIDE = 0,
  WUJI_OFFLINE_URDF_SOURCE_CALIBRATION_FILE = 1,
  WUJI_OFFLINE_URDF_SOURCE_BUILTIN_DEFAULT = 2,
} WujiOfflineUrdfSource;

/**
 * Supported recording compression modes.
 */
typedef enum WujiRecordingCompression {
  WUJI_RECORDING_COMPRESSION_LZ4 = 0,
  WUJI_RECORDING_COMPRESSION_ZSTD = 1,
  WUJI_RECORDING_COMPRESSION_NONE = 2,
} WujiRecordingCompression;

typedef enum WujiRecordingState {
  WUJI_RECORDING_STATE_RECORDING = 0,
  WUJI_RECORDING_STATE_PAUSED = 1,
} WujiRecordingState;

enum WujiResourceScope
#ifdef __cplusplus
  : uint8_t
#endif // __cplusplus
 {
  WUJI_RESOURCE_SCOPE_DEVICE = 0,
  WUJI_RESOURCE_SCOPE_GLOBAL = 1,
};
#ifndef __cplusplus
typedef uint8_t WujiResourceScope;
#endif // __cplusplus

enum WujiStatus
#ifdef __cplusplus
  : int32_t
#endif // __cplusplus
 {
  WUJI_STATUS_OK = 0,
  WUJI_STATUS_ERR_INVALID_ARG = -1,
  WUJI_STATUS_ERR_NOT_INITIALIZED = -2,
  WUJI_STATUS_ERR_NOT_FOUND = -3,
  WUJI_STATUS_ERR_TIMEOUT = -4,
  WUJI_STATUS_ERR_PROTOCOL = -5,
  WUJI_STATUS_ERR_DISCONNECTED = -6,
  WUJI_STATUS_ERR_BUFFER_TOO_SMALL = -7,
  /**
   * Operation not supported by this build, platform, or device.
   */
  WUJI_STATUS_ERR_UNSUPPORTED = -8,
  WUJI_STATUS_ERR_CANCELLED = -9,
  /**
   * Input data is present but failed validation (e.g. a corrupt or malformed
   * user-data bundle: bad zip, unparseable/wrong-`kind` manifest, sha256
   * mismatch, unsafe zip entry path, or size limit exceeded).
   */
  WUJI_STATUS_ERR_INVALID_DATA = -10,
  /**
   * An algorithm reported an error; call `wuji_last_error()` for details.
   */
  WUJI_STATUS_ERR_ALGORITHM = -11,
  /**
   * The target node is not on the bus, so the request was never sent.
   *
   * Distinct from `ERR_TIMEOUT`: the device decides this up front and does
   * not wait, so retrying will not help. Check that the node — for example
   * a fingertip tactile module — is connected and powered.
   */
  WUJI_STATUS_ERR_NODE_OFFLINE = -12,
  /**
   * Recording file creation, write, flush, or finalization failed.
   */
  WUJI_STATUS_ERR_IO = -13,
  /**
   * Another session is already active on the device.
   *
   * Wait for that session to disconnect, or for the device heartbeat timeout
   * to release it, then retry the connection.
   */
  WUJI_STATUS_ERR_SESSION_EXISTS = -14,
  /**
   * The connect target matches more than one device.
   *
   * `wuji_last_error()` lists the candidate serial numbers. Narrow the target,
   * for example by device type, or connect by serial number.
   */
  WUJI_STATUS_ERR_AMBIGUOUS_TARGET = -15,
  /**
   * The requested resource is occupied by another operation.
   */
  WUJI_STATUS_ERR_BUSY = -16,
  /**
   * Device storage read, write, or persistence failed.
   */
  WUJI_STATUS_ERR_STORAGE = -17,
  WUJI_STATUS_ERR_INTERNAL = -99,
};
#ifndef __cplusplus
typedef int32_t WujiStatus;
#endif // __cplusplus

/**
 * One-shot calibration state.
 */
typedef enum WujiTactileCalibrationState {
  WUJI_TACTILE_CALIBRATION_STATE_COLLECT = 0,
  WUJI_TACTILE_CALIBRATION_STATE_POSE_OK = 1,
  WUJI_TACTILE_CALIBRATION_STATE_CHECK = 2,
  WUJI_TACTILE_CALIBRATION_STATE_TRAIN = 3,
  WUJI_TACTILE_CALIBRATION_STATE_INSTALL = 4,
  WUJI_TACTILE_CALIBRATION_STATE_VERIFY = 5,
  WUJI_TACTILE_CALIBRATION_STATE_DONE = 6,
  WUJI_TACTILE_CALIBRATION_STATE_UNKNOWN = 255,
} WujiTactileCalibrationState;

/**
 * Feedback callback action.
 */
typedef enum WujiTactileCallbackAction {
  WUJI_TACTILE_CALLBACK_ACTION_CONTINUE = 0,
  WUJI_TACTILE_CALLBACK_ACTION_ABORT = 1,
} WujiTactileCallbackAction;

/**
 * Prompt request kind.
 */
typedef enum WujiTactilePromptKind {
  WUJI_TACTILE_PROMPT_KIND_POSE_READY = 0,
  WUJI_TACTILE_PROMPT_KIND_POSE_REVIEW = 1,
  WUJI_TACTILE_PROMPT_KIND_UNKNOWN = 255,
} WujiTactilePromptKind;

/**
 * Response from the C prompt callback.
 */
typedef enum WujiTactilePromptResponse {
  WUJI_TACTILE_PROMPT_RESPONSE_PROCEED = 0,
  WUJI_TACTILE_PROMPT_RESPONSE_RETRY = 1,
  WUJI_TACTILE_PROMPT_RESPONSE_ABORT = 2,
} WujiTactilePromptResponse;

enum WujiTransportType
#ifdef __cplusplus
  : uint8_t
#endif // __cplusplus
 {
  WUJI_TRANSPORT_TYPE_UDP = 0,
  WUJI_TRANSPORT_TYPE_USB = 1,
  WUJI_TRANSPORT_TYPE_ZENOH = 2,
};
#ifndef __cplusplus
typedef uint8_t WujiTransportType;
#endif // __cplusplus

typedef struct WujiRetargetSession WujiRetargetSession;

typedef struct WujiDevice WujiDevice;

typedef struct WujiGloveCalibrationSession WujiGloveCalibrationSession;

typedef struct WujiGloveOfflinePipeline WujiGloveOfflinePipeline;

typedef struct WujiHandJointCommandPublisher WujiHandJointCommandPublisher;

typedef struct WujiJointCommandPublisher WujiJointCommandPublisher;

typedef struct WujiPub WujiPub;

typedef struct WujiRealtimeController WujiRealtimeController;

typedef struct WujiRecordingHandle WujiRecordingHandle;

typedef struct WujiRecordingSubscription WujiRecordingSubscription;

typedef struct WujiSub WujiSub;

typedef struct WujiTopicRecorder WujiTopicRecorder;

/**
 * Common frame header for timestamped data
 */
typedef struct WujiFrameHeader {
  uint32_t seq;
  uint64_t timestamp_us;
  /**
   * NUL-terminated UTF-8 string. At most 31 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 31 bytes.
   */
  char frame_id[32];
} WujiFrameHeader;

/**
 * One fault code of a diagnostics frame. code is the native fault code; full_code is the code as written in the log files (product line, component and native code, such as 01-11-1081); name is the catalog name, Unknown for a code this SDK version does not know. On a component, active is true while the code is active and false when it was active within the second and has cleared. In before_power_off the codes are those of the previous power-on, not of now, and active is always false. display_level is how the code is shown, one of red, yellow or green; a code this SDK version does not know is red.
 */
typedef struct WujiDiagnosticsCode {
  uint16_t code;
  /**
   * NUL-terminated UTF-8 string. At most 15 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 15 bytes.
   */
  char full_code[16];
  /**
   * NUL-terminated UTF-8 string. At most 47 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 47 bytes.
   */
  char name[48];
  bool active;
  /**
   * NUL-terminated UTF-8 string. At most 7 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 7 bytes.
   */
  char display_level[8];
  /**
   * Reserved for future fields, always zero.
   */
  uint64_t reserved;
} WujiDiagnosticsCode;

/**
 * One measured value of a component of a diagnostics frame. name is the name of the value, such as mcu_temperature, and unit its unit, such as degC, V, A, %, s, ms or count. statistic is how the value was taken, one of now, last, last_1s, last_1s_max, last_1s_min, last_1s_rms or last_power_on. valid is false when there is no data for the value; value is then NaN and must not be used.
 */
typedef struct WujiDiagnosticsValue {
  /**
   * NUL-terminated UTF-8 string. At most 31 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 31 bytes.
   */
  char name[32];
  /**
   * NUL-terminated UTF-8 string. At most 7 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 7 bytes.
   */
  char unit[8];
  /**
   * NUL-terminated UTF-8 string. At most 15 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 15 bytes.
   */
  char statistic[16];
  bool valid;
  double value;
  /**
   * Reserved for future fields, always zero.
   */
  uint64_t reserved;
} WujiDiagnosticsValue;

/**
 * Diagnostics for one component. Both products use ID 0 for the whole device (device) and 99 for the host connection (host_link). On Wuji Hand 2, joint IDs (joint) follow bus * 5 + node. Buses 0 through 4 run from thumb to little finger, and nodes 1 through 4 identify the joints on each bus. IDs 31 through 35 identify the finger buses (finger_bus). On Wuji Glove, ID 1 identifies the tactile array (tactile), 2 the SPI flash (flash), and 10 the EMF DAC (emf_dac). IDs 11 through 13 identify EMF transmitters (emf_transmitter), 20 through 24 EMF receivers (emf_receiver), and 30 through 35 IMUs (imu). State describes whether the component answers (online, confirming, offline, not_installed, or unknown). Level is ok, warn, stale, or error. Message describes the problem and action suggests what to do. Both are empty when nothing is wrong. Codes lists the fault codes observed during the second, highest code first. Values lists the measurements. In C, an empty list has a NULL pointer and a length of 0. When sample_valid is true, sample_timestamp_us gives the sample time in microseconds on the device clock. When no single sample time is available, sample_valid is false and sample_timestamp_us is 0.
 */
typedef struct WujiDiagnosticsEntry {
  uint8_t id;
  /**
   * NUL-terminated UTF-8 string. At most 31 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 31 bytes.
   */
  char name[32];
  /**
   * NUL-terminated UTF-8 string. At most 15 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 15 bytes.
   */
  char kind[16];
  /**
   * NUL-terminated UTF-8 string. At most 15 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 15 bytes.
   */
  char state[16];
  /**
   * NUL-terminated UTF-8 string. At most 7 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 7 bytes.
   */
  char level[8];
  /**
   * NUL-terminated UTF-8 string. At most 127 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 127 bytes.
   */
  char message[128];
  /**
   * NUL-terminated UTF-8 string. At most 255 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 255 bytes.
   */
  char action[256];
  struct WujiDiagnosticsCode *codes;
  size_t codes_len;
  struct WujiDiagnosticsValue *values;
  size_t values_len;
  bool sample_valid;
  uint64_t sample_timestamp_us;
  /**
   * Reserved for future fields, always zero.
   */
  uint64_t reserved;
} WujiDiagnosticsEntry;

/**
 * Whole-device diagnostics, one frame per second, with the state, level, fault codes and values of every component. A new subscriber is not handed an earlier frame and waits for the next one, about a second. header.seq grows by one per frame of a connection, header.timestamp_us is the host clock when the frame was built and header.frame_id is empty. level is the highest level of every component, one of ok, warn, stale or error. components has one entry per component. before_power_off lists the fault codes that were still active when the previous power-on ended, with active false on every entry. In C, components and before_power_off are NULL with a length of 0 when the list is empty.
 */
typedef struct WujiDiagnosticsFrame {
  struct WujiFrameHeader header;
  /**
   * NUL-terminated UTF-8 string. At most 31 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 31 bytes.
   */
  char serial_number[32];
  /**
   * NUL-terminated UTF-8 string. At most 7 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 7 bytes.
   */
  char level[8];
  struct WujiDiagnosticsEntry *components;
  size_t components_len;
  struct WujiDiagnosticsCode *before_power_off;
  size_t before_power_off_len;
} WujiDiagnosticsFrame;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiDiagnosticsFrame`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiDiagnosticsFrameSubCallback)(WujiFrameKind kind,
                                                const struct WujiDiagnosticsFrame *frame,
                                                void *user_data);

/**
 * Quaternion (f32 precision). Used by `WujiPose` and `WujiFrameTransform`.
 */
typedef struct WujiQuaternionF32 {
  float x;
  float y;
  float z;
  float w;
} WujiQuaternionF32;

/**
 * Position and orientation in 3D space
 */
typedef struct WujiPose {
  float position[3];
  struct WujiQuaternionF32 orientation;
} WujiPose;

/**
 * EMF-derived pose with confidence score
 */
typedef struct WujiEmfPose {
  struct WujiPose pose;
  float confidence;
} WujiEmfPose;

/**
 * Array of EMF poses
 */
typedef struct WujiEmfPoseArray {
  struct WujiFrameHeader header;
  struct WujiEmfPose *poses;
  size_t poses_len;
} WujiEmfPoseArray;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiEmfPoseArray`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiEmfPoseArraySubCallback)(WujiFrameKind kind,
                                            const struct WujiEmfPoseArray *frame,
                                            void *user_data);

/**
 * EMF poses and one ActionSpaceStatus per pose, in pose order. The first frame waits for the initial hand model load to finish. During a model reload, poses provisionally report inside. An unavailable observation reports not_evaluated. If the model fails to load, action_space is null.
 */
typedef struct WujiEmfPoseArrayV2 {
  struct WujiFrameHeader header;
  struct WujiEmfPose *poses;
  size_t poses_len;
  /**
   * NULL when unavailable. Otherwise points to action_space_len named results owned by the frame.
   * Copy the results during the callback to retain them afterwards.
   */
  const enum WujiActionSpaceStatus *action_space;
  size_t action_space_len;
} WujiEmfPoseArrayV2;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiEmfPoseArrayV2`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiEmfPoseArrayV2SubCallback)(WujiFrameKind kind,
                                              const struct WujiEmfPoseArrayV2 *frame,
                                              void *user_data);

/**
 * Fingertip pose with confidence
 */
typedef struct WujiFingertipPose {
  struct WujiPose pose;
  float confidence;
} WujiFingertipPose;

/**
 * Array of fingertip poses
 */
typedef struct WujiFingertipPoses {
  struct WujiFrameHeader header;
  struct WujiFingertipPose *poses;
  size_t poses_len;
} WujiFingertipPoses;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiFingertipPoses`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiFingertipPosesSubCallback)(WujiFrameKind kind,
                                              const struct WujiFingertipPoses *frame,
                                              void *user_data);

/**
 * Fingertip poses with one IK position residual per pose. ik_residual[i] is the residual for poses[i], in meters.
 */
typedef struct WujiFingertipPosesV2 {
  struct WujiFrameHeader header;
  struct WujiFingertipPose *poses;
  size_t poses_len;
  double *ik_residual;
  size_t ik_residual_len;
} WujiFingertipPosesV2;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiFingertipPosesV2`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiFingertipPosesV2SubCallback)(WujiFrameKind kind,
                                                const struct WujiFingertipPosesV2 *frame,
                                                void *user_data);

/**
 * Fingertip sensor data stream (pure value payload, interpreted per info.format)
 */
typedef struct WujiFingertipSensorData {
  struct WujiFrameHeader header;
  uint32_t info_digest;
  uint8_t *data;
  size_t data_len;
} WujiFingertipSensorData;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiFingertipSensorData`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiFingertipSensorDataSubCallback)(WujiFrameKind kind,
                                                   const struct WujiFingertipSensorData *frame,
                                                   void *user_data);

/**
 * A single coordinate frame transform
 */
typedef struct WujiFrameTransform {
  uint64_t timestamp_us;
  /**
   * NUL-terminated UTF-8 string. At most 31 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 31 bytes.
   */
  char parent_frame_id[32];
  /**
   * NUL-terminated UTF-8 string. At most 31 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 31 bytes.
   */
  char child_frame_id[32];
  float translation[3];
  struct WujiQuaternionF32 rotation;
} WujiFrameTransform;

/**
 * Collection of coordinate frame transforms
 */
typedef struct WujiFrameTransforms {
  struct WujiFrameTransform *transforms;
  size_t transforms_len;
} WujiFrameTransforms;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiFrameTransforms`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiFrameTransformsSubCallback)(WujiFrameKind kind,
                                               const struct WujiFrameTransforms *frame,
                                               void *user_data);

/**
 * Joint angles for a single finger
 */
typedef struct WujiFingerJointAngles {
  double angles[5];
  double confidence;
} WujiFingerJointAngles;

/**
 * Joint angles for all fingers
 */
typedef struct WujiHandJointAngles {
  struct WujiFrameHeader header;
  struct WujiFingerJointAngles *fingers;
  size_t fingers_len;
} WujiHandJointAngles;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiHandJointAngles`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiHandJointAnglesSubCallback)(WujiFrameKind kind,
                                               const struct WujiHandJointAngles *frame,
                                               void *user_data);

/**
 * ROS sensor_msgs/JointState-style joint state; position always present, velocity / effort optional (length 0 = channel not provided). Joint order is finger-major ({left,right}_finger{1..5}_joint{1..4}).
 */
typedef struct WujiHandJointStates {
  struct WujiFrameHeader header;
  double *position;
  size_t position_len;
  double *velocity;
  size_t velocity_len;
  double *effort;
  size_t effort_len;
} WujiHandJointStates;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiHandJointStates`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiHandJointStatesSubCallback)(WujiFrameKind kind,
                                               const struct WujiHandJointStates *frame,
                                               void *user_data);

/**
 * A single skeleton joint with pose and confidence
 */
typedef struct WujiSkeletonJoint {
  /**
   * NUL-terminated UTF-8 string. At most 31 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 31 bytes.
   */
  char name[32];
  struct WujiPose pose;
  float confidence;
} WujiSkeletonJoint;

/**
 * Hand skeleton with MediaPipe landmark joints
 */
typedef struct WujiHandSkeleton {
  struct WujiFrameHeader header;
  struct WujiSkeletonJoint *joints;
  size_t joints_len;
} WujiHandSkeleton;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiHandSkeleton`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiHandSkeletonSubCallback)(WujiFrameKind kind,
                                            const struct WujiHandSkeleton *frame,
                                            void *user_data);

/**
 * Quaternion (f64 precision). Used by `WujiImuData`.
 */
typedef struct WujiQuaternionF64 {
  double x;
  double y;
  double z;
  double w;
} WujiQuaternionF64;

/**
 * 3D vector with f64 components
 */
typedef struct WujiVector3F64 {
  double x;
  double y;
  double z;
} WujiVector3F64;

/**
 * IMU sensor data with orientation, angular velocity, and linear acceleration
 */
typedef struct WujiImuData {
  struct WujiFrameHeader header;
  struct WujiQuaternionF64 orientation;
  double orientation_covariance[9];
  struct WujiVector3F64 angular_velocity;
  double angular_velocity_covariance[9];
  struct WujiVector3F64 linear_acceleration;
  double linear_acceleration_covariance[9];
} WujiImuData;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiImuData`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiImuDataSubCallback)(WujiFrameKind kind,
                                       const struct WujiImuData *frame,
                                       void *user_data);

/**
 * Single joint diagnostics (status word / current / bus voltage / temperature / error code / bus comm quality). Current is in A; MIT, MIT_V2 and Position modes may report different values for the same load. `nid` is the firmware stream node id (`bus * 5 + node`, node 1..=4 = joints, node 5 = tactile slot, so joint nids are 1-4, 6-9, 11-14, 16-19, 21-24); convert it to the flat 0..=19 joint index with nid_to_joint_index (Python `WujiHand2.nid_to_joint_index`, C `wuji_hand_2_nid_to_joint_index`). error_code_current is this joint's active device fault code (u16, 0 = no active error); pass it to describe_error for name/severity/cause/resolution.
 */
typedef struct WujiJointDiagnosticsEntry {
  uint8_t nid;
  uint32_t status_word;
  float current;
  float vbus_v_fb;
  float mcu_temp_c_fb;
  uint16_t error_code_current;
  uint8_t comm_response_rate_pct;
  uint32_t comm_timeout_total;
} WujiJointDiagnosticsEntry;

/**
 * Frame-level communication summary — SDK-local E2E stream/RPC stats + firmware comm_diag snapshot digest.
 */
typedef struct WujiHand2CommSummary {
  uint16_t age_ms;
  uint8_t tactile_online_mask;
  uint32_t e2e_received;
  uint32_t e2e_lost;
  uint16_t e2e_reordered;
  uint16_t e2e_duplicates;
  uint16_t e2e_window_loss_x100;
  uint32_t rpc_total;
  uint16_t rpc_retries;
  uint16_t rpc_timeouts;
  uint16_t comm_get_failures;
  uint8_t tactile_response_rate_pct[5];
  uint32_t tactile_timeout_total[5];
  uint32_t sdk_dropped;
} WujiHand2CommSummary;

/**
 * Whole-hand joint diagnostics frame; variable-length, online joints only (look up by `nid`). Carries a frame-level communication summary.
 */
typedef struct WujiJointDiagnosticsFrame {
  struct WujiFrameHeader header;
  uint8_t num_joints;
  struct WujiJointDiagnosticsEntry *joints;
  size_t joints_len;
  struct WujiHand2CommSummary comm;
} WujiJointDiagnosticsFrame;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiJointDiagnosticsFrame`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiJointDiagnosticsFrameSubCallback)(WujiFrameKind kind,
                                                     const struct WujiJointDiagnosticsFrame *frame,
                                                     void *user_data);

/**
 * Single joint state (position rad / velocity rad/s / effort N·m in MIT_V2 and Position, A in MIT). `nid` is the firmware stream node id (`bus * 5 + node`, node 1..=4 = joints, node 5 = tactile slot, so joint nids are 1-4, 6-9, 11-14, 16-19, 21-24); convert it to the flat 0..=19 joint index with nid_to_joint_index (Python `WujiHand2.nid_to_joint_index`, C `wuji_hand_2_nid_to_joint_index`).
 */
typedef struct WujiJointStateEntry {
  uint8_t nid;
  float position;
  float velocity;
  float effort;
} WujiJointStateEntry;

/**
 * Whole-hand joint state frame (position/velocity/effort per joint); variable-length, online joints only (look up by `nid`).
 */
typedef struct WujiJointStateFrame {
  struct WujiFrameHeader header;
  uint8_t num_joints;
  struct WujiJointStateEntry *joints;
  size_t joints_len;
} WujiJointStateFrame;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiJointStateFrame`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiJointStateFrameSubCallback)(WujiFrameKind kind,
                                               const struct WujiJointStateFrame *frame,
                                               void *user_data);

/**
 * Description of a single field in a point cloud
 */
typedef struct WujiPointField {
  /**
   * NUL-terminated UTF-8 string. At most 31 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 31 bytes.
   */
  char name[32];
  uint32_t offset;
  uint8_t type_;
} WujiPointField;

/**
 * Point cloud data
 */
typedef struct WujiPointCloud {
  struct WujiFrameHeader header;
  /**
   * NUL-terminated UTF-8 string. At most 63 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 63 bytes.
   */
  char frame_id[64];
  uint32_t point_stride;
  struct WujiPointField *fields;
  size_t fields_len;
  uint8_t *data;
  size_t data_len;
} WujiPointCloud;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiPointCloud`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiPointCloudSubCallback)(WujiFrameKind kind,
                                          const struct WujiPointCloud *frame,
                                          void *user_data);

/**
 * Synthesized joint angles for a single finger from EMF-IMU fusion; state tells where they come from (0 = measured from EMF, 1 = estimated from the IMU while EMF is not trusted, 2 = invalid (EMF is not trusted and no IMU estimate is available; angles are the same as hand_joint_angles)). confidence is the EMF confidence, same as in hand_joint_angles; when state is 1 it does not describe the estimated angles, so use state to decide whether to use them.
 */
typedef struct WujiSynthesizedFingerJointAngles {
  double angles[5];
  double confidence;
  uint8_t state;
} WujiSynthesizedFingerJointAngles;

/**
 * Synthesized EMF-IMU joint angles for all fingers (same layout as HandJointAngles plus a per-finger source state)
 */
typedef struct WujiSynthesizedHandJointAngles {
  struct WujiFrameHeader header;
  struct WujiSynthesizedFingerJointAngles *fingers;
  size_t fingers_len;
} WujiSynthesizedHandJointAngles;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiSynthesizedHandJointAngles`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiSynthesizedHandJointAnglesSubCallback)(WujiFrameKind kind,
                                                          const struct WujiSynthesizedHandJointAngles *frame,
                                                          void *user_data);

/**
 * NC baseline binary contact detection output (24x31 row-major; 1.0=contact, 0.0=no contact, -1.0=invalid/masked taxel)
 */
typedef struct WujiTactileBinary {
  struct WujiFrameHeader header;
  float *data;
  size_t data_len;
} WujiTactileBinary;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiTactileBinary`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiTactileBinarySubCallback)(WujiFrameKind kind,
                                             const struct WujiTactileBinary *frame,
                                             void *user_data);

/**
 * Processed tactile sensor frame
 */
typedef struct WujiTactileFrame {
  struct WujiFrameHeader header;
  float *data;
  size_t data_len;
} WujiTactileFrame;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiTactileFrame`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiTactileFrameSubCallback)(WujiFrameKind kind,
                                            const struct WujiTactileFrame *frame,
                                            void *user_data);

/**
 * Single tactile pressure frame (24x32 f32, flat ~3 KB)
 */
typedef struct WujiTactileGloveFrame {
  uint8_t handedness;
  uint32_t sequence;
  uint32_t timestamp_ms;
  float *pressure;
  size_t pressure_len;
} WujiTactileGloveFrame;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiTactileGloveFrame`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiTactileGloveFrameSubCallback)(WujiFrameKind kind,
                                                 const struct WujiTactileGloveFrame *frame,
                                                 void *user_data);

/**
 * Health/availability of the paired tactile glove sub-module
 */
typedef struct WujiTactileGloveStatus {
  uint8_t state;
  uint32_t last_frame_age_ms;
} WujiTactileGloveStatus;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiTactileGloveStatus`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiTactileGloveStatusSubCallback)(WujiFrameKind kind,
                                                  const struct WujiTactileGloveStatus *frame,
                                                  void *user_data);

/**
 * NC baseline continuous contact signal (24x31 row-major signed residual actual-μ-bias; -1.0=invalid/masked taxel)
 */
typedef struct WujiTactileResidual {
  struct WujiFrameHeader header;
  float *data;
  size_t data_len;
} WujiTactileResidual;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiTactileResidual`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiTactileResidualSubCallback)(WujiFrameKind kind,
                                               const struct WujiTactileResidual *frame,
                                               void *user_data);

/**
 * Tactile data grouped by finger zones
 */
typedef struct WujiTactileZones {
  struct WujiFrameHeader header;
  float *palm;
  size_t palm_len;
  float *thumb;
  size_t thumb_len;
  float *index;
  size_t index_len;
  float *middle;
  size_t middle_len;
  float *ring;
  size_t ring_len;
  float *pinky;
  size_t pinky_len;
} WujiTactileZones;

/**
 * Typed callback for the generated typed-subscribe wrappers that yield `WujiTactileZones`.
 *
 * `frame` is non-NULL only when `kind == WUJI_FRAME_KIND_OK`; it points to a
 * stack-allocated struct valid only for the duration of this call (the wrapper
 * frees its heap fields immediately after this fn returns).
 */
typedef void (*WujiTactileZonesSubCallback)(WujiFrameKind kind,
                                            const struct WujiTactileZones *frame,
                                            void *user_data);

/**
 * Hardware version (Major.Minor.Patch). All-zero = unprovisioned at factory.
 */
typedef struct WujiHwVersion {
  uint8_t major;
  uint8_t minor;
  uint8_t patch;
} WujiHwVersion;

/**
 * Tactile glove diagnostics snapshot
 */
typedef struct WujiTactileGloveDiagnostics {
  uint32_t uptime_ms;
  uint64_t frame_count;
  uint32_t crc_err_count;
  uint32_t dropout_count;
  uint32_t usb_reset_count;
} WujiTactileGloveDiagnostics;

/**
 * Tactile glove identity (TBIM SN, hw/fw revs)
 */
typedef struct WujiTactileGloveDeviceInfo {
  /**
   * NUL-terminated UTF-8 string. At most 31 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 31 bytes.
   */
  char serial[32];
  uint8_t hw_revision[4];
  uint8_t fw_version[4];
} WujiTactileGloveDeviceInfo;

/**
 * Per transfer-type stats
 */
typedef struct WujiTransferStats {
  uint32_t tx_total;
  uint32_t timeout_total;
  uint16_t tx_per_sec;
  uint8_t timeout_rate_pct;
} WujiTransferStats;

/**
 * Per-node diagnostics
 */
typedef struct WujiNodeDiagnostics {
  uint8_t node_type;
  uint8_t online;
  uint32_t ms_since_last_response;
  uint32_t request_total;
  uint32_t response_ok_total;
  uint32_t timeout_total;
  uint8_t response_rate_pct;
  uint16_t request_per_sec;
} WujiNodeDiagnostics;

/**
 * Per-finger L2/L3/per-node diagnostics
 */
typedef struct WujiFingerCommunicationDiagnostics {
  uint32_t tx_frame_total;
  uint32_t rx_frame_total;
  uint32_t tx_byte_total;
  uint32_t rx_byte_total;
  uint32_t crc_error_total;
  uint32_t frame_format_error_total;
  uint32_t uart_hw_error_total;
  uint16_t tx_frame_per_sec;
  uint16_t rx_frame_per_sec;
  uint32_t tx_kbps;
  uint32_t rx_kbps;
  uint16_t error_per_sec;
  struct WujiTransferStats transfer_stats[5];
  struct WujiNodeDiagnostics nodes[5];
} WujiFingerCommunicationDiagnostics;

/**
 * Whole-hand 1Hz aggregated diagnostics across 5 fingers
 */
typedef struct WujiHandCommunicationDiagnostics {
  struct WujiFingerCommunicationDiagnostics fingers[5];
} WujiHandCommunicationDiagnostics;

typedef struct WujiInitOptions {
  int32_t log_level;
} WujiInitOptions;

typedef struct WujiParam {
  const char *path;
  uint8_t readable;
  uint8_t writable;
} WujiParam;

typedef struct WujiTopic {
  const char *path;
  WujiResourceScope scope;
} WujiTopic;

/**
 * Structured description of one device fault code, mirroring the
 * SDK error catalogs exposed by Python's `describe_error` and
 * `WujiHand2.describe_error`.
 *
 * All string fields are NUL-terminated, fixed-size and UTF-8; SDK-facing catalog
 * text defaults to English. Buffers are sized to fit the current catalog with
 * headroom, and regression tests fail if a catalog entry no longer fits.
 */
typedef struct WujiErrorInfo {
  /**
   * The raw 16-bit fault code, as reported by the device.
   *
   * Firmware lays the hex digits out as `0xSCNN`: `S` encodes the severity,
   * `C` how the fault clears (auto / manual / needs a reset), and `NN` is a
   * two-digit index within that group. Each product has its own table, so
   * the same number can mean different faults on different products. Do not
   * decode the digits yourself — read
   * `severity` and `clear_policy` below, which carry the same information as
   * plain strings and stay correct if the layout ever changes. Treat the code
   * itself as an opaque identifier: log it, show it, quote it in a report.
   */
  uint16_t code;
  /**
   * Test-injection-only code (excluded from user-facing docs).
   */
  bool is_test;
  /**
   * Symbolic name, e.g. "Overcurrent".
   */
  char name[64];
  /**
   * Wuji Hand 2: "Info" | "Warning" | "DeferredStop" | "ImmediateStop" | "Fatal".
   * Wuji Glove: "Warning" | "Error".
   */
  char severity[24];
  /**
   * "AutoClear" | "ManualClear" | "NonClearable".
   */
  char clear_policy[24];
  /**
   * Short human-readable description.
   */
  char desc[160];
  /**
   * Likely cause.
   */
  char cause[320];
  /**
   * Suggested resolution.
   */
  char resolution[256];
} WujiErrorInfo;

/**
 * Result of a single time-sync round-trip. Plain data — no heap fields, so no
 * `*_free` is needed.
 */
typedef struct WujiTimeSyncResult {
  /**
   * Absolute clock offset in microseconds. `device_time = uptime_us + offset_us`.
   */
  int64_t offset_us;
  /**
   * Round-trip time in microseconds. Smaller is more precise.
   */
  int64_t round_trip_us;
  /**
   * UTC microseconds at the moment of measurement (NTP T4).
   */
  uint64_t synced_at_us;
} WujiTimeSyncResult;

typedef struct WujiGloveCalibrationOptions {
  bool skip_constraints;
  double timeout_s;
} WujiGloveCalibrationOptions;

typedef struct WujiGloveCalibrationMetric {
  bool has_label;
  char *label;
  bool has_finger;
  char *finger;
  bool has_finger_b;
  char *finger_b;
  bool has_value;
  double value;
  bool has_min;
  double min;
  bool has_max;
  double max;
  bool has_error;
  double error;
  bool has_unit;
  char *unit;
  bool has_hint;
  char *hint;
} WujiGloveCalibrationMetric;

typedef struct WujiGloveCalibrationFeedback {
  bool has_step_index;
  uint32_t step_index;
  bool has_step_total;
  uint32_t step_total;
  bool has_step_name;
  char *step_name;
  WujiGloveCalibrationState state;
  double progress;
  bool has_hold_elapsed;
  double hold_elapsed;
  bool has_hold_target;
  double hold_target;
  bool has_collect_elapsed;
  double collect_elapsed;
  bool has_collect_target;
  double collect_target;
  bool has_frames_collected;
  uint32_t frames_collected;
  bool has_variance_ok;
  bool variance_ok;
  bool has_constraints_ok;
  bool constraints_ok;
  bool has_variance;
  double variance;
  bool has_variance_target;
  double variance_target;
  struct WujiGloveCalibrationMetric *metrics;
  size_t metrics_len;
  char **hints;
  size_t hints_len;
} WujiGloveCalibrationFeedback;

/**
 * @brief WUJI GLOVE hand model calibration feedback callback.
 *
 * @note `feedback` is borrowed and valid only for the duration of the callback.
 * Copy any fields that must outlive the call.
 * @note The callback runs on the calibration worker thread. Do not call
 * `wuji_glove_calibration_wait`, `wuji_glove_calibration_try_finish`, or
 * `wuji_glove_calibration_session_free` for the same session from inside this
 * callback. `wuji_glove_calibration_cancel` is non-blocking and may be called
 * from the callback.
 */
typedef void (*WujiGloveCalibrationFeedbackCallback)(const struct WujiGloveCalibrationFeedback*,
                                                     void*);

typedef struct WujiFrameCount {
  char *pose_name;
  uint32_t frames;
} WujiFrameCount;

typedef struct WujiUserInfo {
  char *user_id;
  char *display_name;
  char *description;
  char *external_id;
  bool is_default;
  char *created_at;
  char *updated_at;
} WujiUserInfo;

typedef struct WujiGloveCalibrationResult {
  uint32_t poses_collected;
  struct WujiFrameCount *frames_per_pose;
  size_t frames_per_pose_len;
  enum WujiHandedness handedness;
  /**
   * SDK-allocated local filesystem path. Treat it as an opaque result value;
   * do not infer or depend on its parent-directory layout.
   */
  char *calibrated_urdf;
  struct WujiUserInfo sdk_user;
} WujiGloveCalibrationResult;

/**
 * Per-joint diagnostics snapshot (mirrors Python `WujiHandJointDiagnostics`).
 */
typedef struct WujiHandJointDiagnostics {
  /**
   * CAN bus voltage at this joint (volts).
   */
  float bus_voltage;
  /**
   * Joint controller temperature (°C).
   */
  float temperature;
  /**
   * Firmware error-code **bitfield** (one bit per fault condition). 0 = no fault.
   *
   * This is a first-generation-hand encoding of its own — unrelated to the
   * fault codes carried by `WujiJointDiagnosticsEntry::error_code_current`,
   * and not decodable by `wuji_hand_2_describe_error`.
   */
  uint32_t error_code;
} WujiHandJointDiagnostics;

/**
 * Semantic public fields decoded from a Hand 2 joint status word.
 */
typedef struct WujiJointStatus {
  uint8_t ext_state;
  bool enabled;
  bool position_limit_active;
  bool velocity_limit_active;
  bool current_limit_active;
} WujiJointStatus;

/**
 * A fingertip sensor's model and runtime state, filled by
 * `wuji_hand_2_get_fingertip_<finger>_status`.
 */
typedef struct WujiFingertipSensorStatus {
  enum WujiFingertipSensorModel model;
  enum WujiFingertipSensorState state;
} WujiFingertipSensorStatus;

/**
 * Fingertip sensor metadata (one per link; format JSON describes data payload layout)
 */
typedef struct WujiFingertipSensorInfo {
  struct WujiFrameHeader header;
  uint32_t digest;
  /**
   * NUL-terminated UTF-8 string. At most 31 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 31 bytes.
   */
  char model[32];
  uint16_t device_type;
  float rate_hz;
  /**
   * NUL-terminated UTF-8 string. At most 2047 content bytes; the last slot is always the NUL terminator. Truncated if the source exceeds 2047 bytes.
   */
  char format[2048];
} WujiFingertipSensorInfo;

/**
 * Result of a flash log export. `path` is SDK-allocated; release the whole
 * struct with `wuji_hand_2_flash_log_export_free`.
 */
typedef struct WujiFlashLogExport {
  /**
   * Absolute path of the written `.jsonl` file. NUL-terminated UTF-8.
   */
  char *path;
  /**
   * Number of decoded log frames. `0` means the ring was empty.
   */
  uint32_t frame_count;
} WujiFlashLogExport;

/**
 * Single joint command: joint position (rad), velocity (rad/s), and feed-forward effort (N·m in MIT_V2; firmware-internal units in MIT).
 */
typedef struct WujiJointCommand {
  float position;
  float velocity;
  float effort;
} WujiJointCommand;

/**
 * Low-pass filter config passed to `wuji_hand_realtime_controller_open`.
 */
typedef struct WujiLowPass {
  /**
   * Cutoff frequency in Hz.
   */
  double cutoff_hz;
} WujiLowPass;

typedef struct WujiConnectOptions {
  /**
   * Timeout in milliseconds (default 1000).
   */
  uint32_t timeout_ms;
  /**
   * Number of retries (default 3).
   */
  uint32_t retry_count;
  /**
   * Allow multiple SDK instances to connect to the same device (default true).
   */
  bool enable_bridge;
  /**
   * Background time-sync interval in milliseconds (default 30000). Used when
   * `auto_time_sync_interval_enabled` is true. Must be >= 100 when enabled.
   */
  uint64_t auto_time_sync_interval_ms;
  /**
   * Set false to disable the background task; equivalent to Python
   * `ConnectOptions.auto_time_sync_interval_ms=None`. The first sync inside
   * `connect()` still runs.
   */
  bool auto_time_sync_interval_enabled;
} WujiConnectOptions;

/**
 * @deprecated Use `WujiDiscoveredDevice` from `wuji_scan_devices`. Will be
 * removed together with `wuji_scan` in 2027.1.
 */
typedef struct WujiDiscovered {
  /**
   * NUL-terminated UTF-8 string. At most 63 content bytes; the last slot
   * is always the NUL terminator. Truncated if the source exceeds 63 bytes.
   */
  char serial_number[64];
  /**
   * Human-readable device type / model string: `"WujiGlove"`, `"WujiHand2"`,
   * `"WujiHand"`, or `"Unknown"`. NUL-terminated UTF-8; at most 31 content
   * bytes, the last slot is always the NUL terminator.
   */
  char model[32];
  /**
   * Device type — one of the `WujiDeviceType` values; compare against the
   * `WUJI_DEVICE_TYPE_*` constants. `WUJI_DEVICE_TYPE_UNKNOWN` if the type
   * was not reported at scan time.
   */
  WujiDeviceType device_id;
  WujiTransportType transport;
  /**
   * NUL-terminated UTF-8 string. At most 63 content bytes; the last slot
   * is always the NUL terminator. Truncated if the source exceeds 63 bytes.
   */
  char address[64];
} WujiDiscovered;

/**
 * One device returned by `wuji_scan_devices`.
 */
typedef struct WujiDiscoveredDevice {
  /**
   * NUL-terminated UTF-8 string. At most 63 content bytes; the last slot
   * is always the NUL terminator. Truncated if the source exceeds 63 bytes.
   */
  char serial_number[64];
  /**
   * Human-readable device type / model string: `"WujiGlove"`, `"WujiHand2"`,
   * `"WujiHand"`, or `"Unknown"`. NUL-terminated UTF-8; at most 31 content
   * bytes, the last slot is always the NUL terminator.
   */
  char model[32];
  /**
   * Device type — one of the `WujiDeviceType` values; compare against the
   * `WUJI_DEVICE_TYPE_*` constants. `WUJI_DEVICE_TYPE_UNKNOWN` if the type
   * was not reported at scan time.
   */
  WujiDeviceType device_id;
  WujiTransportType transport;
  /**
   * NUL-terminated UTF-8 string. At most 63 content bytes; the last slot
   * is always the NUL terminator. Truncated if the source exceeds 63 bytes.
   */
  char address[64];
  /**
   * Device handedness; the value is one of `WUJI_HANDEDNESS_*`
   * (`WUJI_HANDEDNESS_UNKNOWN` if it cannot be determined).
   */
  uint8_t handedness;
  /**
   * Firmware version reported at scan time, for example `"2.7.0"`.
   * Empty string if the device did not report it. NUL-terminated UTF-8;
   * at most 31 content bytes, the last slot is always the NUL terminator.
   */
  char firmware_version[32];
} WujiDiscoveredDevice;

typedef struct WujiConnectTarget {
  /**
   * Must be one of the `WUJI_CONNECT_TARGET_KIND_*` constants
   * (`_SN` = 0, `_ADDR` = 1, `_HANDEDNESS` = 2). Other values cause
   * `wuji_connect` to return `WUJI_STATUS_ERR_INVALID_ARG`.
   */
  uint8_t kind;
  /**
   * NUL-terminated serial number or address for `_SN` / `_ADDR`; must be
   * NULL for `_HANDEDNESS`.
   */
  const char *value;
  /**
   * `WUJI_HANDEDNESS_LEFT` or `WUJI_HANDEDNESS_RIGHT`. Only read when
   * `kind` is `_HANDEDNESS`.
   */
  uint8_t handedness;
  /**
   * Points to one `WUJI_DEVICE_TYPE_*` value; NULL means the device type is
   * not restricted. Only read when `kind` is `_HANDEDNESS`.
   */
  const uint8_t *device_type;
} WujiConnectTarget;

/**
 * Recording configuration. A zero chunk_size selects 4 MiB.
 */
typedef struct WujiRecordingOptions {
  /**
   * One of the WUJI_RECORDING_COMPRESSION_* constants.
   */
  int32_t compression;
  /**
   * Target uncompressed chunk size in bytes. Zero selects 4 MiB.
   */
  size_t chunk_size;
} WujiRecordingOptions;

typedef struct WujiRecordingQualitySummary {
  /**
   * Number of received messages included in quality statistics.
   */
  uint64_t total_frames;
  /**
   * Estimated missing messages based on expected message intervals.
   */
  uint64_t dropped_frames;
  /**
   * Mean per-channel ratio of estimated missing to received messages.
   */
  double frame_drop_rate;
  /**
   * Mean cross-channel synchronization offset in milliseconds.
   */
  double avg_sync_offset_ms;
  /**
   * Maximum cross-channel synchronization offset in milliseconds.
   */
  double max_sync_offset_ms;
  /**
   * Fraction of synchronization groups containing all expected channels, from 0 to 1.
   */
  double sync_rate;
  /**
   * Number of emitted quality alerts. SPC means statistical process control.
   */
  uint32_t spc_alert_count;
  /**
   * Elapsed recording duration in seconds, including pauses.
   */
  double duration_s;
} WujiRecordingQualitySummary;

/**
 * Persisted count for one channel. channel_name is owned by its summary.
 */
typedef struct WujiRecordingChannelSummary {
  /**
   * MCAP channel identifier.
   */
  uint16_t channel_id;
  /**
   * SDK-owned, NUL-terminated UTF-8 MCAP topic name.
   */
  char *channel_name;
  /**
   * Number of messages written to this channel, including zero.
   */
  uint64_t frame_count;
} WujiRecordingChannelSummary;

/**
 * Owned stop result. Initialize to zero before use. Release nested storage
 * with wuji_recording_summary_free before reusing the same output object.
 * duration_s includes pauses and excludes file finalization and flush.
 */
typedef struct WujiRecordingSummary {
  /**
   * Total number of messages written to the MCAP file.
   */
  uint64_t total_frames;
  /**
   * Final file size in bytes.
   */
  uint64_t file_size;
  /**
   * Elapsed duration in seconds, including pauses and excluding file finalization.
   */
  double duration_s;
  /**
   * Quality statistics for this recording.
   */
  struct WujiRecordingQualitySummary quality;
  /**
   * SDK-owned array of per-channel summaries. NULL when channels_len is zero.
   */
  struct WujiRecordingChannelSummary *channels;
  /**
   * Number of elements in channels.
   */
  size_t channels_len;
} WujiRecordingSummary;

typedef struct WujiRecordingStatus {
  /**
   * Current recording state.
   */
  enum WujiRecordingState state;
  /**
   * Number of messages written so far.
   */
  uint64_t frame_count;
  /**
   * Elapsed duration in seconds, including pauses.
   */
  double duration_s;
} WujiRecordingStatus;

/**
 * Dedicated SDK thread callback. payload and error_message are borrowed only
 * during the call. OK has a payload, LAG has lag_count (alerts only), ERROR
 * has error_message, END has neither. ERROR and END are terminal.
 * Session stop delivers END on success or ERROR on failure.
 * Callbacks can synchronously pause or resume other recording sessions.
 * Never pause/resume the same session from its callback. Do not synchronously
 * stop or free any recording session, or close any recording monitor, from a
 * recording callback. Signal an application thread instead.
 * Do not close a topic subscription from a recording callback if that
 * subscription's callback may stop or free this recording session.
 * Slow callbacks delay stop/free/close completion.
 */
typedef void (*WujiRecordingStatusCallback)(WujiFrameKind kind,
                                            const struct WujiRecordingStatus *payload,
                                            uint64_t lag_count,
                                            const char *error_message,
                                            void *user_data);

/**
 * Borrowed health details. has_* distinguishes absent values from zero.
 */
typedef struct WujiRecordingChannelHealth {
  /**
   * Borrowed NUL-terminated UTF-8 channel name, valid during the callback.
   */
  const char *channel_name;
  /**
   * MCAP channel identifier.
   */
  uint16_t channel_id;
  /**
   * Observed message output rate in hertz.
   */
  double actual_hz;
  /**
   * Estimated missing messages divided by received messages.
   */
  double drop_rate;
  /**
   * True when last_frame_age_ms is available.
   */
  bool has_last_frame_age_ms;
  /**
   * Time since the last message in milliseconds. Ignore when has_last_frame_age_ms is false.
   */
  uint64_t last_frame_age_ms;
  /**
   * Standard deviation of message intervals in microseconds.
   */
  double jitter_us;
  /**
   * True when the channel has received data within its configured timeout.
   */
  bool is_online;
  /**
   * True when last_downtime_ms is available.
   */
  bool has_last_downtime_ms;
  /**
   * Most recent completed downtime in milliseconds. Ignore when has_last_downtime_ms is false.
   */
  uint64_t last_downtime_ms;
} WujiRecordingChannelHealth;

typedef struct WujiRecordingMetrics {
  /**
   * Mean per-channel ratio of estimated missing to received messages.
   */
  double frame_drop_rate;
  /**
   * Maximum per-channel message interval jitter in microseconds.
   */
  double frame_jitter_us;
  /**
   * Cross-channel synchronization offset in milliseconds.
   */
  double sync_offset_ms;
  /**
   * Fraction of complete synchronization groups, from 0 to 1.
   */
  double sync_rate;
  /**
   * Measurement time in nanoseconds since the Unix epoch.
   */
  uint64_t timestamp_ns;
  /**
   * Borrowed array of channel health details, valid during the callback.
   */
  const struct WujiRecordingChannelHealth *channels;
  /**
   * Number of elements in channels.
   */
  size_t channels_len;
} WujiRecordingMetrics;

/**
 * Same threading and lifetime contract as WujiRecordingStatusCallback.
 */
typedef void (*WujiRecordingMetricsCallback)(WujiFrameKind kind,
                                             const struct WujiRecordingMetrics *payload,
                                             uint64_t lag_count,
                                             const char *error_message,
                                             void *user_data);

typedef struct WujiRecordingAlert {
  /**
   * Borrowed NUL-terminated UTF-8 metric name, valid during the callback.
   */
  const char *metric;
  /**
   * Observed value, in the units of metric.
   */
  double current_value;
  /**
   * Alert threshold, in the units of metric.
   */
  double threshold;
  /**
   * Borrowed NUL-terminated UTF-8 alert description, valid during the callback.
   */
  const char *message;
} WujiRecordingAlert;

/**
 * Same threading and lifetime contract as WujiRecordingStatusCallback.
 */
typedef void (*WujiRecordingAlertCallback)(WujiFrameKind kind,
                                           const struct WujiRecordingAlert *payload,
                                           uint64_t lag_count,
                                           const char *error_message,
                                           void *user_data);

/**
 * C-side callback signature.
 *
 * Lifetime contract:
 * - `data` is valid only for the duration of this call.
 * - `kind == WUJI_FRAME_KIND_END` or `WUJI_FRAME_KIND_ERROR` is terminal;
 *   no further callbacks will fire after one of these is delivered.
 * - `kind == WUJI_FRAME_KIND_LAG` carries `lag_count`; not terminal —
 *   the stream continues.
 * - `user_data` is the verbatim pointer passed to `wuji_sub_open*`.
 * - Passing a NULL `cb` to `wuji_sub_open*` returns
 *   `WUJI_STATUS_ERR_INVALID_ARG` without opening any subscription.
 *
 * Threading contract:
 * - Fires on a dedicated SDK worker thread — one per subscription, never the
 *   caller's thread.
 * - Calls for a single subscription are serialized and delivered in order (at
 *   most one in-flight); blocking here back-pressures that stream and may
 *   surface as `WUJI_FRAME_KIND_LAG`.
 * - Different subscriptions run on different threads and may fire
 *   concurrently — synchronize any state shared across their callbacks.
 * - Other (thread-safe) `wuji_*` calls are allowed from inside the callback,
 *   but never call `wuji_sub_close` on this same subscription from its own
 *   callback: the close path joins the worker thread and would self-deadlock.
 */
typedef void (*WujiSubCallback)(WujiFrameKind kind,
                                const uint8_t *data,
                                size_t len,
                                uint64_t timestamp_us,
                                uint64_t lag_count,
                                void *user_data);

/**
 * Options for blocking tactile calibration.
 */
typedef struct WujiTactileCalibrationOptions {
  /**
   * Recording duration per pose in seconds; must be > 0.
   */
  float seconds_per_pose;
  /**
   * Training epochs; must be >= 1.
   */
  uint32_t epochs;
  bool install;
  /**
   * If false, `sensitivity` is ignored.
   */
  bool has_sensitivity;
  double sensitivity;
  /**
   * Overall timeout in seconds; must be > 0.
   */
  double timeout_s;
} WujiTactileCalibrationOptions;

/**
 * Feedback emitted by blocking tactile calibration. Pointer fields are valid
 * only for the duration of the feedback callback.
 */
typedef struct WujiTactileCalibrationFeedback {
  enum WujiTactileCalibrationState state_kind;
  const char *state;
  uint32_t step_index;
  uint32_t step_total;
  const char *step_name;
  float collect_elapsed;
  float collect_target;
  uint32_t frames_collected;
  uint32_t epoch;
  uint32_t epoch_total;
  float best_val;
} WujiTactileCalibrationFeedback;

/**
 * Optional feedback callback. Return a `WujiTactileCallbackAction` value
 * (`0` continue, `1` abort) as `uint32_t`; any other value is treated as
 * abort. A fixed-width integer return keeps an out-of-range value from
 * becoming an invalid Rust enum discriminant.
 */
typedef uint32_t (*WujiTactileFeedbackCallback)(const struct WujiTactileCalibrationFeedback *event,
                                                void *user_data);

/**
 * Borrowed prompt request. Pointer fields are valid only for the duration of
 * the prompt callback.
 */
typedef struct WujiTactilePromptRequest {
  enum WujiTactilePromptKind kind;
  uint32_t step_index;
  uint32_t step_total;
  const char *step_name;
  float seconds_per_pose;
  uint32_t paired_frames;
  const char *const *warnings;
  size_t warnings_len;
} WujiTactilePromptRequest;

/**
 * Optional pose prompt callback for ready/review gates. Return a
 * `WujiTactilePromptResponse` value (`0` proceed, `1` retry, `2` abort) as
 * `uint32_t`; any other value is treated as abort.
 */
typedef uint32_t (*WujiTactilePosePromptCallback)(const struct WujiTactilePromptRequest *request,
                                                  void *user_data);

/**
 * Optional callbacks for blocking tactile calibration.
 */
typedef struct WujiTactileCalibrationCallbacks {
  WujiTactileFeedbackCallback on_feedback;
  void *feedback_userdata;
  WujiTactilePosePromptCallback on_pose_prompt;
  void *prompt_userdata;
} WujiTactileCalibrationCallbacks;

/**
 * Pose-name to frame-count pair in `WujiTactileCalibrationSummary`.
 */
typedef struct WujiTactilePoseFrames {
  char *pose;
  uint32_t frames;
} WujiTactilePoseFrames;

/**
 * Summary returned by tactile calibration. Nested arrays and strings are
 * SDK-allocated and released by `wuji_tactile_calibration_summary_free`.
 */
typedef struct WujiTactileCalibrationSummary {
  size_t poses_collected;
  struct WujiTactilePoseFrames *frames_per_pose;
  size_t frames_per_pose_len;
  uint32_t epochs;
  float best_val_loss;
  size_t alive_taxels;
  float dead_pct;
  bool installed;
  char *model_dir;
  bool has_verified_alive_taxels;
  size_t verified_alive_taxels;
} WujiTactileCalibrationSummary;

typedef struct WujiUserUpdate {
  const char *display_name;
  const char *description;
  const char *external_id;
  bool clear_description;
  bool clear_external_id;
} WujiUserUpdate;

#ifdef __cplusplus
extern "C" {
#endif // __cplusplus

/**
 * @brief Subscribe to the `diagnostics` stream (schema `WujiDiagnosticsFrame`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_diagnostics(struct WujiDevice *dev,
                                            WujiDiagnosticsFrameSubCallback cb,
                                            void *user_data,
                                            struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `diagnostics` stream (schema `WujiDiagnosticsFrame`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_hand_2_subscribe_diagnostics(struct WujiDevice *dev,
                                             WujiDiagnosticsFrameSubCallback cb,
                                             void *user_data,
                                             struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `emf_poses` stream (schema `WujiEmfPoseArray`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_emf_poses(struct WujiDevice *dev,
                                          WujiEmfPoseArraySubCallback cb,
                                          void *user_data,
                                          struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `emf_poses_v2` stream (schema `WujiEmfPoseArrayV2`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_emf_poses_v2(struct WujiDevice *dev,
                                             WujiEmfPoseArrayV2SubCallback cb,
                                             void *user_data,
                                             struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `synthesized_tip_poses` stream (schema `WujiFingertipPoses`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_synthesized_tip_poses(struct WujiDevice *dev,
                                                      WujiFingertipPosesSubCallback cb,
                                                      void *user_data,
                                                      struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `tip_poses` stream (schema `WujiFingertipPoses`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_tip_poses(struct WujiDevice *dev,
                                          WujiFingertipPosesSubCallback cb,
                                          void *user_data,
                                          struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `tip_poses_v2` stream (schema `WujiFingertipPosesV2`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_tip_poses_v2(struct WujiDevice *dev,
                                             WujiFingertipPosesV2SubCallback cb,
                                             void *user_data,
                                             struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `fingertip_index_data` stream (schema `WujiFingertipSensorData`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_hand_2_subscribe_fingertip_index_data(struct WujiDevice *dev,
                                                      WujiFingertipSensorDataSubCallback cb,
                                                      void *user_data,
                                                      struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `fingertip_middle_data` stream (schema `WujiFingertipSensorData`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_hand_2_subscribe_fingertip_middle_data(struct WujiDevice *dev,
                                                       WujiFingertipSensorDataSubCallback cb,
                                                       void *user_data,
                                                       struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `fingertip_pinky_data` stream (schema `WujiFingertipSensorData`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_hand_2_subscribe_fingertip_pinky_data(struct WujiDevice *dev,
                                                      WujiFingertipSensorDataSubCallback cb,
                                                      void *user_data,
                                                      struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `fingertip_ring_data` stream (schema `WujiFingertipSensorData`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_hand_2_subscribe_fingertip_ring_data(struct WujiDevice *dev,
                                                     WujiFingertipSensorDataSubCallback cb,
                                                     void *user_data,
                                                     struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `fingertip_thumb_data` stream (schema `WujiFingertipSensorData`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_hand_2_subscribe_fingertip_thumb_data(struct WujiDevice *dev,
                                                      WujiFingertipSensorDataSubCallback cb,
                                                      void *user_data,
                                                      struct WujiSub **out_sub);

/**
 * @brief Subscribe to the global `tf` stream (schema `WujiFrameTransforms`).
 *
 * Carries cross-device merged data, so no device handle is required.
 *
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_subscribe_tf(WujiFrameTransformsSubCallback cb,
                             void *user_data,
                             struct WujiSub **out_sub);

/**
 * @brief Subscribe to the global `tf_static` stream (schema `WujiFrameTransforms`).
 *
 * Carries cross-device merged data, so no device handle is required.
 *
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_subscribe_tf_static(WujiFrameTransformsSubCallback cb,
                                    void *user_data,
                                    struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `hand_joint_angles` stream (schema `WujiHandJointAngles`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_hand_joint_angles(struct WujiDevice *dev,
                                                  WujiHandJointAnglesSubCallback cb,
                                                  void *user_data,
                                                  struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `joint_states` stream (schema `WujiHandJointStates`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_hand_subscribe_joint_states(struct WujiDevice *dev,
                                            WujiHandJointStatesSubCallback cb,
                                            void *user_data,
                                            struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `hand_skeleton` stream (schema `WujiHandSkeleton`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_hand_skeleton(struct WujiDevice *dev,
                                              WujiHandSkeletonSubCallback cb,
                                              void *user_data,
                                              struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `synthesized_hand_skeleton` stream (schema `WujiHandSkeleton`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_synthesized_hand_skeleton(struct WujiDevice *dev,
                                                          WujiHandSkeletonSubCallback cb,
                                                          void *user_data,
                                                          struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `imu_data_index` stream (schema `WujiImuData`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_imu_data_index(struct WujiDevice *dev,
                                               WujiImuDataSubCallback cb,
                                               void *user_data,
                                               struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `imu_data_middle` stream (schema `WujiImuData`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_imu_data_middle(struct WujiDevice *dev,
                                                WujiImuDataSubCallback cb,
                                                void *user_data,
                                                struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `imu_data_palm` stream (schema `WujiImuData`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_imu_data_palm(struct WujiDevice *dev,
                                              WujiImuDataSubCallback cb,
                                              void *user_data,
                                              struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `imu_data_pinky` stream (schema `WujiImuData`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_imu_data_pinky(struct WujiDevice *dev,
                                               WujiImuDataSubCallback cb,
                                               void *user_data,
                                               struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `imu_data_ring` stream (schema `WujiImuData`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_imu_data_ring(struct WujiDevice *dev,
                                              WujiImuDataSubCallback cb,
                                              void *user_data,
                                              struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `imu_data_thumb` stream (schema `WujiImuData`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_imu_data_thumb(struct WujiDevice *dev,
                                               WujiImuDataSubCallback cb,
                                               void *user_data,
                                               struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `imu_index` stream (schema `WujiImuData`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_imu_index(struct WujiDevice *dev,
                                          WujiImuDataSubCallback cb,
                                          void *user_data,
                                          struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `imu_middle` stream (schema `WujiImuData`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_imu_middle(struct WujiDevice *dev,
                                           WujiImuDataSubCallback cb,
                                           void *user_data,
                                           struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `imu_palm` stream (schema `WujiImuData`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_imu_palm(struct WujiDevice *dev,
                                         WujiImuDataSubCallback cb,
                                         void *user_data,
                                         struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `imu_pinky` stream (schema `WujiImuData`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_imu_pinky(struct WujiDevice *dev,
                                          WujiImuDataSubCallback cb,
                                          void *user_data,
                                          struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `imu_ring` stream (schema `WujiImuData`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_imu_ring(struct WujiDevice *dev,
                                         WujiImuDataSubCallback cb,
                                         void *user_data,
                                         struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `imu_thumb` stream (schema `WujiImuData`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_imu_thumb(struct WujiDevice *dev,
                                          WujiImuDataSubCallback cb,
                                          void *user_data,
                                          struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `imu` stream (schema `WujiImuData`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_hand_2_subscribe_imu(struct WujiDevice *dev,
                                     WujiImuDataSubCallback cb,
                                     void *user_data,
                                     struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `joint_diagnostics` stream (schema `WujiJointDiagnosticsFrame`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_hand_2_subscribe_joint_diagnostics(struct WujiDevice *dev,
                                                   WujiJointDiagnosticsFrameSubCallback cb,
                                                   void *user_data,
                                                   struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `joint_states` stream (schema `WujiJointStateFrame`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_hand_2_subscribe_joint_states(struct WujiDevice *dev,
                                              WujiJointStateFrameSubCallback cb,
                                              void *user_data,
                                              struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `tactile_point_cloud` stream (schema `WujiPointCloud`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_tactile_point_cloud(struct WujiDevice *dev,
                                                    WujiPointCloudSubCallback cb,
                                                    void *user_data,
                                                    struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `synthesized_hand_joint_angles` stream (schema `WujiSynthesizedHandJointAngles`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_synthesized_hand_joint_angles(struct WujiDevice *dev,
                                                              WujiSynthesizedHandJointAnglesSubCallback cb,
                                                              void *user_data,
                                                              struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `tactile_binary` stream (schema `WujiTactileBinary`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_tactile_binary(struct WujiDevice *dev,
                                               WujiTactileBinarySubCallback cb,
                                               void *user_data,
                                               struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `tactile` stream (schema `WujiTactileFrame`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_tactile(struct WujiDevice *dev,
                                        WujiTactileFrameSubCallback cb,
                                        void *user_data,
                                        struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `tactile_pressure_frame` stream (schema `WujiTactileGloveFrame`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_hand_subscribe_tactile_pressure_frame(struct WujiDevice *dev,
                                                      WujiTactileGloveFrameSubCallback cb,
                                                      void *user_data,
                                                      struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `tactile_status` stream (schema `WujiTactileGloveStatus`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_hand_subscribe_tactile_status(struct WujiDevice *dev,
                                              WujiTactileGloveStatusSubCallback cb,
                                              void *user_data,
                                              struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `tactile_residual` stream (schema `WujiTactileResidual`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_tactile_residual(struct WujiDevice *dev,
                                                 WujiTactileResidualSubCallback cb,
                                                 void *user_data,
                                                 struct WujiSub **out_sub);

/**
 * @brief Subscribe to the `tactile_zones` stream (schema `WujiTactileZones`).
 *
 * @param dev Valid device handle returned by `wuji_connect`.
 * @param cb Non-NULL typed callback invoked by the subscription worker.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status on invalid input / subscription failure.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_glove_subscribe_tactile_zones(struct WujiDevice *dev,
                                              WujiTactileZonesSubCallback cb,
                                              void *user_data,
                                              struct WujiSub **out_sub);

/**
 * @brief Free heap allocations owned by a `WujiHwVersion` and zero out its pointers.
 *
 * @param frame May be NULL, or must point to a `WujiHwVersion` produced by the matching decoder.
 * @note This function is idempotent and NULL-safe.
 */
void wuji_hw_version_free(struct WujiHwVersion *_frame);

/**
 * @brief Free heap allocations owned by a `WujiTactileGloveDiagnostics` and zero out its pointers.
 *
 * @param frame May be NULL, or must point to a `WujiTactileGloveDiagnostics` produced by the matching decoder.
 * @note This function is idempotent and NULL-safe.
 */
void wuji_tactile_glove_diagnostics_free(struct WujiTactileGloveDiagnostics *_frame);

/**
 * @brief Free heap allocations owned by a `WujiTactileGloveDeviceInfo` and zero out its pointers.
 *
 * @param frame May be NULL, or must point to a `WujiTactileGloveDeviceInfo` produced by the matching decoder.
 * @note This function is idempotent and NULL-safe.
 */
void wuji_tactile_glove_device_info_free(struct WujiTactileGloveDeviceInfo *_frame);

/**
 * @brief Free heap allocations owned by a `WujiHandCommunicationDiagnostics` and zero out its pointers.
 *
 * @param frame May be NULL, or must point to a `WujiHandCommunicationDiagnostics` produced by the matching decoder.
 * @note This function is idempotent and NULL-safe.
 */
void wuji_hand_communication_diagnostics_free(struct WujiHandCommunicationDiagnostics *frame);

/**
 * @brief Typed GET for `"serial_number"`.
 * @note Buffer-fill: writes a NUL-terminated string. Returns ErrBufferTooSmall (and sets *needed to the required size incl. NUL, if non-NULL) when buf is NULL or too small; never truncates. Two-call: pass buf=NULL,buf_len=0 to query *needed.
 */
WujiStatus wuji_glove_get_sn(struct WujiDevice *dev,
                             char *buf,
                             size_t buf_len,
                             size_t *needed);

/**
 * @brief Typed GET for `"firmware_version"`.
 * @note Buffer-fill: writes a NUL-terminated string. Returns ErrBufferTooSmall (and sets *needed to the required size incl. NUL, if non-NULL) when buf is NULL or too small; never truncates. Two-call: pass buf=NULL,buf_len=0 to query *needed.
 *
 * @deprecated wuji_glove_get_version is deprecated and will be removed in 2027.1; use wuji_glove_get_firmware_version
 */
WUJI_DEPRECATED("wuji_glove_get_version is deprecated and will be removed in 2027.1; use wuji_glove_get_firmware_version")
WujiStatus wuji_glove_get_version(struct WujiDevice *dev,
                                  char *buf,
                                  size_t buf_len,
                                  size_t *needed);

/**
 * @brief Typed GET for `"firmware_version"`.
 * @note Buffer-fill: writes a NUL-terminated string. Returns ErrBufferTooSmall (and sets *needed to the required size incl. NUL, if non-NULL) when buf is NULL or too small; never truncates. Two-call: pass buf=NULL,buf_len=0 to query *needed.
 */
WujiStatus wuji_glove_get_firmware_version(struct WujiDevice *dev,
                                           char *buf,
                                           size_t buf_len,
                                           size_t *needed);

/**
 * @brief Typed GET for `"hw_version"`.
 * @note On success, `*out` owns heap fields; release them with `wuji_hw_version_free`. Do not free on a non-OK status.
 */
WujiStatus wuji_glove_get_hw_version(struct WujiDevice *dev,
                                     struct WujiHwVersion *out);

/**
 * @brief Typed GET for `"ip_address"`.
 * @note Buffer-fill: writes a NUL-terminated string. Returns ErrBufferTooSmall (and sets *needed to the required size incl. NUL, if non-NULL) when buf is NULL or too small; never truncates. Two-call: pass buf=NULL,buf_len=0 to query *needed.
 */
WujiStatus wuji_glove_get_ip(struct WujiDevice *dev,
                             char *buf,
                             size_t buf_len,
                             size_t *needed);

/**
 * @brief Typed GET for `"data_port"`.
 */
WujiStatus wuji_glove_get_port(struct WujiDevice *dev, uint16_t *out);

/**
 * @brief Typed GET for `"hand_side"`.
 * @note Buffer-fill: writes a NUL-terminated string. Returns ErrBufferTooSmall (and sets *needed to the required size incl. NUL, if non-NULL) when buf is NULL or too small; never truncates. Two-call: pass buf=NULL,buf_len=0 to query *needed.
 *
 * @deprecated wuji_glove_get_hand_side is deprecated and will be removed in 2027.1; use wuji_glove_get_handedness
 */
WUJI_DEPRECATED("wuji_glove_get_hand_side is deprecated and will be removed in 2027.1; use wuji_glove_get_handedness")
WujiStatus wuji_glove_get_hand_side(struct WujiDevice *dev,
                                    char *buf,
                                    size_t buf_len,
                                    size_t *needed);

/**
 * @brief Typed GET for `"hand_side"`.
 * @note Buffer-fill: writes a NUL-terminated string. Returns ErrBufferTooSmall (and sets *needed to the required size incl. NUL, if non-NULL) when buf is NULL or too small; never truncates. Two-call: pass buf=NULL,buf_len=0 to query *needed.
 */
WujiStatus wuji_glove_get_handedness(struct WujiDevice *dev,
                                     char *buf,
                                     size_t buf_len,
                                     size_t *needed);

/**
 * @brief Typed GET for `"input_voltage"`.
 */
WujiStatus wuji_hand_get_input_voltage(struct WujiDevice *dev, float *out);

/**
 * @brief Typed GET for `"temperature"`.
 */
WujiStatus wuji_hand_get_temperature(struct WujiDevice *dev, float *out);

/**
 * @brief Typed GET for `"handedness"`.
 */
WujiStatus wuji_hand_get_handedness(struct WujiDevice *dev, uint8_t *out);

/**
 * @brief Typed GET for `"firmware_version"`.
 */
WujiStatus wuji_hand_get_firmware_version(struct WujiDevice *dev, uint32_t *out);

/**
 * @brief Typed GET for `"product_sn"`.
 * @note Buffer-fill: writes a NUL-terminated string. Returns ErrBufferTooSmall (and sets *needed to the required size incl. NUL, if non-NULL) when buf is NULL or too small; never truncates. Two-call: pass buf=NULL,buf_len=0 to query *needed.
 */
WujiStatus wuji_hand_get_product_sn(struct WujiDevice *dev,
                                    char *buf,
                                    size_t buf_len,
                                    size_t *needed);

/**
 * @brief Typed GET for `"tactile.device_info"`.
 * @note On success, `*out` owns heap fields; release them with `wuji_tactile_glove_device_info_free`. Do not free on a non-OK status.
 */
WujiStatus wuji_hand_get_tactile_device_info(struct WujiDevice *dev,
                                             struct WujiTactileGloveDeviceInfo *out);

/**
 * @brief Typed GET for `"tactile.handedness"`.
 */
WujiStatus wuji_hand_get_tactile_handedness(struct WujiDevice *dev, uint8_t *out);

/**
 * @brief Typed GET for `"tactile.diagnostics"`.
 * @note On success, `*out` owns heap fields; release them with `wuji_tactile_glove_diagnostics_free`. Do not free on a non-OK status.
 */
WujiStatus wuji_hand_get_tactile_diagnostics(struct WujiDevice *dev,
                                             struct WujiTactileGloveDiagnostics *out);

/**
 * @brief Typed GET for `"firmware_version"`.
 * @note Buffer-fill: writes a NUL-terminated string. Returns ErrBufferTooSmall (and sets *needed to the required size incl. NUL, if non-NULL) when buf is NULL or too small; never truncates. Two-call: pass buf=NULL,buf_len=0 to query *needed.
 */
WujiStatus wuji_hand_2_get_firmware_version(struct WujiDevice *dev,
                                            char *buf,
                                            size_t buf_len,
                                            size_t *needed);

/**
 * @brief Typed GET for `"ip_address"`.
 * @note Buffer-fill: writes a NUL-terminated string. Returns ErrBufferTooSmall (and sets *needed to the required size incl. NUL, if non-NULL) when buf is NULL or too small; never truncates. Two-call: pass buf=NULL,buf_len=0 to query *needed.
 */
WujiStatus wuji_hand_2_get_ip(struct WujiDevice *dev,
                              char *buf,
                              size_t buf_len,
                              size_t *needed);

/**
 * @brief Typed GET for `"data_port"`.
 */
WujiStatus wuji_hand_2_get_port(struct WujiDevice *dev, uint16_t *out);

/**
 * @brief Typed GET for `"hw_version"`.
 * @note On success, `*out` owns heap fields; release them with `wuji_hw_version_free`. Do not free on a non-OK status.
 */
WujiStatus wuji_hand_2_get_hw_version(struct WujiDevice *dev,
                                      struct WujiHwVersion *out);

/**
 * @brief Typed GET for `"comm_diag/hand"`.
 * @note On success, `*out` owns heap fields; release them with `wuji_hand_communication_diagnostics_free`. Do not free on a non-OK status.
 *
 * @deprecated wuji_hand_2_get_comm_diag is deprecated and will be removed in 2027.1; use wuji_hand_2_subscribe_diagnostics for component state and online node counts; the per-finger and per-node communication counters have no public replacement
 */
WUJI_DEPRECATED("wuji_hand_2_get_comm_diag is deprecated and will be removed in 2027.1; use wuji_hand_2_subscribe_diagnostics for component state and online node counts; the per-finger and per-node communication counters have no public replacement")
WujiStatus wuji_hand_2_get_comm_diag(struct WujiDevice *dev,
                                     struct WujiHandCommunicationDiagnostics *out);

/**
 * @brief Typed SET for `"ip_address"`.
 */
WujiStatus wuji_glove_set_ip(struct WujiDevice *dev, const char *value);

/**
 * @brief Typed SET for `"data_port"`.
 */
WujiStatus wuji_glove_set_port(struct WujiDevice *dev, uint16_t value);

/**
 * @brief Typed SET for `"ip_address"`.
 */
WujiStatus wuji_hand_2_set_ip(struct WujiDevice *dev, const char *value);

/**
 * @brief Typed SET for `"data_port"`.
 */
WujiStatus wuji_hand_2_set_port(struct WujiDevice *dev, uint16_t value);

/**
 * @brief Execute the `"reboot"` action.
 */
WujiStatus wuji_glove_reboot(struct WujiDevice *dev);

/**
 * @brief Execute the `"reboot"` action.
 */
WujiStatus wuji_hand_2_reboot(struct WujiDevice *dev);

/**
 * @brief Initialize the SDK.
 *
 * Idempotent: subsequent calls return `WUJI_STATUS_OK`. Passing NULL opts is allowed
 * and uses defaults (`log_level = Info`).
 *
 * @param opts Optional pointer to initialization options.
 * @return `WUJI_STATUS_OK`.
 */
WujiStatus wuji_init(const struct WujiInitOptions *opts);

/**
 * @brief Gracefully drain and shut down.
 *
 * Writes every queued SDK log line and error-code history line before returning (at most about two seconds
 * when a writer is stuck). Call it before the process exits, or the last lines may be lost.
 */
void wuji_shutdown(void);

/**
 * @brief Return a static NUL-terminated semver string like `"0.10.0"`.
 *
 * @return Pointer to static process-lifetime string storage. Do not free.
 */
const char *wuji_version(void);

/**
 * @brief Disconnect a device.
 *
 * The handle remains valid after disconnect; call `wuji_dev_release` to free it.
 *
 * @param dev Non-NULL device handle returned by `wuji_connect`.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 */
WujiStatus wuji_dev_disconnect(struct WujiDevice *dev);

/**
 * @brief Release a device handle.
 *
 * Does not disconnect; call `wuji_dev_disconnect` first if needed.
 *
 * @param dev Device handle returned by `wuji_connect`, or NULL.
 * @note NULL-safe.
 */
void wuji_dev_release(struct WujiDevice *dev);

/**
 * @brief Get a parameter value as raw bytes.
 *
 * The returned payload is the raw protocol byte representation for `path`.
 *
 * @param dev Non-NULL device handle returned by `wuji_connect`.
 * @param path Non-NULL NUL-terminated parameter path.
 * @param out_buf Non-NULL writable pointer that receives a heap-allocated byte buffer.
 * @param out_len Non-NULL writable pointer that receives the byte length.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 * @note Free `*out_buf` with `wuji_buffer_free(*out_buf, *out_len)`.
 */
WujiStatus wuji_dev_get(struct WujiDevice *dev,
                        const char *path,
                        uint8_t **out_buf,
                        size_t *out_len);

/**
 * @brief Execute an ACTION-type resource (no payload, no return value).
 *
 * Used for EXEC resources such as `reboot`.
 * This is a low-level public primitive that the generated semantic wrappers
 * (e.g. `wuji_hand_2_reboot`) build on; prefer the device-specific wrapper
 * when one exists for your action.
 *
 * @param dev Non-NULL device handle returned by `wuji_connect`.
 * @param path Non-NULL NUL-terminated action path.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 */
WujiStatus wuji_dev_execute(struct WujiDevice *dev, const char *path);

/**
 * @brief Set a resource by raw byte payload.
 *
 * `buf` must contain the raw protocol byte representation expected by `path`.
 *
 * @param dev Non-NULL device handle returned by `wuji_connect`.
 * @param path Non-NULL NUL-terminated parameter path.
 * @param buf Pointer to `len` payload bytes. May be NULL only when `len == 0`.
 * @param len Number of bytes available at `buf`.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 */
WujiStatus wuji_dev_set(struct WujiDevice *dev, const char *path, const uint8_t *buf, size_t len);

/**
 * @brief Free a raw byte buffer returned by `wuji_dev_get`.
 *
 * @param buf Buffer pointer returned by `wuji_dev_get`, or NULL.
 * @param len Byte length returned by `wuji_dev_get`.
 * @note NULL-safe.
 */
void wuji_buffer_free(uint8_t *buf, size_t len);

/**
 * @brief List all get/set parameters for a device.
 *
 * @param dev Non-NULL device handle returned by `wuji_connect`.
 * @param out Non-NULL writable pointer that receives a parameter array.
 * @param out_n Non-NULL writable pointer that receives the array length.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 * @note Free `*out` with `wuji_param_array_free(*out, *out_n)`.
 */
WujiStatus wuji_dev_list_params(struct WujiDevice *dev, struct WujiParam **out, size_t *out_n);

/**
 * @brief Free a parameter array returned by `wuji_dev_list_params`.
 *
 * Also frees each per-entry `path` string.
 *
 * @param arr Array pointer returned by `wuji_dev_list_params`, or NULL.
 * @param n Array length returned by `wuji_dev_list_params`.
 * @note NULL-safe.
 */
void wuji_param_array_free(struct WujiParam *arr, size_t n);

/**
 * @brief List all subscribe/publish topics for a device.
 *
 * Global-scope topics are excluded; use `wuji_list_global_topics` for those.
 *
 * @param dev Non-NULL device handle returned by `wuji_connect`.
 * @param out Non-NULL writable pointer that receives a topic array.
 * @param out_n Non-NULL writable pointer that receives the array length.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 * @note Free `*out` with `wuji_topic_array_free(*out, *out_n)`.
 */
WujiStatus wuji_dev_list_topics(struct WujiDevice *dev, struct WujiTopic **out, size_t *out_n);

/**
 * @brief Fill `buf` with the device's serial number.
 *
 * Writes a NUL-terminated string when `buf_len > 0`. If `buf_len == 0`, returns
 * the size required excluding the NUL terminator.
 *
 * @param dev Non-NULL device handle returned by `wuji_connect`.
 * @param buf Writable output buffer, or NULL only when `buf_len == 0`.
 * @param buf_len Number of bytes available at `buf`.
 * @return Bytes written excluding NUL, required size when `buf_len == 0`, or `-1` on error.
 */
int32_t wuji_dev_serial_number(struct WujiDevice *dev, char *buf, size_t buf_len);

/**
 * @brief Fill `buf` with the device alias / device name.
 *
 * @param dev Non-NULL device handle returned by `wuji_connect`.
 * @param buf Writable output buffer, or NULL only when `buf_len == 0`.
 * @param buf_len Number of bytes available at `buf`.
 * @return Same contract as `wuji_dev_serial_number`.
 */
int32_t wuji_dev_device_name(struct WujiDevice *dev, char *buf, size_t buf_len);

/**
 * @brief Return the SDK-recognized device type, including first-generation Wuji Hand devices.
 *
 * Unrecognized device types are reported as `WUJI_DEVICE_TYPE_UNKNOWN`.
 * @param dev Non-NULL device handle.
 * @param out_type Non-NULL output pointer. Unchanged on error.
 * @return `WUJI_STATUS_OK`, or `WUJI_STATUS_ERR_INVALID_ARG` for a NULL argument.
 */
WujiStatus wuji_dev_device_type(struct WujiDevice *dev, WujiDeviceType *out_type);

/**
 * @brief Get the handedness of a connected device.
 *
 * @param dev Non-NULL device handle returned by `wuji_connect`.
 * @param out Non-NULL writable pointer that receives the handedness.
 * @return `WUJI_STATUS_OK` on success (`*out` is `WUJI_HANDEDNESS_UNKNOWN` when the
 *         handedness cannot be determined), or `WUJI_STATUS_ERR_INVALID_ARG` for a
 *         NULL argument.
 */
WujiStatus wuji_dev_handedness(struct WujiDevice *dev, enum WujiHandedness *out);

/**
 * @brief Fill `buf` with the device model string.
 *
 * The model is a hex-formatted device identifier such as `"0x1234"`; a free-form
 * model name is not yet exposed.
 *
 * If the device hasn't completed its handshake yet, writes the empty
 * string and returns 0 (rather than `-1`); this matches the semantics of
 * the other best-effort metadata accessors.
 *
 * @param dev Non-NULL device handle returned by `wuji_connect`.
 * @param buf Writable output buffer, or NULL only when `buf_len == 0`.
 * @param buf_len Number of bytes available at `buf`.
 * @return Same contract as `wuji_dev_serial_number`.
 */
int32_t wuji_dev_model(struct WujiDevice *dev, char *buf, size_t buf_len);

/**
 * @brief Return the device's transport type.
 *
 * On NULL handle, returns `WUJI_TRANSPORT_TYPE_UDP` (the default) and records a
 * last error. Callers that need to distinguish NULL-handle from genuine UDP
 * should check via `wuji_dev_is_connected` first.
 *
 * @param dev Device handle returned by `wuji_connect`, or NULL.
 * @return Transport type enum value.
 */
WujiTransportType wuji_dev_transport(struct WujiDevice *dev);

/**
 * @brief Return whether the device is currently connected.
 *
 * @param dev Device handle returned by `wuji_connect`, or NULL.
 * @return 1 if connected, 0 otherwise. NULL handle returns 0 and sets `last_error`.
 */
uint8_t wuji_dev_is_connected(struct WujiDevice *dev);

/**
 * @brief Return the last error message for the current thread.
 *
 * @return Pointer to a thread-local C string, or NULL if no error is recorded.
 * The pointer is valid only until the next `wuji_*` call on the same thread.
 * Do not free it.
 */
const char *wuji_last_error(void);

/**
 * @brief Look up what a device fault code means and what to do about it.
 *
 * Pass the code exactly as the SDK log prints it, for example `E-11-32-0102` or
 * `11-32-0102`. Fills `out` with the name, severity, description, cause and suggested
 * fix (English by default) and the clear policy: "AutoClear", "ManualClear" (stays until
 * cleared or the device restarts) or "NonClearable" (needs a restart). Static, needs no
 * device connection.
 *
 * @param full_code NUL-terminated code as printed in the log.
 * @param out       Non-NULL `WujiErrorInfo` to fill (zeroed first).
 * @return `WUJI_STATUS_OK` if the code is known; `WUJI_STATUS_ERR_NOT_FOUND` if it is
 *   not (show the user the raw code and suggest updating the SDK); `WUJI_STATUS_ERR_INVALID_ARG`
 *   if `out` or `full_code` is NULL or `full_code` is not a code as printed in the log.
 */
WujiStatus wuji_describe_error(const char *full_code, struct WujiErrorInfo *out);

/**
 * @brief Set WujiGlove tactile contact sensitivity.
 *
 * This SDK-local setting affects `tactile_binary` thresholding immediately and
 * persists for the active SDK user. Values must be finite and positive.
 * Values outside the runtime range [0.5, 3.0] are stored as-is and clamped
 * at use; the matching getter reports the clamped effective value.
 *
 * @param dev Non-NULL WujiGlove device handle returned by `wuji_connect`.
 * @param sensitivity Contact sensitivity multiplier; values above 1 are more sensitive.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 */
WujiStatus wuji_glove_set_tactile_binary_sensitivity(struct WujiDevice *dev, double sensitivity);

/**
 * @brief Get the WujiGlove tactile contact sensitivity currently in effect.
 *
 * Reports the multiplier applied at runtime: the stored value clamped to the
 * runtime range [0.5, 3.0], or 1.0 when none has been set. Non-finite stored
 * values are reported as 1.0.
 *
 * @param dev Non-NULL WujiGlove device handle returned by `wuji_connect`.
 * @param out_sensitivity Non-NULL writable pointer that receives the multiplier.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 * @note `*out_sensitivity` is left untouched on failure.
 */
WujiStatus wuji_glove_get_tactile_binary_sensitivity(struct WujiDevice *dev,
                                                     double *out_sensitivity);

/**
 * @brief Get the custom hand URDF path for WujiGlove online IK.
 *
 * Mirrors Python `glove.hand_model_path().get()`.
 *
 * @param dev Non-NULL WujiGlove device handle returned by `wuji_connect`.
 * @param buf Writable output buffer, or NULL to query the required size.
 * @param buf_len Number of bytes available at `buf`.
 * @param needed Optional out pointer; receives required size including NUL.
 * @return `WUJI_STATUS_OK` on success, or an error status. Returns
 * `WUJI_STATUS_ERR_BUFFER_TOO_SMALL` when `buf` is NULL or too small.
 */
WujiStatus wuji_glove_get_hand_model_path(struct WujiDevice *dev,
                                          char *buf,
                                          size_t buf_len,
                                          size_t *needed);

/**
 * @brief Set a custom hand URDF path for WujiGlove online IK.
 *
 * Mirrors Python `glove.hand_model_path().set(path)`. The path is validated
 * (non-empty, file readable) and stored in the device's SDK parameter store;
 * online IK streams (`hand_joint_angles`, `tip_poses`, `hand_skeleton`)
 * reload the hand model through the existing SDK calibration-generation
 * mechanism. An unreadable path fails immediately instead of being stored.
 *
 * The default SDK user does not support a custom hand model path: its online
 * IK always uses the built-in default URDF. Calling this function while the
 * default SDK user is active fails with an explanatory error (see
 * `wuji_last_error`); switch to a named SDK user first.
 *
 * @param dev Non-NULL WujiGlove device handle returned by `wuji_connect`.
 * @param urdf_path Non-NULL NUL-terminated UTF-8 path to a readable URDF file.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 */
WujiStatus wuji_glove_set_hand_model_path(struct WujiDevice *dev, const char *urdf_path);

/**
 * @brief Trigger a single time-sync round-trip on a device.
 *
 * On success `*out` is filled; on error `*out` is left untouched.
 *
 * @param dev Non-NULL device handle returned by `wuji_connect`.
 * @param out Non-NULL; receives the measured offset / round-trip / timestamp.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 */
WujiStatus wuji_dev_sync_time(struct WujiDevice *dev, struct WujiTimeSyncResult *out);

/**
 * @brief Trigger a single time-sync round-trip on a WujiGlove device.
 *
 * On success `*out` is filled; on error `*out` is left untouched.
 *
 * @param dev Non-NULL WujiGlove device handle returned by `wuji_connect`.
 * @param out Non-NULL; receives the measured offset / round-trip / timestamp.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 */
WujiStatus wuji_glove_sync_time(struct WujiDevice *dev, struct WujiTimeSyncResult *out);

/**
 * @brief Fill calibration options with defaults.
 */
WujiStatus wuji_glove_calibration_options_default(struct WujiGloveCalibrationOptions *out_options);

/**
 * @brief Start WUJI GLOVE hand model calibration asynchronously.
 * @param options Optional; NULL uses the SDK default calibration options.
 */
WujiStatus wuji_glove_calibration_start(struct WujiDevice *dev,
                                        const struct WujiGloveCalibrationOptions *options,
                                        WujiGloveCalibrationFeedbackCallback callback,
                                        void *user_data,
                                        struct WujiGloveCalibrationSession **out_session);

/**
 * @brief Poll whether an asynchronous calibration session has finished.
 *
 * @note Must not be called from the same session's feedback callback.
 * @note When `*out_done` is false, `out_result` is not written and must not
 *       be read or passed to a result cleanup function.
 * @note Only read `out_result` when this function returns `WUJI_STATUS_OK`.
 */
WujiStatus wuji_glove_calibration_try_finish(struct WujiGloveCalibrationSession *session,
                                             bool *out_done,
                                             struct WujiGloveCalibrationResult *out_result);

/**
 * @brief Wait for an asynchronous calibration session to finish.
 *
 * @note Must not be called from the same session's feedback callback.
 */
WujiStatus wuji_glove_calibration_wait(struct WujiGloveCalibrationSession *session,
                                       struct WujiGloveCalibrationResult *out_result);

/**
 * @brief Request cooperative cancellation of an asynchronous calibration session.
 */
WujiStatus wuji_glove_calibration_cancel(struct WujiGloveCalibrationSession *session);

/**
 * @brief Free a calibration session handle.
 *
 * @note Do not call this from the same session's feedback callback. If a
 * callback needs to stop calibration, call `wuji_glove_calibration_cancel`
 * and release the session after the callback returns. Calls from the same
 * session's callback are ignored and record `wuji_last_error()`.
 */
void wuji_glove_calibration_session_free(struct WujiGloveCalibrationSession *session);

/**
 * @brief Run WUJI GLOVE hand model calibration synchronously.
 */
WujiStatus wuji_glove_calibrate(struct WujiDevice *dev,
                                const struct WujiGloveCalibrationOptions *options,
                                WujiGloveCalibrationFeedbackCallback callback,
                                void *user_data,
                                struct WujiGloveCalibrationResult *out_result);

/**
 * @brief Free heap fields held by a calibration result.
 */
void wuji_glove_calibration_result_free(struct WujiGloveCalibrationResult *result);

/**
 * @brief Enable all 20 joint motors. NULL dev → ErrInvalidArg; unsupported build/device → ErrUnsupported.
 */
WujiStatus wuji_hand_enable(struct WujiDevice *dev);

/**
 * @brief Disable all 20 joint motors.
 */
WujiStatus wuji_hand_disable(struct WujiDevice *dev);

/**
 * @brief Clear fault flags on all 20 joints.
 */
WujiStatus wuji_hand_clear_all_faults(struct WujiDevice *dev);

/**
 * @brief Set effort limit (amps) for all 20 joints.
 */
WujiStatus wuji_hand_set_all_effort_limit(struct WujiDevice *dev, float amps);

/**
 * @brief Read effort limit (amps) for all 20 joints into `out[20]` (finger-major).
 */
WujiStatus wuji_hand_get_all_effort_limit(struct WujiDevice *dev, float *out);

/**
 * @brief Read per-joint diagnostics for all 20 joints into `out[20]` (finger-major).
 */
WujiStatus wuji_hand_get_all_diagnostics(struct WujiDevice *dev,
                                         struct WujiHandJointDiagnostics *out);

/**
 * @brief Read firmware soft limits (radians) for all 20 joints. upper/lower each receive 20 floats.
 */
WujiStatus wuji_hand_get_soft_limits(struct WujiDevice *dev, float *upper, float *lower);

/**
 * @brief Joint label for index 0..19, e.g. "index_joint2". Buffer-fill; no device.
 * buf=NULL → size query (*needed = bytes incl NUL, ErrBufferTooSmall). idx>=20 → ErrInvalidArg.
 */
WujiStatus wuji_hand_joint_label(uint8_t joint_index, char *buf, size_t buf_len, size_t *needed);

/**
 * @brief Finger name for index 0..4: thumb/index/middle/ring/pinky. No device.
 */
WujiStatus wuji_hand_finger_name(uint8_t finger_index, char *buf, size_t buf_len, size_t *needed);

/**
 * @brief Blocking one-shot read of all-joint actual positions (radians).
 * @param positions Non-NULL; receives 20 floats (finger-major). velocity/effort
 *   are not provided by this read (use the joint_states stream for those).
 *   NULL dev/out → ErrInvalidArg; unsupported build/device → ErrUnsupported;
 *   unexpected joint count from the device → ErrProtocol.
 */
WujiStatus wuji_hand_read_joint_state(struct WujiDevice *dev, float *positions);

/**
 * @brief Connect to a WujiHand by USB serial number (convenience over `wuji_connect` with kind=SN).
 *
 * Mirrors Python `Hand.connect_sn(sn, device_name="wuji_hand")`.
 *
 * @param sn Non-NULL NUL-terminated USB serial number string.
 * @param device_name_or_null Device alias for routing; NULL defaults to `"wuji_hand"`.
 * @param out Non-NULL writable pointer that receives an opaque device handle.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 * @note Release `*out` with `wuji_dev_release`.
 */
WujiStatus wuji_hand_connect_sn(const char *sn,
                                const char *device_name_or_null,
                                struct WujiDevice **out);

/**
 * @brief Whether a tactile glove is currently attached (consumes one frame
 * from the `tactile_status` stream; reflects runtime unplug, not just
 * connect-time pairing).
 * @param out Non-NULL; receives true iff status state == Healthy.
 */
WujiStatus wuji_hand_is_tactile_attached(struct WujiDevice *dev, bool *out);

/**
 * @brief Decode a raw Hand 2 joint status word into semantic public fields.
 *
 * @param status_word Raw value from `WujiJointDiagnosticsEntry.status_word`.
 * @param out Non-NULL output status.
 * @return `WUJI_STATUS_OK`, or `WUJI_STATUS_ERR_INVALID_ARG` for NULL `out`.
 */
WujiStatus wuji_hand_2_decode_joint_status(uint32_t status_word, struct WujiJointStatus *out);

/**
 * @brief Joint label for index 0..19, e.g. "thumb_S1". Buffer-fill; no device.
 */
WujiStatus wuji_hand_2_joint_label(uint8_t joint_index, char *buf, size_t buf_len, size_t *needed);

/**
 * @brief Finger name for index 0..4 ("thumb".."pinky"). Buffer-fill; no device.
 */
WujiStatus wuji_hand_2_finger_name(uint8_t finger_index, char *buf, size_t buf_len, size_t *needed);

/**
 * @brief Map a firmware stream NID to the flat joint index (0..=19). Pure; no device.
 *
 * The stream NID is the one carried by `WujiJointStateEntry.nid`:
 * `nid = bus * 5 + node` with node 1..=4 the joints and node 5 the tactile
 * slot, so joint nids are 1-4, 6-9, 11-14, 16-19, 21-24.
 *
 * The nid is one byte on the wire, so this function takes `uint8_t`.
 *
 * @param nid  Firmware stream NID.
 * @param out  Non-NULL output for the flat joint index.
 * @return `WUJI_STATUS_OK`, or `WUJI_STATUS_ERR_INVALID_ARG` for NULL `out` or a
 *   non-joint nid (ROOT 0, tactile slot, out of range — message in
 *   `wuji_last_error`).
 */
WujiStatus wuji_hand_2_nid_to_joint_index(uint8_t nid, uint8_t *out);

/**
 * @brief Map a flat joint index (0..=19) to the firmware stream NID. Pure; no device.
 *
 * @param joint_index  Flat joint index (0..=19), the same subscript used by
 *   command arrays and `wuji_hand_2_joint_label`.
 * @param out  Non-NULL output for the stream NID.
 * @return `WUJI_STATUS_OK`, or `WUJI_STATUS_ERR_INVALID_ARG` for NULL `out` or an
 *   index outside 0..=19 (message in `wuji_last_error`).
 */
WujiStatus wuji_hand_2_joint_index_to_nid(uint8_t joint_index, uint8_t *out);

/**
 * @brief Enable joint motors.
 *
 * After a disable on this connection, waits for the remainder of 15 ms.
 * A successful return does not confirm joint states. Read them to confirm.
 * A later disable or emergency stop cancels an enable that is still waiting.
 * Disable waits for an in-flight enable, including timeouts. Emergency stop
 * cancels its remaining retries without waiting for its response.
 * An enable packet already sent may arrive after the emergency stop and re-enable a joint.
 * An interrupted enable returns WUJI_STATUS_ERR_CANCELLED. With a mask,
 * some joints may already have been enabled.
 *
 * @param dev Non-NULL device handle.
 * @param mask_or_null NULL = enable the whole hand (ROOT broadcast). Otherwise a
 *   pointer to a flat-20 array of 0/1 bytes (joint index 0..19): joints whose
 *   byte is non-zero are enabled per-joint, the rest are left untouched.
 */
WujiStatus wuji_hand_2_enable(struct WujiDevice *dev, const uint8_t *mask_or_null);

/**
 * @brief Disable joint motors.
 * A concurrent enable request that is being sent must finish before disable.
 *
 * @param dev Non-NULL device handle.
 * @param mask_or_null NULL = disable the whole hand; else a flat-20 array of 0/1
 *   bytes selecting joints to disable (see `wuji_hand_2_enable`).
 */
WujiStatus wuji_hand_2_disable(struct WujiDevice *dev, const uint8_t *mask_or_null);

/**
 * @brief Clear fault flags on joints.
 *
 * @param dev Non-NULL device handle.
 * @param mask_or_null NULL = clear the whole hand; else a flat-20 array of 0/1
 *   bytes selecting joints to clear (see `wuji_hand_2_enable`).
 */
WujiStatus wuji_hand_2_clear_fault(struct WujiDevice *dev, const uint8_t *mask_or_null);

/**
 * @brief Deprecated. Set the device origin on firmware with the legacy command.
 * @param dev Non-NULL device handle.
 * @param mask_or_null NULL for the whole hand, or 20 bytes selecting joints.
 * @return `WUJI_STATUS_ERR_NOT_FOUND` when the device does not advertise the command.
 */
WUJI_DEPRECATED("wuji_hand_2_set_origin is deprecated and scheduled for removal in 2027.2; it requires firmware with the legacy origin command")
WujiStatus wuji_hand_2_set_origin(struct WujiDevice *dev,
                                  const uint8_t *mask_or_null);

/**
 * @brief Deprecated. Clear the device origin on firmware with the legacy command.
 * @param dev Non-NULL device handle.
 * @param mask_or_null NULL for the whole hand, or 20 bytes selecting joints.
 * @return `WUJI_STATUS_ERR_NOT_FOUND` when the device does not advertise the command.
 */
WUJI_DEPRECATED("wuji_hand_2_clear_origin is deprecated and scheduled for removal in 2027.2; it requires firmware with the legacy origin command")
WujiStatus wuji_hand_2_clear_origin(struct WujiDevice *dev,
                                    const uint8_t *mask_or_null);

/**
 * @brief Set the constant feed-forward mode on the hand.
 *
 * @param dev Non-NULL device handle.
 * @param mode Constant feed-forward mode; use a `WUJI_FEED_FORWARD_MODE_*`
 *   constant. Unknown values are rejected with `WUJI_STATUS_ERR_INVALID_ARG`.
 *   Applied in RAM (not persisted).
 * @param mask_or_null NULL = apply to the whole hand; else a flat-20 array of
 *   0/1 bytes selecting joints (see `wuji_hand_2_enable`).
 *
 * Applied joint by joint in index order; stops at the first failing joint;
 * earlier joints keep the new setting.
 */
WujiStatus wuji_hand_2_set_constant(struct WujiDevice *dev,
                                    uint32_t mode,
                                    const uint8_t *mask_or_null);

/**
 * @brief Enable or disable position-indexed lookup-table feed-forward.
 *
 * @param dev Non-NULL device handle.
 * @param on true = enable, false = disable. Applied in RAM (not persisted).
 * @param mask_or_null NULL = apply to the whole hand; else a flat-20 array of
 *   0/1 bytes selecting joints (see `wuji_hand_2_enable`).
 *
 * Applied joint by joint in index order; stops at the first failing joint;
 * earlier joints keep the new setting.
 */
WujiStatus wuji_hand_2_set_position_table(struct WujiDevice *dev,
                                          bool on,
                                          const uint8_t *mask_or_null);

/**
 * @brief Emergency-stop all joints (hardware-level hard stop). Whole-hand only.
 *
 * Cancels an in-flight enable without waiting for its response. An enable
 * packet already sent may arrive after the emergency stop and re-enable a joint.
 */
WujiStatus wuji_hand_2_emergency_stop(struct WujiDevice *dev);

/**
 * @brief Runtime-calibrate all five fingertip sensors to a fresh zero
 *   baseline. Whole-hand only. Mirrors Python `WujiHand2.calibrate_fingertip()`.
 *
 * Triggers the fingers in fixed order (thumb → index → middle → ring → pinky).
 * **Fail-fast**: the first finger whose calibrate fails (e.g. its tactile node
 * is offline) aborts and returns that error; the remaining fingers are not
 * triggered. **All sensor surfaces MUST be unloaded when called.** Fire-and-
 * forget: `WUJI_STATUS_OK` means every finger's command was enqueued, not that
 * calibration has completed; poll `wuji_hand_2_get_fingertip_<finger>_status`
 * until `state` is `WUJI_FINGERTIP_SENSOR_STATE_READY` to confirm.
 */
WujiStatus wuji_hand_2_calibrate_fingertip(struct WujiDevice *dev);

/**
 * @brief Read the thumb fingertip sensor's model and runtime state (blocking).
 *
 * One function per finger. Triggers a status query on the sensor and polls
 * until a fresh state is observed (up to ~1 s). Use after
 * `wuji_hand_2_calibrate_fingertip` to confirm calibration finished.
 *
 * @param dev  Non-NULL WujiHand2 device handle.
 * @param out  Non-NULL; receives the status on success, untouched on error.
 * @return `WUJI_STATUS_OK` on success, or an error status;
 *         `WUJI_STATUS_ERR_TIMEOUT` means no fresh state arrived in time.
 */
WujiStatus wuji_hand_2_get_fingertip_thumb_status(struct WujiDevice *dev,
                                                  struct WujiFingertipSensorStatus *out);

/**
 * @brief Index fingertip; see `wuji_hand_2_get_fingertip_thumb_status`.
 */
WujiStatus wuji_hand_2_get_fingertip_index_status(struct WujiDevice *dev,
                                                  struct WujiFingertipSensorStatus *out);

/**
 * @brief Middle fingertip; see `wuji_hand_2_get_fingertip_thumb_status`.
 */
WujiStatus wuji_hand_2_get_fingertip_middle_status(struct WujiDevice *dev,
                                                   struct WujiFingertipSensorStatus *out);

/**
 * @brief Ring fingertip; see `wuji_hand_2_get_fingertip_thumb_status`.
 */
WujiStatus wuji_hand_2_get_fingertip_ring_status(struct WujiDevice *dev,
                                                 struct WujiFingertipSensorStatus *out);

/**
 * @brief Pinky fingertip; see `wuji_hand_2_get_fingertip_thumb_status`.
 */
WujiStatus wuji_hand_2_get_fingertip_pinky_status(struct WujiDevice *dev,
                                                  struct WujiFingertipSensorStatus *out);

/**
 * @brief Which fingers currently have a tactile module online (blocking).
 *
 * Mirrors Python `WujiHand2.fingertip_online()`: one GET against the hand's
 * live heartbeat table. `out_online[i]` is true when finger `i`
 * (0=thumb, 1=index, 2=middle, 3=ring, 4=pinky) has a tactile module answering
 * the hand's heartbeat right now. This is live link state, not an installation
 * or factory flag: all false means no tactile module is online at this moment
 * (none fitted, unplugged, or rebooting all read the same), so "any true"
 * answers "is any tactile module online now", nothing more. Works with older
 * firmware as well.
 *
 * @param dev         Non-NULL WujiHand2 device handle.
 * @param out_online  Non-NULL array of at least `WUJI_HAND_2_FINGER_COUNT` (5)
 *                    bools; filled thumb-first on success, untouched on error.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 */
WujiStatus wuji_hand_2_fingertip_online(struct WujiDevice *dev, bool *out_online);

/**
 * @brief Look up the SDK catalog description of a device fault code.
 *
 * Mirrors Python's `WujiHand2.describe_error`: fills `out` with the code's
 * name / severity / clear policy / description / cause / resolution. Static —
 * needs no device connection.
 *
 * Accepts the device fault codes returned by `wuji_hand_2_get_joint_error_code`
 * and carried by `WujiJointDiagnosticsEntry::error_code_current`. (The Python SDK surfaces the
 * same code space in a few more places; its encoder-only calibration byte is a
 * different enum and must not be passed here.)
 *
 * Code `0` means "no active error" and is deliberately absent from the catalog —
 * don't pass it. For any other code, `WUJI_STATUS_ERR_NOT_FOUND` means this SDK's
 * catalog is older than the firmware: show the caller the raw numeric code rather
 * than dropping it.
 *
 * @param code The fault code to describe.
 * @param out  Non-NULL `WujiErrorInfo` to fill (zeroed first).
 * @return `WUJI_STATUS_OK` if the code is known; `WUJI_STATUS_ERR_NOT_FOUND` if
 *   the code is unknown; `WUJI_STATUS_ERR_INVALID_ARG` if `out` is NULL.
 */
WujiStatus wuji_hand_2_describe_error(uint16_t code, struct WujiErrorInfo *out);

/**
 * @brief Read the thumb fingertip's self-describing sensor info.
 *
 * One function per finger — the finger is encoded in the function name, not
 * passed as a parameter. Drives the chunked info read internally: SET selector,
 * loop GET chunk, reassemble, postcard-decode; then fills `*out` with the
 * ready `WujiFingertipSensorInfo`. The chunked-transport structs are internal
 * and never exposed. `model`/`format` are inline fixed buffers, so no `*_free`
 * is needed.
 *
 * @param dev  Non-NULL WujiHand2 device handle.
 * @param out  Non-NULL; receives the decoded info on success, untouched on error.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 */
WujiStatus wuji_hand_2_get_fingertip_thumb_info(struct WujiDevice *dev,
                                                struct WujiFingertipSensorInfo *out);

/**
 * @brief Read the index fingertip's self-describing sensor info.
 *
 * One function per finger — the finger is encoded in the function name, not
 * passed as a parameter. Drives the chunked info read internally: SET selector,
 * loop GET chunk, reassemble, postcard-decode; then fills `*out` with the
 * ready `WujiFingertipSensorInfo`. The chunked-transport structs are internal
 * and never exposed. `model`/`format` are inline fixed buffers, so no `*_free`
 * is needed.
 *
 * @param dev  Non-NULL WujiHand2 device handle.
 * @param out  Non-NULL; receives the decoded info on success, untouched on error.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 */
WujiStatus wuji_hand_2_get_fingertip_index_info(struct WujiDevice *dev,
                                                struct WujiFingertipSensorInfo *out);

/**
 * @brief Read the middle fingertip's self-describing sensor info.
 *
 * One function per finger — the finger is encoded in the function name, not
 * passed as a parameter. Drives the chunked info read internally: SET selector,
 * loop GET chunk, reassemble, postcard-decode; then fills `*out` with the
 * ready `WujiFingertipSensorInfo`. The chunked-transport structs are internal
 * and never exposed. `model`/`format` are inline fixed buffers, so no `*_free`
 * is needed.
 *
 * @param dev  Non-NULL WujiHand2 device handle.
 * @param out  Non-NULL; receives the decoded info on success, untouched on error.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 */
WujiStatus wuji_hand_2_get_fingertip_middle_info(struct WujiDevice *dev,
                                                 struct WujiFingertipSensorInfo *out);

/**
 * @brief Read the ring fingertip's self-describing sensor info.
 *
 * One function per finger — the finger is encoded in the function name, not
 * passed as a parameter. Drives the chunked info read internally: SET selector,
 * loop GET chunk, reassemble, postcard-decode; then fills `*out` with the
 * ready `WujiFingertipSensorInfo`. The chunked-transport structs are internal
 * and never exposed. `model`/`format` are inline fixed buffers, so no `*_free`
 * is needed.
 *
 * @param dev  Non-NULL WujiHand2 device handle.
 * @param out  Non-NULL; receives the decoded info on success, untouched on error.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 */
WujiStatus wuji_hand_2_get_fingertip_ring_info(struct WujiDevice *dev,
                                               struct WujiFingertipSensorInfo *out);

/**
 * @brief Read the pinky fingertip's self-describing sensor info.
 *
 * One function per finger — the finger is encoded in the function name, not
 * passed as a parameter. Drives the chunked info read internally: SET selector,
 * loop GET chunk, reassemble, postcard-decode; then fills `*out` with the
 * ready `WujiFingertipSensorInfo`. The chunked-transport structs are internal
 * and never exposed. `model`/`format` are inline fixed buffers, so no `*_free`
 * is needed.
 *
 * @param dev  Non-NULL WujiHand2 device handle.
 * @param out  Non-NULL; receives the decoded info on success, untouched on error.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 */
WujiStatus wuji_hand_2_get_fingertip_pinky_info(struct WujiDevice *dev,
                                                struct WujiFingertipSensorInfo *out);

/**
 * @brief Set the whole hand (all 20 joints) to MIT_V2, Position, or the deprecated MIT control mode.
 *
 * @param dev Non-NULL device handle.
 * @param mode `WUJI_CONTROL_MODE_MIT_V2`, `WUJI_CONTROL_MODE_POSITION`, or the deprecated
 *   `WUJI_CONTROL_MODE_MIT`. All other values return
 *   `WUJI_STATUS_ERR_INVALID_ARG` before any write.
 * @note Rejects while background MIT gain writes are pending. Await completion before switching.
 * Fails unless all 20 joints accept the write and read it back. In position
 *   mode `wuji_joint_command_publisher_send` uses only each joint's position.
 */
WujiStatus wuji_hand_2_set_control_mode(struct WujiDevice *dev,
                                        uint8_t mode);

/**
 * @brief Read the whole-hand control mode.
 *
 * @param dev Non-NULL device handle.
 * @param out Non-NULL output byte; receives Off (0), MIT (1), Position (2), or MIT_V2 (5).
 *   MIT (1) is a valid readback even though `WUJI_CONTROL_MODE_MIT` is deprecated;
 *   compare against the literal value `1` to check for it without a deprecation warning.
 * @return `WUJI_STATUS_ERR_UNSUPPORTED` if the hand reports a mode other than
 *   Off, MIT, Position or MIT_V2. `*out` is unchanged on error.
 * @note When a joint is offline or the 20 joints disagree, `*out` receives the last
 *   whole-hand mode read or set on this connection and the SDK logs a warning
 *   listing every joint.
 * @return `WUJI_STATUS_ERR_PROTOCOL` when the joints disagree and no whole-hand
 *   mode has been seen on this connection yet; `wuji_last_error()` then lists every
 *   joint. `*out` is unchanged on error.
 */
WujiStatus wuji_hand_2_get_control_mode(struct WujiDevice *dev, uint8_t *out);

/**
 * @brief Set the whole-hand position-command low-pass cutoff frequency in Hz.
 *
 * @param dev Non-NULL device handle.
 * @param hz Finite, non-negative cutoff. `0 < hz < 1000` filters at `hz`;
 *   `hz >= 1000` turns the filter off; `0` selects the firmware default.
 *   Negative or non-finite values return `WUJI_STATUS_ERR_INVALID_ARG` before any write.
 * @note Takes effect in position mode only. Requires all 20 joints online.
 *   Updates affect RAM only and change only the cutoff.
 */
WujiStatus wuji_hand_2_set_position_command_low_pass_cutoff_frequency(struct WujiDevice *dev,
                                                                      float hz);

/**
 * @brief Read the whole-hand position-command low-pass cutoff frequency in Hz.
 *
 * @param dev Non-NULL device handle.
 * @param out Non-NULL output float.
 * @note When a joint is offline or the 20 joints disagree, `*out` receives the last
 *   whole-hand cutoff read or written on this connection and the SDK logs a warning
 *   listing every joint.
 * @return `WUJI_STATUS_ERR_PROTOCOL` when the joints disagree and no whole-hand
 *   cutoff has been seen on this connection yet; `wuji_last_error()` then lists every
 *   joint. `*out` is unchanged on error.
 */
WujiStatus wuji_hand_2_get_position_command_low_pass_cutoff_frequency(struct WujiDevice *dev,
                                                                      float *out);

/**
 * @brief Set the effort limit for all 20 joints to one value.
 *
 * The unit follows the control mode the hand is in: amperes (A) in MIT mode,
 * joint output torque in newton-metres (N·m) in Position and MIT_V2 modes.
 * MIT keeps its own A limit while Position and MIT_V2 share the N·m limit;
 * call `wuji_hand_2_set_control_mode` first and choose per-joint limits within
 * the device's limits. Position N·m limits require firmware 3.0.0 or later;
 * earlier firmware has a single limit in A. MIT_V2 requires firmware 3.1.0 or
 * later.
 *
 * @param limit  Effort limit applied to every joint: A in MIT mode, N·m in
 *   Position and MIT_V2 modes.
 */
WujiStatus wuji_hand_2_set_all_effort_limit(struct WujiDevice *dev, float limit);

/**
 * @brief Set the effort limit per joint. `limits` is a flat-20 array
 * (joint scan index 0..19, finger-major). Mirrors the Python per-joint form
 * `effort_limit().set([...])`; use `wuji_hand_2_set_all_effort_limit` to apply
 * a single value to every joint.
 *
 * @param limits Pointer to >= 20 floats (per-joint effort limit: A in MIT mode,
 *   N·m in Position and MIT_V2; see `wuji_hand_2_set_all_effort_limit`
 *   for each mode's firmware requirements).
 */
WujiStatus wuji_hand_2_set_all_effort_limit_per_joint(struct WujiDevice *dev, const float *limits);

/**
 * @brief Set PD gains (`kp`/`kd`) for all 20 joints. `kp`/`kd` are flat-20 arrays
 * (joint scan index 0..19, finger-major: thumb / index / middle / ring / pinky).
 *
 * Gains are stored separately for MIT and MIT_V2; the current control mode selects
 * which set is read or written, so call `wuji_hand_2_set_control_mode` first.
 * MIT_V2 gains are in N·m/rad and N·m·s/rad and reset to 0 on reboot; explicitly
 * set them before enabling. Both may be set to 0 for feed-forward-only control.
 * MIT gains use firmware-internal units; retune them when migrating to MIT_V2.
 * Pointers must be non-NULL and point to at least 20 floats.
 *
 * @param kp Pointer to >= 20 proportional gains (N·m/rad in MIT_V2).
 * @param kd Pointer to >= 20 damping gains (N·m·s/rad in MIT_V2).
 */
WujiStatus wuji_hand_2_set_all_mit_params(struct WujiDevice *dev, const float *kp, const float *kd);

/**
 * @brief Set mode-selected MIT or MIT_V2 gains without waiting for the device reply.
 *
 * Same arguments as `wuji_hand_2_set_all_mit_params`. The values are checked and
 * copied on the calling thread, then written in the background.
 *
 * @param dev Non-NULL device handle.
 * @param kp Pointer to >= 20 floats (per-joint kp).
 * @param kd Pointer to >= 20 floats (per-joint kd).
 * @return `WUJI_STATUS_OK` once the write is queued. `WUJI_STATUS_ERR_INVALID_ARG`
 *   for a NULL argument or a NaN, infinite or negative value.
 * @note A write that fails later is reported only in the SDK log. Use
 *   `wuji_hand_2_set_all_mit_params` when the result is needed.
 * @note While a write is in flight, later calls keep only the latest values. The
 *   order relative to other calls on the same device is not defined.
 * @note Select the control mode first. Use the blocking setter and readback before
 *   enabling or switching modes when completion must be confirmed.
 */
WujiStatus wuji_hand_2_set_all_mit_params_async(struct WujiDevice *dev,
                                                const float *kp,
                                                const float *kd);

/**
 * @brief Read the device handedness (Left/Right).
 *
 * @param out  Output enum value (`WUJI_HANDEDNESS_LEFT` or `WUJI_HANDEDNESS_RIGHT`).
 */
WujiStatus wuji_hand_2_get_handedness(struct WujiDevice *dev, enum WujiHandedness *out);

/**
 * @brief Read the per-joint effort limit in the unit of the current control
 * mode: A in MIT, N·m in Position and MIT_V2. See
 * `wuji_hand_2_set_all_effort_limit` for each mode's firmware requirements.
 * `online` bit i set = joint i present (out[i] valid); offline joints have
 * out[i]=0.
 * @param out Caller array of at least WUJI_HAND_2_JOINT_COUNT (20) elements; offline slots are zeroed.
 * @param online Bitmap out-param; bit i set = joint i present. Use WUJI_JOINT_ONLINE(*online, i).
 */
WujiStatus wuji_hand_2_get_all_effort_limit(struct WujiDevice *dev,
                                            float *out,
                                            uint32_t *online);

/**
 * @brief Set and save the same ratio for all 20 joints.
 * Disable all joints and select MIT_V2 or Position before calling.
 * Each joint's limit is the ratio times its `effort_limit` in effect.
 * A ratio of 1.0 adds no restriction. Requires firmware 3.2.0 or later.
 * The ratio applies only in MIT_V2 and Position and has no effect in other
 * control modes.
 * Only the ratio is saved. In Position and MIT_V2, `effort_limit` returns to
 * its default after a power cycle, so the resulting limit changes with it.
 * With a ratio of 0, enabled joints produce no output, including feed-forward,
 * so they cannot track commands or hold a load.
 * After changing the ratio from 0 to a positive value, enable the joints and
 * send a new motion command to resume output.
 * If the call fails, some joints may already have saved the new ratio.
 * @param current_scale Finite ratio in [0, 1].
 */
WujiStatus wuji_hand_2_set_current_scale(struct WujiDevice *dev, float current_scale);

/**
 * @brief Read the saved ratios in finger-major joint order.
 * The outputs are written only on success.
 * @param out_ratios Caller array of at least WUJI_HAND_2_JOINT_COUNT (20) floats.
 * @param configured_mask Bit i is set if joint i has a saved ratio. Unset slots
 *   contain zero. A saved ratio of zero has its bit set.
 */
WujiStatus wuji_hand_2_get_current_scale(struct WujiDevice *dev,
                                         float *out_ratios,
                                         uint32_t *configured_mask);

/**
 * @brief Clear the saved ratios for all 20 joints.
 * Disable all joints before calling. Afterwards each joint is limited by
 * its `effort_limit` alone.
 * If the call fails, some joints may already have cleared their ratio.
 */
WujiStatus wuji_hand_2_clear_current_scale(struct WujiDevice *dev);

/**
 * @brief Read PD gains (`kp`/`kd`) for all 20 joints in finger-major order.
 * Call `wuji_hand_2_set_control_mode` first to select the MIT or MIT_V2 gains.
 * MIT_V2 uses N·m/rad and N·m·s/rad and resets its gains to 0 on reboot;
 * explicitly set them before enabling. MIT uses firmware-internal units.
 * Offline joints have kp[i]=kd[i]=NaN and `online` bit i clear.
 * @param kp,kd Caller arrays of at least 20 floats; offline joints = NaN.
 * @param online Bitmap out-param; bit i set = joint i present. Use WUJI_JOINT_ONLINE(*online, i).
 */
WujiStatus wuji_hand_2_get_all_mit_params(struct WujiDevice *dev,
                                          float *kp,
                                          float *kd,
                                          uint32_t *online);

/**
 * @brief Count joints currently online.
 *
 * The count is the device's heartbeat result, taken from the latest frame of
 * the `diagnostics` stream. Before the first frame of a connection, while the
 * device's diagnostics frames are not arriving, and on firmware that does not
 * provide device diagnostics, it is the number of joints that answered
 * recently in the communication diagnostics. Fails once the device is
 * disconnected.
 * @param out Output: number of joints online (0..20).
 */
WujiStatus wuji_hand_2_online_joints_count(struct WujiDevice *dev, uint8_t *out);

/**
 * @brief Read one joint's current fault code (blocking).
 *
 * Mirrors Python `hand.joint(k).error_code().get()`: one GET against the
 * joint, so the value is the joint's fault code at the time of the call.
 * Warning-level codes are included.
 *
 * @param dev          Non-NULL WujiHand2 device handle.
 * @param joint_index  Flat joint index (0..=19), the same subscript used by
 *                     command arrays and `wuji_hand_2_joint_label`.
 * @param out          Non-NULL; receives the fault code on success, untouched
 *                     on error. `0` means no active fault; pass any other
 *                     value to `wuji_hand_2_describe_error` for its meaning.
 * @return `WUJI_STATUS_OK` on success; `WUJI_STATUS_ERR_INVALID_ARG` for a
 *   NULL `dev` / `out` or an index outside 0..=19; another error status when
 *   the joint does not answer (message in `wuji_last_error`).
 */
WujiStatus wuji_hand_2_get_joint_error_code(struct WujiDevice *dev,
                                            uint8_t joint_index,
                                            uint16_t *out);

/**
 * @brief Export the device's on-flash log history to a JSONL file.
 *
 * Mirrors Python `WujiHand2.export_flash_logs()`. Blocking: pulls the
 * whole log ring, decodes each frame, and writes one JSON object per line
 * (`timestamp_ms` / `level` / `target` / `message`). No firmware ELF needed.
 *
 * Wuji Hand 2 only — the flash log resources are registered by that
 * firmware alone, so other devices, and firmware that keeps no on-flash
 * log, return `WUJI_STATUS_ERR_UNSUPPORTED`.
 * `WUJI_STATUS_ERR_TIMEOUT` covers both a log ring that kept being
 * overwritten and another export already running on the device;
 * `wuji_last_error()` says which.
 *
 * Detecting that second export needs device firmware v2.6.0 or later.
 * Earlier firmware exports just as well on its own, but cannot report a
 * simultaneous export of the same device, so run exports one at a time
 * against those devices.
 *
 * Each call performs a full export and writes a new file, so there is
 * deliberately no "query the size first" call pattern here — one call returns
 * both the path and the frame count.
 *
 * @param dev Non-NULL Wuji Hand 2 device handle returned by `wuji_connect`.
 * @param out_dir Target directory, or NULL for the default `~/.wuji/logs`
 *   (alongside the SDK's own logs; export files carry a `flash_` prefix).
 * @param out Non-NULL; filled on success, left untouched on error.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 * @note On success, release `out` with `wuji_hand_2_flash_log_export_free`.
 */
WujiStatus wuji_hand_2_export_flash_logs(struct WujiDevice *dev,
                                         const char *out_dir,
                                         struct WujiFlashLogExport *out);

/**
 * @brief Release a `WujiFlashLogExport` filled by `wuji_hand_2_export_flash_logs`.
 *
 * @param out Result to release, or NULL.
 * @note NULL-safe and idempotent: the freed pointer is reset to NULL, so a
 *   second call on the same struct is harmless.
 */
void wuji_hand_2_flash_log_export_free(struct WujiFlashLogExport *out);

/**
 * @brief Open a joint-command publisher on a WujiHand2 device.
 * @param dev Non-NULL device handle returned by `wuji_connect`.
 * @param out_pub Receives an opaque handle; close with `wuji_joint_command_publisher_close`.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 */
WujiStatus wuji_hand_2_joint_command_publish(struct WujiDevice *dev,
                                             struct WujiJointCommandPublisher **out_pub);

/**
 * @brief Send a command for all 20 joints (AoS).
 *
 * Reads exactly 20 `WujiJointCommand` elements (position + velocity + effort
 * each) and publishes them; the sequence number is auto-incremented.
 * `{0, 0, 0}` is a valid zero target, not a skipped joint. In MIT mode all three
 * fields take effect. In position mode only `position` takes effect; a nonzero
 * `velocity` or `effort` is still sent and ignored by the firmware, and the SDK
 * may log a warning.
 *
 * @param pubh Non-NULL publisher handle returned by `wuji_hand_2_joint_command_publish`.
 * @param cmds Non-NULL pointer to exactly 20 `WujiJointCommand` elements.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 */
WujiStatus wuji_joint_command_publisher_send(struct WujiJointCommandPublisher *pubh,
                                             const struct WujiJointCommand *cmds);

/**
 * @brief Close and release a joint-command publisher handle. NULL-safe.
 * @param pubh Publisher handle returned by `wuji_hand_2_joint_command_publish`, or NULL.
 */
void wuji_joint_command_publisher_close(struct WujiJointCommandPublisher *pubh);

/**
 * @brief Open a joint-command publisher on a WujiHand device.
 * @param dev Non-NULL device handle returned by `wuji_connect` or `wuji_hand_connect_sn`.
 * @param out_pub Non-NULL writable pointer that receives an opaque publisher handle.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 * @note Close `*out_pub` with `wuji_hand_joint_command_publisher_close`.
 */
WujiStatus wuji_hand_joint_command_publish(struct WujiDevice *dev,
                                           struct WujiHandJointCommandPublisher **out_pub);

/**
 * @brief Send a command for all 20 joints (AoS). Reads exactly 20 `WujiJointCommand`
 * elements (position + velocity + effort each) and publishes them; the sequence
 * number auto-increments. Use `{0, 0, 0}` for joints you don't want to command.
 * Identical in shape to `wuji_joint_command_publisher_send` (WujiHand2).
 *
 * @param pubh Non-NULL publisher handle returned by `wuji_hand_joint_command_publish`.
 * @param cmds Non-NULL pointer to exactly 20 `WujiJointCommand` elements (finger-major).
 * @return `WUJI_STATUS_OK` on success, or an error status.
 */
WujiStatus wuji_hand_joint_command_publisher_send(struct WujiHandJointCommandPublisher *pubh,
                                                  const struct WujiJointCommand *cmds);

/**
 * @brief Close and release the publisher handle.
 * @param pubh Publisher handle returned by `wuji_hand_joint_command_publish`, or NULL.
 * @note NULL-safe.
 */
void wuji_hand_joint_command_publisher_close(struct WujiHandJointCommandPublisher *pubh);

/**
 * @brief Open a realtime controller on a WujiHand device.
 * @param dev Non-NULL WujiHand device handle. @param filter low-pass cutoff.
 * @param out Non-NULL; receives an opaque handle, release with `wuji_hand_realtime_controller_close`.
 * @return Ok; ErrInvalidArg (NULL dev/out); ErrUnsupported (unsupported build or device);
 *   or an error if a controller at a different cutoff is already active.
 */
WujiStatus wuji_hand_realtime_controller_open(struct WujiDevice *dev,
                                              struct WujiLowPass filter,
                                              struct WujiRealtimeController **out);

/**
 * @brief Write filtered target positions (radians, 20 finger-major floats).
 * @param ctrl Non-NULL handle. @param positions Non-NULL, exactly 20 floats.
 */
WujiStatus wuji_hand_realtime_controller_set_target_position(struct WujiRealtimeController *ctrl,
                                                             const float *positions);

/**
 * @brief Read the controller's cached actual positions into `out[20]` (finger-major).
 */
WujiStatus wuji_hand_realtime_controller_get_actual_position(struct WujiRealtimeController *ctrl,
                                                             float *out);

/**
 * @brief Read the controller's cached actual efforts (amps) into `out[20]` (finger-major).
 *
 * Like `get_actual_position` but returns per-joint effort from the same atomic
 * upstream cache. NULL ctrl/out → ErrInvalidArg; unsupported build → ErrUnsupported.
 */
WujiStatus wuji_hand_realtime_controller_get_actual_effort(struct WujiRealtimeController *ctrl,
                                                           float *out);

/**
 * @brief Close and release the controller handle (detaches on last owner). NULL-safe.
 */
void wuji_hand_realtime_controller_close(struct WujiRealtimeController *ctrl);

/**
 * @brief Return the default connection options.
 *
 * @return A `WujiConnectOptions` value matching the SDK default connection behavior.
 * @note Start from this value before overriding fields, then pass its address to `wuji_connect`.
 */
struct WujiConnectOptions wuji_connect_options_default(void);

/**
 * @brief Deprecated: scan for devices on USB, UDP, and Zenoh.
 *
 * Returns the same devices as `wuji_scan_devices(NULL, ...)` in the
 * `WujiDiscovered` layout, which has no handedness field.
 *
 * @param out Non-NULL writable pointer that receives a device array.
 * @param out_n Non-NULL writable pointer that receives the array length.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 * @note Free `*out` with `wuji_discovered_free(*out, *out_n)`.
 */
WUJI_DEPRECATED("wuji_scan is deprecated and will be removed in 2027.1; use wuji_scan_devices")
WujiStatus wuji_scan(struct WujiDiscovered **out,
                     size_t *out_n);

/**
 * @brief Free a device array returned by `wuji_scan`.
 *
 * @param arr Array pointer returned by `wuji_scan`, or NULL.
 * @param n Array length returned by `wuji_scan`.
 * @note NULL-safe. Arrays returned by `wuji_scan_devices` are freed with
 *       `wuji_discovered_device_free`.
 */
WUJI_DEPRECATED("wuji_discovered_free is deprecated and will be removed in 2027.1; use wuji_discovered_device_free")
void wuji_discovered_free(struct WujiDiscovered *arr,
                          size_t n);

/**
 * @brief Scan for devices on USB, UDP, and Zenoh.
 *
 * @param device_type_or_null NULL to return all devices, or a pointer to one
 *        `WUJI_DEVICE_TYPE_*` value to return only devices of that type
 *        (`WUJI_DEVICE_TYPE_UNKNOWN` returns only devices whose type is unknown).
 * @param out Non-NULL writable pointer that receives a device array.
 * @param out_n Non-NULL writable pointer that receives the array length.
 * @return `WUJI_STATUS_OK` on success, `WUJI_STATUS_ERR_INVALID_ARG` for a NULL
 *         out parameter or an unknown device type value, or another error status.
 * @note Free `*out` with `wuji_discovered_device_free(*out, *out_n)`.
 */
WujiStatus wuji_scan_devices(const uint8_t *device_type_or_null,
                             struct WujiDiscoveredDevice **out,
                             size_t *out_n);

/**
 * @brief Free a device array returned by `wuji_scan_devices`.
 *
 * @param arr Array pointer returned by `wuji_scan_devices`, or NULL.
 * @param n Array length returned by `wuji_scan_devices`.
 * @note NULL-safe.
 */
void wuji_discovered_device_free(struct WujiDiscoveredDevice *arr, size_t n);

/**
 * @brief Connect to a device.
 *
 * For `WUJI_CONNECT_TARGET_KIND_SN` / `_ADDR`, only `kind` and `value` are read.
 * For `WUJI_CONNECT_TARGET_KIND_HANDEDNESS`, `value` must be NULL, `handedness`
 * must be `WUJI_HANDEDNESS_LEFT` or `WUJI_HANDEDNESS_RIGHT`, and `device_type`
 * may be NULL. The SDK scans once and connects to the single matching device;
 * multiple matches return `WUJI_STATUS_ERR_AMBIGUOUS_TARGET` with the candidate
 * serial numbers in the last error message.
 *
 * @param target Non-NULL connect target.
 * @param alias_or_null Non-NULL NUL-terminated device name used for routing.
 * @param opts_or_null Optional connect options; pass NULL for defaults.
 * @param out_dev Non-NULL writable pointer that receives an opaque device handle.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 * @note Release `*out_dev` with `wuji_dev_release`.
 */
WujiStatus wuji_connect(const struct WujiConnectTarget *target,
                        const char *alias_or_null,
                        const struct WujiConnectOptions *opts_or_null,
                        struct WujiDevice **out_dev);

/**
 * @brief Discover and connect to the only available device using default options.
 *
 * @param device_name Non-NULL NUL-terminated UTF-8 routing alias. Must be nonempty
 * and contain neither '.' nor '/'. This alias does not select a device type.
 * @param out_dev Non-NULL writable pointer that receives an owned device handle.
 * Set to NULL on failure.
 * @return `WUJI_STATUS_OK` on success, `WUJI_STATUS_ERR_INVALID_ARG` for invalid
 * arguments, `WUJI_STATUS_ERR_NOT_FOUND` if no device is found, or
 * `WUJI_STATUS_ERR_AMBIGUOUS_TARGET` if multiple devices are found. Connection failures
 * return the corresponding error status. See `wuji_last_error` for details.
 * @note This method does not discover first-generation Wuji Hand devices.
 * Use `wuji_connect` with `WUJI_CONNECT_TARGET_KIND_SN` instead.
 * @note Disconnect with `wuji_dev_disconnect`, then release the handle with
 * `wuji_dev_release`. Releasing a handle alone does not disconnect the device.
 */
WujiStatus wuji_auto_connect(const char *device_name, struct WujiDevice **out_dev);

/**
 * @brief List all global (cross-device) topics.
 *
 * @param out Non-NULL writable pointer that receives a topic array.
 * @param out_n Non-NULL writable pointer that receives the array length.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 * @note Free `*out` with `wuji_topic_array_free(*out, *out_n)`.
 */
WujiStatus wuji_list_global_topics(struct WujiTopic **out, size_t *out_n);

/**
 * @brief Free a topic array returned by topic-listing functions.
 *
 * Also frees the per-entry `path` strings.
 *
 * @param arr Array pointer returned by `wuji_list_global_topics` or `wuji_dev_list_topics`, or NULL.
 * @param n Array length returned by the listing function.
 * @note NULL-safe.
 */
void wuji_topic_array_free(struct WujiTopic *arr,
                           size_t n);

/**
 * @brief Create an offline processing pipeline without connecting to a device.
 * Uses the same hand solver model as realtime IK for the same SN, hand side, and URDF.
 * Submit recorded EMF frames and raw IMU samples serially in recording order.
 * Create a new instance to restart a recording. There is no reset operation.
 * @param sn Non-NULL serial number used to select the device's parameter file.
 * @param hand_side `WUJI_HANDEDNESS_LEFT` or `WUJI_HANDEDNESS_RIGHT`.
 * @param urdf_path Optional URDF file. NULL uses the current SDK user's model,
 *        falling back to the built-in model when no calibrated model is available.
 * @param out_pipeline Receives the owned handle on success, NULL on failure.
 *        Release it with wuji_glove_offline_free.
 * @note If a call returns WUJI_STATUS_ERR_INTERNAL, the instance may stay unusable;
 *       free it and create a new one.
 * @return WUJI_STATUS_OK or an error status. See wuji_last_error().
 */
WujiStatus wuji_glove_offline_create(const char *sn,
                                     int32_t hand_side,
                                     const char *urdf_path,
                                     struct WujiGloveOfflinePipeline **out_pipeline);

/**
 * @brief Free a pipeline handle; NULL is a no-op.
 */
void wuji_glove_offline_free(struct WujiGloveOfflinePipeline *pipeline);

/**
 * @brief Report which URDF the pipeline solved with.
 */
WujiStatus wuji_glove_offline_urdf_source(const struct WujiGloveOfflinePipeline *pipeline,
                                          enum WujiOfflineUrdfSource *out);

/**
 * @brief Query the URDF file path using a caller-owned buffer.
 * Sets non-NULL `needed` to the required size including NUL. For a file path,
 * NULL or undersized `buf` returns `WUJI_STATUS_ERR_BUFFER_TOO_SMALL` without writing.
 * Pass `buf=NULL, buf_len=0` to query the size, then allocate and call again.
 * For the built-in model, returns `WUJI_STATUS_OK` and sets `*needed` to 1,
 * even with no buffer. Writes an empty string only if `buf` has room for NUL.
 */
WujiStatus wuji_glove_offline_urdf_source_path(const struct WujiGloveOfflinePipeline *pipeline,
                                               char *buf,
                                               size_t buf_len,
                                               size_t *needed);

/**
 * @brief Query the serial number the pipeline was created with, using a caller-owned buffer.
 * Sets non-NULL `needed` to the required size including NUL. NULL or undersized
 * `buf` returns `WUJI_STATUS_ERR_BUFFER_TOO_SMALL` without writing.
 * Pass `buf=NULL, buf_len=0` to query the size, then allocate and call again.
 */
WujiStatus wuji_glove_offline_serial_number(const struct WujiGloveOfflinePipeline *pipeline,
                                            char *buf,
                                            size_t buf_len,
                                            size_t *needed);

/**
 * @brief Report the handedness the pipeline was created with.
 * @param out Receives `WUJI_HANDEDNESS_LEFT` or `WUJI_HANDEDNESS_RIGHT`;
 *        the value can be passed back to wuji_glove_offline_create.
 */
WujiStatus wuji_glove_offline_handedness(const struct WujiGloveOfflinePipeline *pipeline,
                                         enum WujiHandedness *out);

/**
 * @brief Solve the joint angles of one recorded EMF frame.
 * @param input Caller-owned, borrowed for this call. `poses` must be non-NULL
 *        and `poses_len` must be 5.
 * @note Success transfers heap-field ownership to `*out`. Release with
 *       `wuji_hand_joint_angles_free` before reusing `out`. Failure leaves `*out` unchanged.
 */
WujiStatus wuji_glove_offline_compute_hand_joint_angles(struct WujiGloveOfflinePipeline *pipeline,
                                                        const struct WujiEmfPoseArray *input,
                                                        struct WujiHandJointAngles *out);

/**
 * @brief Solve the fingertip poses of one recorded EMF frame.
 * @param input Caller-owned, borrowed for this call. `poses` must be non-NULL
 *        and `poses_len` must be 5.
 * @note Success transfers heap-field ownership to `*out`. Release with
 *       `wuji_fingertip_poses_free` before reusing `out`. Failure leaves `*out` unchanged.
 */
WujiStatus wuji_glove_offline_compute_tip_poses(struct WujiGloveOfflinePipeline *pipeline,
                                                const struct WujiEmfPoseArray *input,
                                                struct WujiFingertipPoses *out);

/**
 * @brief Solve fingertip poses and their IK position residuals (meters) for one recorded EMF frame.
 * @param input Caller-owned, borrowed for this call. `poses` must be non-NULL
 *        and `poses_len` must be 5.
 * @note Success transfers heap-field ownership to `*out`. Release with
 *       `wuji_fingertip_poses_v2_free` before reusing `out`. Failure leaves `*out` unchanged.
 */
WujiStatus wuji_glove_offline_compute_tip_poses_v2(struct WujiGloveOfflinePipeline *pipeline,
                                                   const struct WujiEmfPoseArray *input,
                                                   struct WujiFingertipPosesV2 *out);

/**
 * @brief Solve the hand skeleton of one recorded EMF frame.
 * @param input Caller-owned, borrowed for this call. `poses` must be non-NULL
 *        and `poses_len` must be 5.
 * @note Success transfers heap-field ownership to `*out`. Release with
 *       `wuji_hand_skeleton_free` before reusing `out`. Failure leaves `*out` unchanged.
 */
WujiStatus wuji_glove_offline_compute_hand_skeleton(struct WujiGloveOfflinePipeline *pipeline,
                                                    const struct WujiEmfPoseArray *input,
                                                    struct WujiHandSkeleton *out);

/**
 * @brief Fuse one raw palm IMU sample.
 * `orientation_covariance[0] == -1.0` marks a raw sample; the fused output
 * carries `0.0`.
 * @note `*out` has no heap fields; nothing to free.
 */
WujiStatus wuji_glove_offline_compute_imu_data_palm(struct WujiGloveOfflinePipeline *pipeline,
                                                    const struct WujiImuData *input,
                                                    struct WujiImuData *out);

/**
 * @brief Fuse one raw thumb IMU sample. See wuji_glove_offline_compute_imu_data_palm.
 */
WujiStatus wuji_glove_offline_compute_imu_data_thumb(struct WujiGloveOfflinePipeline *pipeline,
                                                     const struct WujiImuData *input,
                                                     struct WujiImuData *out);

/**
 * @brief Fuse one raw index IMU sample. See wuji_glove_offline_compute_imu_data_palm.
 */
WujiStatus wuji_glove_offline_compute_imu_data_index(struct WujiGloveOfflinePipeline *pipeline,
                                                     const struct WujiImuData *input,
                                                     struct WujiImuData *out);

/**
 * @brief Fuse one raw middle IMU sample. See wuji_glove_offline_compute_imu_data_palm.
 */
WujiStatus wuji_glove_offline_compute_imu_data_middle(struct WujiGloveOfflinePipeline *pipeline,
                                                      const struct WujiImuData *input,
                                                      struct WujiImuData *out);

/**
 * @brief Fuse one raw ring IMU sample. See wuji_glove_offline_compute_imu_data_palm.
 */
WujiStatus wuji_glove_offline_compute_imu_data_ring(struct WujiGloveOfflinePipeline *pipeline,
                                                    const struct WujiImuData *input,
                                                    struct WujiImuData *out);

/**
 * @brief Fuse one raw pinky IMU sample. See wuji_glove_offline_compute_imu_data_palm.
 */
WujiStatus wuji_glove_offline_compute_imu_data_pinky(struct WujiGloveOfflinePipeline *pipeline,
                                                     const struct WujiImuData *input,
                                                     struct WujiImuData *out);

/**
 * @brief Free the heap fields of a `WujiHandJointAngles` filled by
 *        wuji_glove_offline_compute_hand_joint_angles; NULL-safe and idempotent.
 * @note Do not pass subscription callback data. It is borrowed and valid only
 *       during the callback.
 */
void wuji_hand_joint_angles_free(struct WujiHandJointAngles *out);

/**
 * @brief Free the heap fields returned by wuji_glove_offline_compute_tip_poses.
 * NULL-safe and idempotent. Do not pass borrowed subscription callback data.
 */
void wuji_fingertip_poses_free(struct WujiFingertipPoses *out);

/**
 * @brief Free the heap fields returned by wuji_glove_offline_compute_tip_poses_v2.
 * NULL-safe and idempotent. Do not pass borrowed subscription callback data.
 */
void wuji_fingertip_poses_v2_free(struct WujiFingertipPosesV2 *out);

/**
 * @brief Free the heap fields returned by wuji_glove_offline_compute_hand_skeleton.
 * NULL-safe and idempotent. Do not pass borrowed subscription callback data.
 */
void wuji_hand_skeleton_free(struct WujiHandSkeleton *out);

/**
 * @brief Open a publisher for the given topic path on a device.
 *
 * @param dev Non-NULL device handle returned by `wuji_connect`.
 * @param path Non-NULL NUL-terminated topic path.
 * @param out_pub Non-NULL writable pointer that receives an opaque publisher handle.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 * @note Close `*out_pub` with `wuji_pub_close`.
 */
WujiStatus wuji_pub_open(struct WujiDevice *dev, const char *path, struct WujiPub **out_pub);

/**
 * @brief Send raw bytes on an open publisher.
 *
 * `buf` must contain the raw protocol byte representation expected by the
 * path bound at `wuji_pub_open`.
 *
 * @param pubh Non-NULL publisher handle returned by `wuji_pub_open`.
 * @param buf Pointer to `len` payload bytes. May be NULL only when `len == 0`.
 * @param len Number of bytes available at `buf`.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 */
WujiStatus wuji_pub_send(struct WujiPub *pubh, const uint8_t *buf, size_t len);

/**
 * @brief Close and release a publisher handle.
 *
 * @param pubh Publisher handle returned by `wuji_pub_open`, or NULL.
 * @note NULL-safe.
 */
void wuji_pub_close(struct WujiPub *pubh);

/**
 * @brief Create a recorder configuration. NULL options select LZ4 / 4 MiB.
 * @param out_recorder Receives an owned handle, initialized to NULL on error.
 * @note Free with wuji_topic_recorder_free. Synchronize all raw handle frees.
 */
WujiStatus wuji_topic_recorder_create(const struct WujiRecordingOptions *options,
                                      struct WujiTopicRecorder **out_recorder);

/**
 * @brief Register a public SUB topic. Does not consume an existing subscription.
 * @param dev Device handle, or NULL for global-only lookup.
 * @param topic_path Nonempty UTF-8 topic path, without a device prefix.
 * @note Global channels have no device prefix and duplicate channels are rejected.
 * Device serial metadata is copied, so dev may be released after registration.
 */
WujiStatus wuji_topic_recorder_record(struct WujiTopicRecorder *recorder,
                                      struct WujiDevice *dev,
                                      const char *topic_path);

/**
 * @brief Start an independent recording using a snapshot of registered channels.
 * @param output_path UTF-8 filename. Existing files are overwritten. Parent
 * directories are not created. Never share a path between active recordings.
 * @param out_handle Owned session handle, initialized to NULL on failure.
 * @note Failed starts may leave an incomplete file. Release with
 * wuji_recording_handle_free. Freeing the recorder does not stop this session.
 * Joint-state recordings automatically add a ControlModeTimelineV1 JSON channel
 * at <joint-state topic>/control_mode, counted in the summary, so replay can
 * tell MIT effort (A) from MIT_V2 and Position effort (N·m). It holds 5 Hz
 * `snapshot` messages with flat-20 `modes` and `effort_units` arrays, and
 * `write_started`, `write_succeeded`, `write_failed` or `write_aborted` messages
 * around SDK mode writes. Timestamps are host UNIX nanoseconds, comparable with
 * the MCAP log time. Assign a unit to a joint-state frame only when the snapshots
 * before and after it agree and no write message lies between them; otherwise
 * treat the unit as unknown.
 * Can be called from a topic subscription callback.
 */
WujiStatus wuji_topic_recorder_start(struct WujiTopicRecorder *recorder,
                                     const char *output_path,
                                     struct WujiRecordingHandle **out_handle);

/**
 * @brief Free recorder configuration. Does not affect active recordings.
 */
void wuji_topic_recorder_free(struct WujiTopicRecorder *recorder);

/**
 * @brief Pause synchronously. Returns after recording is paused.
 * Same-state requests succeed. Forbidden from a same-session callback.
 */
WujiStatus wuji_recording_handle_pause(struct WujiRecordingHandle *handle);

/**
 * @brief Resume synchronously. Paused-period frames are not replayed.
 */
WujiStatus wuji_recording_handle_resume(struct WujiRecordingHandle *handle);

/**
 * @brief Stop once, finish and flush the file, and wait for all tasks and
 * callbacks. Does not free the handle or application-owned monitor handles.
 * @param out_summary Writable zero-initialized result. Remains all-zero on
 * failure. On success release nested storage with wuji_recording_summary_free.
 * @note Explicit stop reports errors through status and wuji_last_error.
 * Forbidden from any recording callback. The session remains valid on rejection.
 */
WujiStatus wuji_recording_handle_stop(struct WujiRecordingHandle *handle,
                                      struct WujiRecordingSummary *out_summary);

/**
 * @brief Free the session, synchronously stopping it if active. NULL is safe.
 * Implicit stop errors are logged. Use explicit stop to inspect the result.
 * After return no session callback can access user_data. Monitor handles must
 * still be closed. Never free concurrently with any call using this address.
 * Calls from any recording callback are rejected without consuming the handle.
 */
void wuji_recording_handle_free(struct WujiRecordingHandle *handle);

/**
 * @brief Deep-free an SDK-owned summary and clear it. NULL / cleared is safe.
 * Do not free the stack object itself or pass callback-borrowed payloads here.
 */
void wuji_recording_summary_free(struct WujiRecordingSummary *summary);

/**
 * @brief Observe the latest recording status on a dedicated SDK thread.
 * The initial snapshot may arrive before this function returns. user_data
 * must remain valid until close or session stop/free returns.
 * @param out_sub Owned monitor handle. Close even after session stop/free.
 */
WujiStatus wuji_recording_handle_watch_status(struct WujiRecordingHandle *handle,
                                              WujiRecordingStatusCallback cb,
                                              void *user_data,
                                              struct WujiRecordingSubscription **out_sub);

/**
 * @brief Observe quality metrics, including borrowed per-channel health.
 * Latest-value updates may be coalesced. See watch_status for thread lifetime.
 */
WujiStatus wuji_recording_handle_watch_metrics(struct WujiRecordingHandle *handle,
                                               WujiRecordingMetricsCallback cb,
                                               void *user_data,
                                               struct WujiRecordingSubscription **out_sub);

/**
 * @brief Observe quality alerts emitted after registration. LAG reports the
 * number of lost alerts. Stop failures are ERROR, not quality alerts.
 */
WujiStatus wuji_recording_handle_watch_alerts(struct WujiRecordingHandle *handle,
                                              WujiRecordingAlertCallback cb,
                                              void *user_data,
                                              struct WujiRecordingSubscription **out_sub);

/**
 * @brief Silently close, wait for callbacks to exit, and free a monitor.
 * NULL is safe. Do not call from any recording callback or concurrently with
 * calls using this raw monitor address. On rejection the handle stays valid.
 */
WujiStatus wuji_recording_subscription_close(struct WujiRecordingSubscription *sub);

/**
 * @brief Create a retargeting session for a hand model (builtin tuning config).
 * @param model Which hand model to target: a `WUJI_HAND_MODEL_*` constant.
 *        Unknown values are rejected with WUJI_STATUS_ERR_INVALID_ARG.
 * @param side Handedness: a `WUJI_HANDEDNESS_*` constant. Unknown values are
 *        rejected with WUJI_STATUS_ERR_INVALID_ARG.
 * @param out_session Receives the new session handle; free with
 *        wuji_retarget_session_free.
 */
WujiStatus wuji_retarget_session_create(int32_t model,
                                        int32_t side,
                                        struct WujiRetargetSession **out_session);

/**
 * @brief Retarget one frame.
 * @param session Session handle from wuji_retarget_session_create.
 * @param keypoints 63 floats (21×3, row-major xyz, MediaPipe landmark order).
 * @param qpos_out 20 floats, joint angles (radians) in firmware order.
 */
WujiStatus wuji_retarget_session_step(struct WujiRetargetSession *session,
                                      const float *keypoints,
                                      float *qpos_out);

/**
 * @brief Reset warm-start and filter state (e.g. after a tracking gap).
 * @param session Session handle from wuji_retarget_session_create.
 */
WujiStatus wuji_retarget_session_reset(struct WujiRetargetSession *session);

/**
 * @brief Free a session handle. Safe to call with NULL (no-op).
 * @param session Session handle from wuji_retarget_session_create, or NULL.
 */
void wuji_retarget_session_free(struct WujiRetargetSession *session);

/**
 * @brief Open a subscription to any topic.
 *
 * The SDK uses the topic registry to determine which backend to use:
 * - If `dev` is non-NULL and `path` is in that device's topic table
 *   → device subscribe.
 * - If `path` is in the global topic registry (e.g. `tf_static`, cross-device
 *   aggregated streams) → global subscribe; `dev` is ignored in this case.
 * - Otherwise → `WUJI_STATUS_ERR_NOT_FOUND` with a clear last_error message.
 *
 * `dev` may be NULL when subscribing to a global topic from a context that
 * doesn't hold a device handle (e.g. a monitor that just wants `tf_static`).
 *
 * On success, `*out_sub` receives an opaque handle that must be freed with
 * `wuji_sub_close`. The callback will be invoked from the worker thread for
 * every frame, every lag event, and once with `kind` equal to either
 * `WUJI_FRAME_KIND_END` or `WUJI_FRAME_KIND_ERROR` to signal termination.
 *
 * @param dev Device handle returned by `wuji_connect`, or NULL for global-only lookup.
 * @param path Non-NULL NUL-terminated topic path.
 * @param cb Non-NULL callback invoked from the subscription worker thread.
 * @param user_data Opaque caller pointer stored verbatim and passed to `cb`; may be NULL.
 * @param out_sub Non-NULL writable pointer that receives an opaque subscription handle.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 * @note Close `*out_sub` with `wuji_sub_close`.
 */
WujiStatus wuji_sub_open(struct WujiDevice *dev,
                         const char *path,
                         WujiSubCallback cb,
                         void *user_data,
                         struct WujiSub **out_sub);

/**
 * @brief Close a subscription, signalling the worker to exit and joining the thread.
 *
 * The callback will receive one final invocation with `kind` equal to
 * `WUJI_FRAME_KIND_END` before the worker terminates (unless the source
 * already emitted `WUJI_FRAME_KIND_ERROR` or `WUJI_FRAME_KIND_END`). After
 * this call returns, the callback will never fire again.
 *
 * @param sub Subscription handle returned by `wuji_sub_open`, or NULL.
 * @note NULL-safe.
 */
void wuji_sub_close(struct WujiSub *sub);

/**
 * @brief Set the device push rate (samples per second) of a subscribed stream.
 *
 * Only streams produced directly by the device support rate control. Derived
 * streams follow their source automatically, while global topics such as
 * `tf_static` are aggregated by the SDK. Calling this function on either returns
 * `WUJI_STATUS_ERR_UNSUPPORTED`. The device quantizes the request to a supported
 * rate (an integer division of the native rate) and returns the rate it applies.
 * Pass 0 to restore the device default. The rate is shared by all subscribers
 * of the stream (last-writer-wins). It resets to the device default when the
 * last subscription to the stream is closed or the device reconnects.
 *
 * @param sub Subscription handle returned by `wuji_sub_open`.
 * @param frequency_hz Target rate in Hz; 0 = device default full rate.
 * @param out_actual_hz Optional (nullable) pointer receiving the rate the
 *        device actually applied (quantized to a supported rate).
 * @return `WUJI_STATUS_OK` on success; `WUJI_STATUS_ERR_UNSUPPORTED` when the
 *         subscription is a downstream stream or a global topic such as
 *         `tf_static`, or the firmware does not support rate control; another
 *         error status on device or communication failure.
 */
WujiStatus wuji_sub_set_rate(struct WujiSub *sub, uint16_t frequency_hz, uint16_t *out_actual_hz);

/**
 * @brief Run blocking tactile calibration.
 * @note Returns `WUJI_STATUS_ERR_UNSUPPORTED` when this library was built
 * without `model-export`. Callback event pointers are borrowed for the
 * callback duration. On success, release `out` with
 * `wuji_tactile_calibration_summary_free`.
 * @note `timeout_s` is COOPERATIVE. On timeout the calibration is cancelled,
 * but this function first waits for any in-flight collect/train work and any
 * in-flight prompt/feedback callback to finish before returning. This
 * guarantees no callback is ever invoked after this function returns, so the
 * pointers you pass as `feedback_userdata`/`prompt_userdata` stay valid for
 * the whole call. The corollary: if your `on_pose_prompt` callback blocks
 * indefinitely (e.g. waiting on console input), the timeout cannot force it to
 * return and this call will wait for it.
 */
WujiStatus wuji_glove_calibrate_tactile_blocking(struct WujiDevice *dev,
                                                 const struct WujiTactileCalibrationOptions *options,
                                                 const struct WujiTactileCalibrationCallbacks *callbacks,
                                                 struct WujiTactileCalibrationSummary *out);

/**
 * @brief Free fields produced by `wuji_glove_calibrate_tactile_blocking`.
 * @note NULL-safe; does not free the `summary` struct itself.
 */
void wuji_tactile_calibration_summary_free(struct WujiTactileCalibrationSummary *summary);

/**
 * @brief Create an SDK user.
 *
 * @param display_name Non-NULL UTF-8 display name, unique in the local SDK registry.
 * @param description Optional UTF-8 description, or NULL.
 * @param external_id Optional caller-owned stable user id, or NULL; non-empty values are unique.
 * @param out_user Non-NULL; receives SDK-allocated strings on success.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 * @note Release internal strings with `wuji_user_info_free(out_user)`.
 */
WujiStatus wuji_create_user(const char *display_name,
                            const char *description,
                            const char *external_id,
                            struct WujiUserInfo *out_user);

/**
 * @brief List SDK users.
 *
 * @param out_users Non-NULL; receives a heap-allocated array.
 * @param out_len Non-NULL; receives the array length.
 * @return `WUJI_STATUS_OK` on success, or an error status.
 * @note Free with `wuji_user_info_array_free(*out_users, *out_len)`.
 */
WujiStatus wuji_list_users(struct WujiUserInfo **out_users, size_t *out_len);

/**
 * @brief Get the current SDK user.
 */
WujiStatus wuji_current_user(struct WujiUserInfo *out_user);

/**
 * @brief Switch the current SDK user and reload connected device parameter stores.
 */
WujiStatus wuji_switch_user(const char *user_id, struct WujiUserInfo *out_user);

/**
 * @brief Switch to the default SDK user.
 */
WujiStatus wuji_switch_to_default_user(struct WujiUserInfo *out_user);

/**
 * @brief Update an SDK user.
 */
WujiStatus wuji_update_user(const char *user_id,
                            const struct WujiUserUpdate *update,
                            struct WujiUserInfo *out_user);

/**
 * @brief Delete an SDK user.
 */
WujiStatus wuji_delete_user(const char *user_id);

/**
 * @brief Free internal strings held by a `WujiUserInfo`.
 *
 * @param user Pointer to a struct filled by a user API, or NULL.
 * @note NULL-safe. Frees only internal strings, not the struct allocation itself.
 */
void wuji_user_info_free(struct WujiUserInfo *user);

/**
 * @brief Free a user array returned by `wuji_list_users`.
 *
 * @param users Array pointer returned by `wuji_list_users`, or NULL.
 * @param len Array length returned by `wuji_list_users`.
 * @note NULL-safe.
 */
void wuji_user_info_array_free(struct WujiUserInfo *users, size_t len);

/**
 * @brief Export all of an SDK user's data into a portable zip bundle.
 *
 * Writes everything the user owns (hand models plus the tactile model and its
 * latest complete calibration run). Pass `user_id = ""` for the default user.
 *
 * @param user_id NUL-terminated UTF-8 SDK user id (`""` = default user).
 * @param out_zip_path NUL-terminated UTF-8 output path; must end in `.zip`.
 * @return WUJI_STATUS_OK on success; see wuji_last_error() on failure.
 */
WujiStatus wuji_user_data_export(const char *user_id, const char *out_zip_path);

/**
 * @brief Validate a user data bundle without importing it.
 *
 * Runs the full validation (zip-slip, size limits, sha256, bag contract, owner
 * id) and returns OK if the bundle is importable. Nothing is written.
 *
 * @param zip_path NUL-terminated UTF-8 path to a bundle zip.
 * @return WUJI_STATUS_OK if importable; see wuji_last_error() on failure.
 */
WujiStatus wuji_user_data_preview(const char *zip_path);

/**
 * @brief Import a user data bundle, restoring it to the bundle's owner user.
 *
 * Creates the owner SDK user if it does not exist, then writes every present
 * component, overwriting any existing files for that user. The current user is
 * not switched. Fails without writing anything if validation fails.
 *
 * @param zip_path NUL-terminated UTF-8 path to a bundle zip.
 * @return WUJI_STATUS_OK on success; see wuji_last_error() on failure.
 */
WujiStatus wuji_user_data_import(const char *zip_path);

#ifdef __cplusplus
}  // extern "C"
#endif  // __cplusplus

#endif  /* WUJI_SDK_H */
