#pragma once

#include "SharpaWaveSDK.h"

#include <opencv2/opencv.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace tactile_sample {

constexpr int kCellH = 240;
constexpr int kRawW = 320;
constexpr int kSquareW = 240;
constexpr int kDeformSeNative = 60;

// Classic resultant: RAW|DEFORM in a 640-wide hand slot (same as old samples)
constexpr int kResultantHandW = 640;
constexpr int kResultantCanvasW = kResultantHandW * 2;  // 1280
constexpr int kResultantCanvasH = kCellH * 5;           // 1200

// Distributed: RAW|DEFORM|DIST_FORCE
constexpr int kDistHandW = kRawW + kSquareW + kSquareW;  // 800
constexpr int kDistCanvasW = kDistHandW * 2;             // 1600
constexpr int kDistCanvasH = kCellH * 5;                 // 1200

inline int display_hand_index(sharpa::HandSide side) {
  return (side == sharpa::HandSide::LEFT) ? 0 : 1;
}

inline void channel_range_for_hand(sharpa::HandSide side, int& start_ch, int& end_ch,
                                   int& display_offset) {
  if (side == sharpa::HandSide::LEFT) {
    start_ch = 5;
    end_ch = 10;
    display_offset = -5;
  } else {
    start_ch = 0;
    end_ch = 5;
    display_offset = 0;
  }
}

inline sharpa::tactile::DataBlock::Ptr find_block(const sharpa::tactile::Frame::Ptr& fr,
                                                  const char* key) {
  if (!fr) return nullptr;
  auto it = fr->content.find(key);
  if (it == fr->content.end()) return nullptr;
  return it->second;
}

inline bool block_nonempty(const sharpa::tactile::DataBlock::Ptr& db) {
  return db && db->data() != nullptr && db->size() > 0;
}

inline std::string detect_content_mode(const sharpa::tactile::Frame::Ptr& fr) {
  if (block_nonempty(find_block(fr, "DEFORM3_SE"))) return "se";
  if (block_nonempty(find_block(fr, "DIST_FORCE"))) return "distributed";
  if (block_nonempty(find_block(fr, "DEFORM3"))) return "distributed";
  return "resultant";
}

inline bool is_distributed_mode(const std::string& mode) {
  return mode == "distributed" || mode == "se";
}

inline cv::Mat to_bgr_tile(const cv::Mat& src, int width, int height) {
  if (src.empty()) return cv::Mat::zeros(height, width, CV_8UC3);
  cv::Mat vis = src;
  if (vis.channels() == 1 && vis.type() != CV_8UC1) {
    double mn = 0, mx = 0;
    cv::minMaxLoc(vis, &mn, &mx);
    cv::Mat f32;
    vis.convertTo(f32, CV_32F);
    f32 -= static_cast<float>(mn);
    if (mx > mn) f32 *= static_cast<float>(255.0 / (mx - mn));
    f32.convertTo(vis, CV_8U);
  } else if (vis.channels() == 3 && vis.type() != CV_8UC3) {
    double mn = 0, mx = 0;
    cv::minMaxLoc(vis.reshape(1), &mn, &mx);
    cv::Mat f32;
    vis.convertTo(f32, CV_32FC3);
    f32 -= static_cast<float>(mn);
    if (mx > mn) f32 *= static_cast<float>(255.0 / (mx - mn));
    f32.convertTo(vis, CV_8UC3);
  }
  if (vis.channels() == 1) {
    cv::cvtColor(vis, vis, cv::COLOR_GRAY2BGR);
  }
  if (vis.rows != height || vis.cols != width) {
    cv::resize(vis, vis, cv::Size(width, height), 0, 0, cv::INTER_NEAREST);
  }
  return vis;
}

inline void put_label(cv::Mat& tile, const std::string& text,
                      const cv::Scalar& color = cv::Scalar(0, 255, 0)) {
  cv::putText(tile, text, cv::Point(5, 20), cv::FONT_HERSHEY_SIMPLEX, 0.5, color, 2);
}

inline bool reshape_u8(const sharpa::tactile::DataBlock::Ptr& db, int h, int w, int c,
                       cv::Mat& out) {
  if (!block_nonempty(db)) return false;
  const size_t expect =
      static_cast<size_t>(h) * static_cast<size_t>(w) * static_cast<size_t>(c);
  if (db->size() != expect || db->nbytes() != expect) return false;
  const int type = (c == 1) ? CV_8UC1 : CV_8UC3;
  out = cv::Mat(h, w, type, const_cast<void*>(db->data())).clone();
  return true;
}

