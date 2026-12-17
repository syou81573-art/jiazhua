// C++ counterpart of sample/python/sharpa_tactile_fetch.py
// Layout: resultant→RAW|DEFORM, distributed/SE→RAW|DEFORM|DIST_FORCE

#include "tactile_sample_common.hpp"

#include <chrono>
#include <iomanip>
#include <iostream>
#include <map>
#include <thread>
#include <vector>

#include "SharpaWaveSDK.h"

int main() {
  using namespace tactile_sample;
  std::cout << "=== Sharpa Tactile Frame Data Acquisition (C++ fetch) ===\n";
  std::cout << "Layout auto: resultant→RAW|DEFORM, distributed/SE→RAW|DEFORM|DIST_FORCE\n";

  const char* kWin = "Sharpa Tactile Data - LEFT | RIGHT";
  cv::namedWindow(kWin, cv::WINDOW_NORMAL);
  cv::resizeWindow(kWin, kResultantCanvasW / 2, kResultantCanvasH / 2);

  bool use_distributed = false;
  std::map<int, ResultantTiles> resultant_tiles;
  std::map<int, DistributedTiles> distributed_tiles;

  auto show = [&]() {
    if (use_distributed) {
      cv::imshow(kWin, compose_distributed_canvas(distributed_tiles));
    } else {
      cv::imshow(kWin, compose_resultant_canvas(resultant_tiles));
    }
  };
  show();
  cv::waitKey(100);

  try {
    auto& manager = sharpa::SharpaWaveManager::get_instance();
    std::this_thread::sleep_for(std::chrono::seconds(1));
    while (manager.get_all_device_sn().empty()) {
      std::cout << "Waiting for device connection...\n";
      std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    std::vector<std::reference_wrapper<sharpa::SharpaWave>> waves;
    std::vector<std::string> hand_names;
    bool any_se = false;
    std::map<int, std::string> channel_modes;

    for (const auto& di : manager.get_all_devices()) {
      if (di.device_type != sharpa::DeviceType::HAND) continue;
      auto& wave = manager.connect(di.sn);
      if (!wave.get_device_info().has_fingertip_tactile()) {
        std::cerr << "Device " << di.sn << " has no fingertip tactile, exiting.\n";
        manager.disconnect_all();
        return 1;
      }
      waves.push_back(std::ref(wave));
      hand_names.push_back(wave.get_device_info().hand_side == sharpa::HandSide::LEFT
                               ? "LEFT"
                               : "RIGHT");
      std::cout << "Connected " << di.sn << " hand_side=" << hand_names.back() << "\n";
      print_device_tactile_profile(wave);
      if (is_se_hand(wave)) {
        any_se = true;
        if (!use_distributed) {
          use_distributed = true;
          cv::resizeWindow(kWin, kDistCanvasW / 2, kDistCanvasH / 2);
        }
      }
    }
    if (waves.empty()) {
      std::cerr << "No HAND devices found.\n";
      return 1;
    }

    for (size_t i = 0; i < waves.size(); ++i) {
      if (!waves[i].get().start()) {
        std::cerr << "Wave " << i << " start failed\n";
      } else {
        std::cout << "Wave " << i << " started\n";
      }
    }

    if (any_se) {
      std::cout << "\nKeys: t=calib, ESC=exit (SE: no JPEG toggle)\n";
    } else {
      std::cout << "\nKeys: t=calib, j=JPEG on, s=JPEG off, ESC=exit\n";
    }

    int frame_count = 0;
    std::vector<double> latencies;
    int key = 0;
    while (key != 27) {
      key = cv::waitKey(1) & 0xFF;
      if (key == static_cast<int>('t')) {
        for (size_t i = 0; i < waves.size(); ++i) {
          std::cout << "Hand " << hand_names[i] << " calib: "
                    << (waves[i].get().calib_tactile() ? "ok" : "failed") << "\n";
        }
      }
      if (!any_se && key == static_cast<int>('j')) {
        for (size_t i = 0; i < waves.size(); ++i) {
          auto err = waves[i].get().set_parameter(
              R"({"secret_function":"set_tactile_jpeg_enable","enable":true,"channel":-1})");
          std::cout << "Hand " << hand_names[i] << " JPEG enable: " << err.code << "\n";
        }
      }
      if (!any_se && key == static_cast<int>('s')) {
        for (size_t i = 0; i < waves.size(); ++i) {
          auto err = waves[i].get().set_parameter(
              R"({"secret_function":"set_tactile_jpeg_enable","enable":false,"channel":-1})");
          if (err.code == 0) {
            int ch0 = 0, ch1 = 0, off = 0;
            channel_range_for_hand(waves[i].get().get_device_info().hand_side, ch0, ch1, off);
            for (int ch = ch0; ch < ch1; ++ch) {
              if (use_distributed) {
                auto& t = distributed_tiles[ch];
                t.raw = cv::Mat::zeros(kCellH, kRawW, CV_8UC3);
              } else {
                auto& t = resultant_tiles[ch];
                t.raw = cv::Mat::zeros(kCellH, kRawW, CV_8UC3);
              }
            }
            show();
          }
        }
      }

      ++frame_count;
      bool updated = false;
      for (size_t wi = 0; wi < waves.size(); ++wi) {
        auto& wave = waves[wi].get();
        const auto side = wave.get_device_info().hand_side;
        const std::string& hname = hand_names[wi];
        int ch0 = 0, ch1 = 0, off = 0;
        channel_range_for_hand(side, ch0, ch1, off);

        for (int ch = ch0; ch < ch1; ++ch) {
          auto fr = wave.fetch_tactile_frame(ch, 0.0);
          if (!fr) continue;
          const auto now = std::chrono::system_clock::now();
          const double ts_wall =
              std::chrono::duration<double>(now.time_since_epoch()).count();
          latencies.push_back(ts_wall - fr->ts);

          const std::string mode = detect_content_mode(fr);
          if (channel_modes.find(ch) == channel_modes.end() && mode != "resultant") {
            channel_modes[ch] = mode;
            std::cout << "[ch" << ch << "] tactile mode=" << mode << "\n";
          }
          if (is_distributed_mode(mode) && !use_distributed) {
            use_distributed = true;
            cv::resizeWindow(kWin, kDistCanvasW / 2, kDistCanvasH / 2);
            std::cout << "[layout] switched to distributed: RAW | DEFORM | DIST_FORCE\n";
          }

          if (use_distributed) {
            distributed_tiles[ch] = build_distributed_tiles(fr, hname, ch, mode);
          } else {
            resultant_tiles[ch] = build_resultant_tiles(fr, hname, ch);
          }
          updated = true;

          if (frame_count % 50 == 0) {
            std::cout << "Hand " << hname << " ch " << ch << " mode=" << mode << "\n";
            print_content_shapes(fr);
          }
        }
      }

      if (latencies.size() > 100) latencies.erase(latencies.begin(), latencies.begin() + 50);
      if (updated) show();
    }

    for (size_t i = 0; i < waves.size(); ++i) {
      waves[i].get().stop();
      waves[i].get().destroy();
    }
    manager.disconnect_all();
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << "\n";
    cv::destroyAllWindows();
    return 1;
  }
  cv::destroyAllWindows();
  return 0;
}
