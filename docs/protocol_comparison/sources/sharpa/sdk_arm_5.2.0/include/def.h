
/**
 * @file def.h
 * @brief class definitions used by other headers
 */

#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include <memory>

#include "tensor.h"

namespace sharpa {
namespace tactile {

/** Availability/lifecycle of an acquisition timestamp. */
enum class FrameTimeState : uint8_t {
    UNSUPPORTED = 0,
    INVALID = 1,
    ACQUIRING = 2,
    VALID = 3,
    STALE = 4,
};

/** End-to-end error class, including capture-to-stamp and clock-alignment error. */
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

/**
 * Time metadata for one frame. Receive timestamps describe reception, not
 * acquisition. Use acquisition values only when their state is VALID or STALE,
 * and check accuracy. Other states leave the corresponding value unspecified.
 */
struct FrameTimeV1 {
    uint64_t host_recv_mono_us = 0;
        // Host CLOCK_MONOTONIC at complete-frame reception, in microseconds.
    uint64_t host_recv_wall_us = 0;
        // Host CLOCK_REALTIME near reception, in Unix microseconds; for logging.
    uint64_t acquire_host_mono_us = 0;
        // Acquisition mapped into Host CLOCK_MONOTONIC, in microseconds.
    uint64_t acquire_hand_wall_us = 0;
        // Acquisition in Hand UTC wall time, in Unix microseconds.
    uint8_t wall_generation = 0;
        // Wall continuity generation, modulo 256; not a configuration version.
    FrameTimeState host_mono_state = FrameTimeState::UNSUPPORTED;
    FrameTimeState hand_wall_state = FrameTimeState::UNSUPPORTED;
    TimeAccuracyClass host_mono_accuracy = TimeAccuracyClass::INVALID;
    TimeAccuracyClass hand_wall_accuracy = TimeAccuracyClass::INVALID;
};

/**
 * @brief One IMU stream sample, exactly matching the on-wire payload layout.
 *
 * IMU frames (channel 12 = right, 13 = left) carry a tightly packed array of
 * these samples. The frame's content["IMU"] block holds the raw bytes; the
 * consumer reinterprets them as ImuStreamSample and iterates
 * count = block->nbytes() / sizeof(ImuStreamSample).
 */
#pragma pack(push, 1)
struct ImuStreamSample {
    uint64_t timestamp_ns;
    float    accel_mps2[3];
    float    gyro_rads[3];
    float    temperature_c;
};
#pragma pack(pop)

/**
 * @brief base class of Logger, for user to implement custom Loggers 
 */
class LoggerBase {
public:
    /**
     * @brief for logging debug messages
     * @param msg message
     */
    virtual void debug(const std::string &msg) = 0;
    /**
     * @brief for logging info messages
     * @param msg message
     */
    virtual void info(const std::string &msg) = 0;
    /**
     * @brief for logging warn messages
     * @param msg message
     */
    virtual void warn(const std::string &msg) = 0;
    /**
     * @brief for logging error messages
     * @param msg message
     */
    virtual void error(const std::string &msg) = 0;

    /**
     * @brief for destructing LoggerBase
     */
    virtual ~LoggerBase() = default;
};

/**
 * @brief tactile data frame
 */
struct Frame {
    /** pointer of data frame */
    using Ptr = std::shared_ptr<Frame>;
    /** frame id, unique and increasing for each tactile sensor
     * (reset by next hardware restart)
     * (as 32-bit integer, it may overflow)
     */
    int frame_id = 0;
    /** channel, see Touch constructor */
    int channel = -1;
    /** time stamp */
    double ts = 0.0;
    /** Time metadata for this frame. */
    FrameTimeV1 time;
    /**
     * contents
     * key can be ["RAW", "DEFORM", "F6", ...]
     */
    std::map<std::string, DataBlock::Ptr> content;
    bool is_to_infer() const;
    /**
     * copy a frame
     */
    Frame::Ptr copy() const;
};

/**
 * @brief IMU data frame (channel 12 = right, 13 = left)
 */
struct ImuFrame{
    int frame_id = 0;
    /** channel, see Touch constructor */
    int channel = -1;
    /** time stamp */
    double ts = 0.0;
    /** Time metadata for the newest sample in this batch. */
    FrameTimeV1 time;
    /** raw payload block; contiguous, tightly packed ImuStreamSample[size()] */
    DataBlock::Ptr block;