inline bool reshape_f32(const sharpa::tactile::DataBlock::Ptr& db, int h, int w, int c,
                        cv::Mat& out) {
  if (!block_nonempty(db)) return false;
  const size_t expect =
      static_cast<size_t>(h) * static_cast<size_t>(w) * static_cast<size_t>(c);
  if (db->size() != expect || db->nbytes() != expect * sizeof(float)) return false;
  const int type = (c == 1) ? CV_32FC1 : CV_32FC3;
  out = cv::Mat(h, w, type, const_cast<void*>(db->data())).clone();
  return true;
}

inline bool raw_from_block(const sharpa::tactile::DataBlock::Ptr& db, cv::Mat& out_gray) {
  if (!block_nonempty(db)) return false;
  const size_t n = db->size();
  const uint8_t* p = static_cast<const uint8_t*>(db->data());
  if (n == 76800) {
    out_gray = cv::Mat(240, 320, CV_8UC1, const_cast<uint8_t*>(p)).clone();
    return true;
  }
  if (n == 57600) {
    cv::Mat g(240, 240, CV_8UC1, const_cast<uint8_t*>(p));
    cv::resize(g.clone(), out_gray, cv::Size(kRawW, kCellH), 0, 0, cv::INTER_NEAREST);
    return true;
  }
  const auto sh = db->shape();
  if (sh.dim() >= 2) {
    const int h = static_cast<int>(sh[sh.dim() - 2]);
    const int w = static_cast<int>(sh[sh.dim() - 1]);
    if (h > 0 && w > 0 && static_cast<size_t>(h * w) == n && db->nbytes() == n) {
      cv::Mat g(h, w, CV_8UC1, const_cast<uint8_t*>(p));
      cv::resize(g.clone(), out_gray, cv::Size(kRawW, kCellH), 0, 0, cv::INTER_NEAREST);
      return true;
    }
  }
  return false;
}

inline void overlay_f6(cv::Mat& tile, const sharpa::tactile::DataBlock::Ptr& f6) {
  if (!block_nonempty(f6) || f6->nbytes() < sizeof(float)) return;
  const float* vals = static_cast<const float*>(f6->data());
  const size_t nf = f6->nbytes() / sizeof(float);
  int y = 45;
  for (size_t i = 0; i < std::min<size_t>(6, nf); ++i) {
    cv::putText(tile, cv::format("F%zu: %.3f", i, vals[i]), cv::Point(5, y),
                cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(255, 128, 0), 1);
    y += 18;
  }
}

inline void overlay_contacts(cv::Mat& tile, const sharpa::tactile::DataBlock::Ptr& contact,
                             float scale) {
  if (!block_nonempty(contact) || contact->nbytes() < 3 * sizeof(float)) return;
  const float* cp = static_cast<const float*>(contact->data());
  const size_t n = contact->nbytes() / sizeof(float);
  for (size_t i = 0; i + 2 < n; i += 3) {
    const int x = static_cast<int>(cp[i] * scale);
    const int y = static_cast<int>(cp[i + 1] * scale);
    cv::circle(tile, cv::Point(x, y), 2, cv::Scalar(0, 0, 255), -1);
  }
}

inline bool render_dist_force(const sharpa::tactile::DataBlock::Ptr& dist_db, cv::Mat& out_bgr,
                              float& vmax) {
  cv::Mat dist;
  if (!reshape_f32(dist_db, kDeformSeNative, kDeformSeNative, 3, dist)) {
    vmax = 0.f;
    return false;
  }
  cv::Mat mag(kDeformSeNative, kDeformSeNative, CV_32FC1);
  vmax = 0.f;
  for (int r = 0; r < kDeformSeNative; ++r) {
    for (int c = 0; c < kDeformSeNative; ++c) {
      const cv::Vec3f v = dist.at<cv::Vec3f>(r, c);
      const float m = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
      mag.at<float>(r, c) = m;
      vmax = std::max(vmax, m);
    }
  }
  cv::Mat mag_u8;
  if (vmax > 0.f) {
    mag.convertTo(mag_u8, CV_8U, 255.0 / static_cast<double>(vmax));
  } else {
    mag_u8 = cv::Mat::zeros(mag.size(), CV_8UC1);
  }
  cv::Mat heat;
  cv::applyColorMap(mag_u8, heat, cv::COLORMAP_JET);
  out_bgr = to_bgr_tile(heat, kSquareW, kCellH);
  return true;
}

