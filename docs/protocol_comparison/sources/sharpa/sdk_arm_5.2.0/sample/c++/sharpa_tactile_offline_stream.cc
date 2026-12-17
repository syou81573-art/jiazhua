// Replay a recorded fingertip RAW sequence through host-side OfflineStream.
//
// Unlike live fetch/callback demos, this needs no connected hand: feed grayscale
// 240x320 images in capture order. Frame 0 becomes the reference; later frames
// follow the same drift/calibration path as online inference.
//
// Requires a host inference model (typically sharpa-wave-sdk-cuda). Provide a
// directory of numbered grayscale images, e.g. 000000.bmp, 000001.bmp, ...
//
//   make
//   ./build/sharpa_tactile_offline_stream --img-dir ../data/wave01_img

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include <opencv2/opencv.hpp>

#include "infer_offline.h"

namespace fs = std::filesystem;
using sharpa::tactile::FingertipType;
using sharpa::tactile::Frame;
using sharpa::tactile::OfflineSetting;
using sharpa::tactile::OfflineStream;

namespace {

constexpr int kImgBytes = 240 * 320;
constexpr int kChannel = 4;  // 4 / 9 = thumbs
constexpr double kFps = 30.0;
constexpr bool kUseDistForce = true;

std::string resolve_elastomer_version(int argc, char** argv) {
  for (int i = 1; i + 1 < argc; ++i) {
    if (std::string(argv[i]) == "--elastomer-version" ||
        std::string(argv[i]) == "--pn") {
      return argv[i + 1];
    }
  }
  return {};
}

std::string resolve_img_dir(int argc, char** argv) {
  for (int i = 1; i + 1 < argc; ++i) {
    if (std::string(argv[i]) == "--img-dir") {
      return argv[i + 1];
    }
  }
  return {};
}

std::vector<cv::Mat> read_images(const std::string& dir) {
  std::vector<fs::path> paths;
  for (const auto& entry : fs::directory_iterator(dir)) {
    if (!entry.is_regular_file()) continue;
    paths.push_back(entry.path());
  }
  std::sort(paths.begin(), paths.end(), [](const fs::path& a, const fs::path& b) {
    return std::stoi(a.stem().string()) < std::stoi(b.stem().string());
  });

  std::vector<cv::Mat> imgs;
  imgs.reserve(paths.size());
  for (const auto& path : paths) {
    cv::Mat img = cv::imread(path.string(), cv::IMREAD_GRAYSCALE);
    if (img.empty()) {
      throw std::runtime_error("failed to read image: " + path.string());
    }
    if (img.rows * img.cols != kImgBytes) {
      throw std::runtime_error("expected 240x320 grayscale, got " + path.string());
    }
    if (!img.isContinuous()) {
      img = img.clone();
    }
    imgs.push_back(std::move(img));
  }
  return imgs;
}

}  // namespace

int main(int argc, char** argv) {
  try {
    const std::string img_dir = resolve_img_dir(argc, argv);
    const std::string elastomer_version = resolve_elastomer_version(argc, argv);
    std::cout << "=== Sharpa tactile OfflineStream (host inference) ===\n";
    std::cout << "img_dir=" << img_dir << "\n";
    if (!elastomer_version.empty()) {
      std::cout << "elastomer_version=" << elastomer_version
                << " (resolved by SDK)\n";
    }

    if (img_dir.empty() || !fs::is_directory(img_dir)) {
      std::cerr << "Image directory not found. Pass --img-dir <directory>.\n";
      return 1;
    }

    auto imgs = read_images(img_dir);
    if (imgs.empty()) {
      std::cerr << "No images in " << img_dir << "\n";
      return 1;
    }

    OfflineSetting setting;
    setting.fingertip = FingertipType::WAVE01_12;
    setting.channel = kChannel;
    setting.fps = kFps;
    setting.use_dist_force_model = kUseDistForce;

    OfflineStream stream(setting, elastomer_version);
    stream.start();

    std::vector<Frame::Ptr> frames;
    for (size_t i = 0; i < imgs.size(); ++i) {
      stream.push(imgs[i].data, kImgBytes, static_cast<int>(i));
      if (auto frame = stream.fetch(0.05)) {
        frames.push_back(frame);
      }
    }
    while (auto frame = stream.fetch(0.05)) {
      frames.push_back(frame);
    }
    stream.stop();

    std::cout << "pushed " << imgs.size() << ", got " << frames.size() << "\n";
    auto it = std::find_if(frames.begin(), frames.end(), [](const Frame::Ptr& f) {
      return f && f->frame_id == 1;
    });
    if (it == frames.end()) {
      std::cerr << "second frame (frame_id=1) was not inferred\n";
      return 1;
    }

    const auto& content = (*it)->content;
    const char* deform_key =
        content.find("DEFORM3") != content.end() ? "DEFORM3" : "DEFORM";
    if (content.find(deform_key) == content.end()) {
      std::cerr << "inference result does not contain DEFORM3 or DEFORM\n";
      return 1;
    }

    auto f6_it = content.find("F6");
    if (f6_it == content.end()) {
      std::cerr << "inference result does not contain F6\n";
      return 1;
    }
    auto f6 = f6_it->second->as<float>();
    std::cout << "F6 of frame_id=1:";
    for (const auto& idx : f6.shape().all_indices()) {
      std::cout << " " << f6.at(idx);
    }
    std::cout << "\ndeformation output: " << deform_key << "\n";
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "OfflineStream sample failed: " << e.what() << "\n";
    return 1;
  }
}