    /** typed view of the samples, or nullptr when empty */
    const ImuStreamSample* data() const {
        return block ? reinterpret_cast<const ImuStreamSample*>(block->data())
                     : nullptr;
    }
    /** number of ImuStreamSample in this frame */
    size_t size() const {
        return block ? block->nbytes() / sizeof(ImuStreamSample) : 0;
    }
};

/**
 * @brief tactile board generation, resolved from the board `wave_tag` string
 *
 * Names follow the board id the firmware reports (Wave01-A4, Wave01-B1,
 * Wave01-SE, Wave02-POC, W02_A1.0), so they stay recognisable against the hardware.
 */
enum class TACTILE_TAG{
    WAVE_HA4=0,
    WAVE_HB1=1,
    WAVE_SE=2,
    WAVE02_POC=3,
    WAVE02_A10=4,
};

/**
 * @brief fingertip elastomer generation of one channel
 *
 * Resolved from the board `wave_tag` plus, for wave-01, the fingertip
 * `elastomer_version` (part number). Wave02 A10 also validates its part number.
 * WAVESE and WAVE02_POC are decided by the board tag alone.
 */
enum class FingertipType {
    UNKNOWN = 0,
    WAVE00 = 1,
    WAVE01_10 = 2,
    WAVE01_12 = 3,
    WAVE01_13 = 4,
    WAVESE = 5,
    WAVE02_POC = 6,
    WAVE02_A10 = 7,
    WAVE01_13_2 = 8,
};

// Base coordinate frame each eskin point is expressed in. Names match the URDF
// link names (see right_sharpa_wave.urdf). The right- and left-hand blocks share
// the same order; the left value is always the right value plus kEskinBaseHandStride.
enum class ESKIN_BASE_COORDINATE {
    RIGHT_PINKY_PP=0,
    RIGHT_PINKY_MP=1,
    RIGHT_RING_PP=2,
    RIGHT_RING_MP=3,
    RIGHT_MIDDLE_PP=4,
    RIGHT_MIDDLE_MP=5,
    RIGHT_INDEX_PP=6,
    RIGHT_INDEX_MP=7,
    RIGHT_THUMB_PP=8,
    RIGHT_THUMB_MC=9,
    RIGHT_HAND_C_MC=10,
    RIGHT_PINKY_MC=11,

    LEFT_PINKY_PP=12,
    LEFT_PINKY_MP=13,
    LEFT_RING_PP=14,
    LEFT_RING_MP=15,
    LEFT_MIDDLE_PP=16,
    LEFT_MIDDLE_MP=17,
    LEFT_INDEX_PP=18,
    LEFT_INDEX_MP=19,
    LEFT_THUMB_PP=20,
    LEFT_THUMB_MC=21,
    LEFT_HAND_C_MC=22,
    LEFT_PINKY_MC=23,
};
// Offset from a right-hand base value to its left-hand counterpart.
constexpr int kEskinBaseHandStride = 12;
struct EskinCoordinate {
    ESKIN_BASE_COORDINATE base;
    float x;
    float y;
    float z;
};

enum class TACTILE_ERROR_CODE {
    NO_ERROR = 0,
    HOST_IP_INVALID = 1,
    HOST_PORT_OCCUPIED = 2,
    HOST_LISTEN_FAULT = 3,
    TACCTILE_SDK_ALREADY_RUN = 4,
    TCP_CONNECT_FAILED = 6,
    ERROR_CODE_RESERVED = 5,
    TCP_SYSTEM_ERROR = 7,
    TCP_RECV_ERROR = 8,
    TCP_SEND_ERROR = 9,
    TCP_MSG_PARSE_FALSE = 10,
    CMD_EXEC_ERROR = 11,
    BOARD_CFG_KEY_NOT_EXIST = 12,
    BOARD_IP_NOT_CONFIGURED = 13,
    BOARD_CHANNEL_CONFLICT = 14,
    TCP_FIRMWARE_MISMATCH_ERROR = 15,
    TCP_FINGERTIP_ERROR = 16,           //deprecated
    FIRMWARE_MISMATCH = 17,
    UNKNOWN_WAVE_TAG = 18,
    UNKNOWN_ELASTOMER_VERSION = 19,
    UNKNOWN_WAVE_CHANNEL = 20,
    UNSUPPORTED_CONFIGURATION = 21,
    SDK_NOT_INITIALIZED = 22,
    BOARD_IP_INVALID = 23,
    UNKNOWN_ERROR = 100,
};

}
}