struct ResultantTiles {
  cv::Mat raw;
  cv::Mat deform;
};

struct DistributedTiles {
  cv::Mat raw;
  cv::Mat deform;
  cv::Mat dist;
};

inline ResultantTiles build_resultant_tiles(const sharpa::tactile::Frame::Ptr& fr,
                                            const std::string& hand_name, int ch) {
  ResultantTiles t;
  cv::Mat raw_gray;
  auto raw_db = find_block(fr, "RAW");
  if (raw_from_block(raw_db, raw_gray)) {
    t.raw = to_bgr_tile(raw_gray, kRawW, kCellH);
  } else {
    t.raw = cv::Mat::zeros(kCellH, kRawW, CV_8UC3);
  }
  put_label(t.raw, hand_name + "Ch" + std::to_string(ch) + "-RAW");

  cv::Mat deform;
  if (!reshape_u8(find_block(fr, "DEFORM"), kSquareW, kSquareW, 1, deform)) {
    reshape_u8(find_block(fr, "DEFORM_JPG"), kSquareW, kSquareW, 1, deform);
  }
  if (deform.empty()) {
    t.deform = cv::Mat::zeros(kCellH, kSquareW, CV_8UC3);
  } else {
    t.deform = to_bgr_tile(deform, kSquareW, kCellH);
  }
  put_label(t.deform, hand_name + "Ch" + std::to_string(ch) + "-DEFORM");
  overlay_f6(t.deform, find_block(fr, "F6"));
  overlay_contacts(t.deform, find_block(fr, "CONTACT_POINT"), 1.f);
  return t;
}

inline DistributedTiles build_distributed_tiles(const sharpa::tactile::Frame::Ptr& fr,
                                                const std::string& hand_name, int ch,
                                                const std::string& mode) {
  DistributedTiles t;
  cv::Mat raw_gray;
  if (raw_from_block(find_block(fr, "RAW"), raw_gray)) {
    t.raw = to_bgr_tile(raw_gray, kRawW, kCellH);
  } else {
    t.raw = cv::Mat::zeros(kCellH, kRawW, CV_8UC3);
  }
  put_label(t.raw, hand_name + "Ch" + std::to_string(ch) + "-RAW");

  cv::Mat source;
  if (!reshape_u8(find_block(fr, "DEFORM3_SE"), kDeformSeNative, kDeformSeNative, 3, source)) {
    if (!reshape_u8(find_block(fr, "DEFORM3"), kSquareW, kSquareW, 3, source) &&
        !reshape_f32(find_block(fr, "DEFORM3"), kSquareW, kSquareW, 3, source)) {
      reshape_u8(find_block(fr, "DEFORM"), kSquareW, kSquareW, 1, source);
    }
  }
  t.deform = to_bgr_tile(source, kSquareW, kCellH);
  put_label(t.deform, "Ch" + std::to_string(ch) + "-DEFORM");
  overlay_f6(t.deform, find_block(fr, "F6"));
  const float cscale =
      (mode == "se") ? (static_cast<float>(kSquareW) / static_cast<float>(kDeformSeNative))
                     : 1.f;
  overlay_contacts(t.deform, find_block(fr, "CONTACT_POINT"), cscale);

  float vmax = 0.f;
  if (!render_dist_force(find_block(fr, "DIST_FORCE"), t.dist, vmax)) {
    t.dist = cv::Mat::zeros(kCellH, kSquareW, CV_8UC3);
    put_label(t.dist, "Ch" + std::to_string(ch) + "-DIST_FORCE n/a", cv::Scalar(0, 0, 255));
  } else {
    put_label(t.dist, "Ch" + std::to_string(ch) + "-DIST_FORCE", cv::Scalar(255, 255, 255));
    cv::putText(t.dist, cv::format("max=%.3f", vmax), cv::Point(5, kCellH - 8),
                cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(255, 255, 255), 1);
  }
  return t;
}

inline cv::Mat compose_resultant_canvas(
    const std::map<int, ResultantTiles>& tiles) {
  cv::Mat canvas(kResultantCanvasH, kResultantCanvasW, CV_8UC3, cv::Scalar(0, 0, 0));
  auto paint = [&](sharpa::HandSide side, int hand_idx, const char* name) {
    const int x0 = hand_idx * kResultantHandW;
    int ch0 = 0, ch1 = 0, off = 0;
    channel_range_for_hand(side, ch0, ch1, off);
    for (int ch = ch0; ch < ch1; ++ch) {
      auto it = tiles.find(ch);
      if (it == tiles.end()) continue;
      const int row = ch + off;
      const int y0 = row * kCellH;
      it->second.raw.copyTo(canvas(cv::Rect(x0, y0, kRawW, kCellH)));
      it->second.deform.copyTo(canvas(cv::Rect(x0 + kRawW, y0, kSquareW, kCellH)));
    }
    cv::putText(canvas, name, cv::Point(x0 + kResultantHandW - 90, kResultantCanvasH - 10),
                cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(255, 255, 0), 2);
  };
  paint(sharpa::HandSide::LEFT, 0, "LEFT");
  paint(sharpa::HandSide::RIGHT, 1, "RIGHT");
  return canvas;
}

