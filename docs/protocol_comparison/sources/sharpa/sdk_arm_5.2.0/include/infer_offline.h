
/**
 * @file infer_offline.h
 * @brief Class OfflineStream: host-side offline inference over a recorded, temporally continuous raw stream 
 * @brief Class InferOffline: host-side offline inference over a single image pair
 */

 #pragma once

 #include <cstdint>
 #include <memory>
 #include <string>
 
 #include "def.h"
 
 
 namespace sharpa {
 namespace tactile {
 
/**
 * @brief configuration of an OfflineStream or InferOffline
 */
struct OfflineSetting {
    /** elastomer generation of the recorded fingertip (see FingertipType). Selects
     *  the wave-00, wave-01, wave02-poc, or WAVE02_A10 model and its input metadata. Must match
     *  the hardware the data came from. The generation, channel and model type also
     *  select the force coefficient. Unsupported finger combinations (e.g. 1.3.2
     *  thumbs) are rejected before inference. WAVESE has no host-side inference model. */
    FingertipType fingertip{FingertipType::WAVE01_12};
 
     /** channel the recording came from, 0-9 (0-4 right hand little finger to thumb,
      *  5-9 the same on the left hand). A stream replays one channel, and the frames
      *  it returns carry this value. Channels 4 and 9 are the thumbs, which is how
     *  the finger_type input and finger-specific force coefficient are decided. */
     int channel{0};
 
     /** frame rate the data was captured at. Frames are stamped 1/fps apart starting
      *  from the wall time of the first push(), so drift detection sees the timeline
      *  of the recording no matter how fast the replay actually runs. */
     double fps{30.0};
 
    /** Select the distributed-force model (DEFORM3 + DIST_FORCE) for wave-01.
     *  Must be true for wave02-poc and WAVE02_A10, and false for wave-00. */
     bool use_dist_force_model{false};
  
     /** post-processing threads. Keep 1 unless you know what you are doing: more
      *  threads let output frames finish out of order, so fetch() no longer
      *  returns them in push() order. */
     int num_worker{1};
 };
 
 /**
  * @brief replays a recorded raw stream through the normal host inference pipeline
  *
  * Unlike InferOffline, which infers one isolated image pair at a time, this
  * assumes the frames are temporally continuous, so the whole online pipeline
  * applies: the first frame becomes the reference image, drift re-calibration,
  * offsets and NMS/contact filtering run exactly as they do live.
  *
  * Misuse throws std::runtime_error rather than returning a code: offline the caller
  * owns the data and the configuration, so a bad channel or a wrongly sized image is
  * a bug in the calling code, not a condition to recover from.
  *
  * Typical use:
  * @code
 * OfflineStream s({.fingertip = FingertipType::WAVE01_13});
  * s.start();
  * for (size_t i = 0; i < n; ++i) {
  *     s.push(imgs[i], 240 * 320, int(i));
  *     if (auto f = s.fetch(0.05)) use(f);
  * }
  * while (auto f = s.fetch(0.05)) use(f);   // drain before stopping
  * s.stop();
  * @endcode
  */
 class OfflineStream {
 public:
     /** construct without touching the model; nothing heavy happens until start() */
     explicit OfflineStream(const OfflineSetting& setting);
     /** A nonempty fingertip part number overrides the internal setting's fingertip.
      * Unknown part numbers and channel/finger mismatches throw during construction.
      * Empty is equivalent to the one-argument constructor. The caller's setting
      * is not modified. Wave02 A10 uses the same prefix matching as live devices. */
     OfflineStream(const OfflineSetting& setting, const std::string& elastomer_version);
     ~OfflineStream();
 
     /**
      * replace the configuration, which also drops the engine and with it the
      * reference image and the offsets of the previous run. Replaying a sequence
      * from a clean state twice means configure() between the runs, not just
      * stop()/start(). Throws if the stream is running.
      * @param setting new configuration
      */
     void configure(const OfflineSetting& setting);
     /** Same part-number rules as construction. An empty/omitted part number uses
      * setting as supplied, without retaining a previous part-number override.
      * Invalid configurations leave the previous configuration and engine intact. */
     void configure(const OfflineSetting& setting, const std::string& elastomer_version);
 
     /**
      * build the inference engine if needed and start the pipeline. Throws if the
      * stream is already running, if the configured channel is outside 0-9, or if
      * the model cannot be loaded.
      */
     void start();
 
     /**
      * stop the pipeline; frames still queued for output are discarded
      * @return whether the stream was running
      */
     bool stop();
 
     /**
      * @return whether the pipeline is running
      */
     bool is_running() const;
 
     /**
      * submit one raw image, exactly the way Receiver hands a frame to the engine:
      * it returns immediately and uses the fixed maximum queue capacity configured
      * internally. Throws if the stream is not running or the image is not 240 * 320
      * bytes.
      * @param raw grayscale image, 240 * 320 bytes
      * @param size number of bytes, must be 240 * 320
      * @param frame_id id carried through to the output frame
      */
     void push(const uint8_t* raw, int size, int frame_id);
 
     /**
      * @param timeout seconds to wait; 0 polls, negative waits forever
      * @return next inferred frame, or nullptr on timeout
     */
     Frame::Ptr fetch(double timeout);

     /**
      * Mark this stream's next inferred frame for zero calibration. The call is
      * non-blocking; the next frame updates the reference image and offsets as it
      * passes through the normal push/fetch pipeline.
      *
      * Call this only after every frame previously submitted with push() has been
      * returned by fetch(); otherwise an already queued frame may be calibrated.
      * @return whether the stream entered the calibration state
      */
     bool calib_zero_offline();

 private:
     struct Impl;
     std::shared_ptr<Impl> impl_;
 };
 
 /**
  * @brief synchronously infer one isolated reference/realtime image pair
  *
  * Unlike OfflineStream, this class does not retain calibration state between
  * calls. The caller supplies the reference image explicitly, so F6/deformation
  * offsets and temporal drift calibration are not applied.
  */
 class InferOffline {
 public:
     /** resolve the model and initialize a batch-size-one inference engine */
     explicit InferOffline(const OfflineSetting& setting);
     ~InferOffline();

     /**
      * Run inference synchronously for one image pair.
      * @param initial_image reference grayscale image, 240 * 320 bytes
      * @param realtime_image image to infer, 240 * 320 bytes
      * @param size byte size of each image, must be 240 * 320
      * @return inferred frame, or nullptr if the engine returns no outputs
      */
     Frame::Ptr infer(uint8_t* initial_image, uint8_t* realtime_image, int size);

 private:
     struct Impl;
     std::shared_ptr<Impl> impl_;
 };
 
 }  // namespace tactile
 }  // namespace sharpa