inline cv::Mat compose_distributed_canvas(
    const std::map<int, DistributedTiles>& tiles) {
  cv::Mat canvas(kDistCanvasH, kDistCanvasW, CV_8UC3, cv::Scalar(0, 0, 0));
  auto paint = [&](sharpa::HandSide side, int hand_idx, const char* name) {
    const int x0 = hand_idx * kDistHandW;
    int ch0 = 0, ch1 = 0, off = 0;
    channel_range_for_hand(side, ch0, ch1, off);
    for (int ch = ch0; ch < ch1; ++ch) {
      auto it = tiles.find(ch);
      if (it == tiles.end()) continue;
      const int row = ch + off;
      const int y0 = row * kCellH;
      it->second.raw.copyTo(canvas(cv::Rect(x0, y0, kRawW, kCellH)));
      it->second.deform.copyTo(canvas(cv::Rect(x0 + kRawW, y0, kSquareW, kCellH)));
      it->second.dist.copyTo(
          canvas(cv::Rect(x0 + kRawW + kSquareW, y0, kSquareW, kCellH)));
    }
    cv::line(canvas, cv::Point(x0, 0), cv::Point(x0, kDistCanvasH), cv::Scalar(60, 60, 60),
             1);
    cv::putText(canvas, name, cv::Point(x0 + kDistHandW - 90, kDistCanvasH - 10),
                cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(255, 255, 0), 2);
  };
  paint(sharpa::HandSide::LEFT, 0, "LEFT");
  paint(sharpa::HandSide::RIGHT, 1, "RIGHT");
  return canvas;
}

inline void print_content_shapes(const sharpa::tactile::Frame::Ptr& fr) {
  if (!fr) return;
  for (const auto& kv : fr->content) {
    if (!kv.second) {
      std::cout << "  " << kv.first << ": NULL\n";
      continue;
    }
    const auto sh = kv.second->shape();
    std::cout << "  " << kv.first << ": shape[";
    for (size_t i = 0; i < sh.dim(); ++i) {
      if (i) std::cout << ", ";
      std::cout << sh[i];
    }
    std::cout << "], size=" << kv.second->size() << "\n";
  }
}

inline std::string to_lower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

inline std::string get_hand_variant(sharpa::SharpaWave& wave) {
  try {
    std::string v = to_lower(wave.get_hand_variant());
    auto begin = std::find_if_not(v.begin(), v.end(),
                                  [](unsigned char c) { return std::isspace(c); });
    auto end = std::find_if_not(v.rbegin(), v.rend(), [](unsigned char c) {
                 return std::isspace(c);
               }).base();
    if (begin >= end) return "normal";
    v = std::string(begin, end);
    if (v == "se" || v == "mozi" || v == "unknown" || v == "normal") return v;
    return "normal";
  } catch (...) {
    return "normal";
  }
}

inline bool is_se_hand(sharpa::SharpaWave& wave) { return get_hand_variant(wave) == "se"; }

inline bool is_mozi_hand(sharpa::SharpaWave& wave) {
  return get_hand_variant(wave) == "mozi";
}

inline void print_device_tactile_profile(sharpa::SharpaWave& wave) {
  const std::string variant = get_hand_variant(wave);
  std::cout << "  hand_variant=" << variant << "\n";
  std::cout << "  layout=auto: resultant→RAW|DEFORM, distributed/SE→RAW|DEFORM|DIST_FORCE\n";
  if (variant == "se") {
    std::cout << "  SE: board-side 30Hz, distributed force, no RAW JPEG (j/s disabled)\n";
  } else if (variant == "mozi") {
    std::cout << "  mozi (MZ-POC2): ESKIN supported; fingertip tactile as distributed force\n";
  } else {
    std::cout << "  Normal: j=enable RAW JPEG, s=disable RAW JPEG; ESKIN not supported\n";
  }
}

}  // namespace tactile_sample
