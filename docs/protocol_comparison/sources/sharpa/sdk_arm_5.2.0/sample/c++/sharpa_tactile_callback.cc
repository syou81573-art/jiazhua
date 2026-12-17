// C++ counterpart of sample/python/sharpa_tactile_callback.py
// Layout: resultant→RAW|DEFORM, distributed/SE→RAW|DEFORM|DIST_FORCE

#include "tactile_sample_common.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

#include "SharpaWaveSDK.h"

namespace {

std::mutex g_mu;
bool g_use_distributed = false;
std::map<int, tactile_sample::ResultantTiles> g_resultant;
std::map<int, tactile_sample::DistributedTiles> g_distributed;
std::map<int, std::string> g_modes;
std::vector<double> g_latency;

void on_tactile_frame(sharpa::tactile::Frame::Ptr fr) {
  if (!fr) return;
  const int ch = fr->channel;
  if (ch < 0 || ch >= 10) return;

  const std::string mode = tactile_sample::detect_content_mode(fr);
  const std::string hand_name = (ch >= 5) ? "LEFT" : "RIGHT";

  const auto now = std::chrono::system_clock::now();
  const double ts_wall =
      std::chrono::duration<double>(now.time_since_epoch()).count();

  std::lock_guard<std::mutex> lk(g_mu);
  if (g_modes.find(ch) == g_modes.end() && mode != "resultant") {
    g_modes[ch] = mode;
    std::cout << "[ch" << ch << "] tactile mode=" << mode << "\n";
  }
  if (tactile_sample::is_distributed_mode(mode) && !g_use_distributed) {
    g_use_distributed = true;
    std::cout << "[layout] switched to distributed: RAW | DEFORM | DIST_FORCE\n";
  }
  if (g_use_distributed) {
    g_distributed[ch] = tactile_sample::build_distributed_tiles(fr, hand_name, ch, mode);
  } else {
    g_resultant[ch] = tactile_sample::build_resultant_tiles(fr, hand_name, ch);
  }
  g_latency.push_back(ts_wall - fr->ts);
  if (g_latency.size() > 500) g_latency.erase(g_latency.begin(), g_latency.begin() + 250);
}

}  // namespace

int main() {
  using namespace tactile_sample;
  std::cout << "=== Sharpa Tactile Frame Data Acquisition (C++ callback) ===\n";
  std::cout << "Layout auto: resultant→RAW|DEFORM, distributed/SE→RAW|DEFORM|DIST_FORCE\n";

  const char* kWin = "Sharpa Tactile Data - LEFT | RIGHT";
  cv::namedWindow(kWin, cv::WINDOW_NORMAL);
  cv::resizeWindow(kWin, kResultantCanvasW / 2, kResultantCanvasH / 2);
  cv::imshow(kWin, compose_resultant_canvas({}));
  cv::waitKey(100);

  try {
    auto& manager = sharpa::SharpaWaveManager::get_instance();
    std::this_thread::sleep_for(std::chrono::seconds(1));

    while (true) {
      auto devices = manager.get_all_devices();
      const bool any_hand =
          std::any_of(devices.begin(), devices.end(), [](const sharpa::DeviceInfo& d) {
            return d.device_type == sharpa::DeviceType::HAND;
          });
      if (any_hand) break;
      std::cout << "Waiting for device connection...\n";
      std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    std::vector<std::reference_wrapper<sharpa::SharpaWave>> waves;
    std::vector<std::string> hand_names;
    bool any_se = false;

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
        std::lock_guard<std::mutex> lk(g_mu);
        g_use_distributed = true;
        cv::resizeWindow(kWin, kDistCanvasW / 2, kDistCanvasH / 2);
      }
    }
    if (waves.empty()) {
      std::cerr << "No HAND devices found.\n";
      return 1;
    }

    for (size_t i = 0; i < waves.size(); ++i) {
      waves[i].get().set_tactile_callback(on_tactile_frame);
      std::cout << "Callback set for device " << i << "\n";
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

    const auto start_time = std::chrono::steady_clock::now();
    int key = 0;
    int ui_frame = 0;
    bool last_dist = false;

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
          waves[i].get().set_parameter(
              R"({"secret_function":"set_tactile_jpeg_enable","enable":true,"channel":-1})");
        }
      }
      if (!any_se && key == static_cast<int>('s')) {
        for (size_t i = 0; i < waves.size(); ++i) {
          auto err = waves[i].get().set_parameter(
              R"({"secret_function":"set_tactile_jpeg_enable","enable":false,"channel":-1})");
          if (err.code == 0) {
            int ch0 = 0, ch1 = 0, off = 0;
            channel_range_for_hand(waves[i].get().get_device_info().hand_side, ch0, ch1, off);
            std::lock_guard<std::mutex> lk(g_mu);
            for (int ch = ch0; ch < ch1; ++ch) {
              if (g_use_distributed) {
                g_distributed[ch].raw = cv::Mat::zeros(kCellH, kRawW, CV_8UC3);
              } else {
                g_resultant[ch].raw = cv::Mat::zeros(kCellH, kRawW, CV_8UC3);
              }
            }
          }
        }
      }

      bool use_dist = false;
      std::map<int, ResultantTiles> snap_r;
      std::map<int, DistributedTiles> snap_d;
      std::vector<double> lat_copy;
      {
        std::lock_guard<std::mutex> lk(g_mu);
        use_dist = g_use_distributed;
        snap_r = g_resultant;
        snap_d = g_distributed;
        lat_copy = g_latency;
      }
      if (use_dist != last_dist) {
        last_dist = use_dist;
        if (use_dist) cv::resizeWindow(kWin, kDistCanvasW / 2, kDistCanvasH / 2);
        else cv::resizeWindow(kWin, kResultantCanvasW / 2, kResultantCanvasH / 2);
      }
      if (use_dist) cv::imshow(kWin, compose_distributed_canvas(snap_d));
      else cv::imshow(kWin, compose_resultant_canvas(snap_r));

      ++ui_frame;
      if (ui_frame % 100 == 0 && !lat_copy.empty()) {
        double s = 0;
        for (double x : lat_copy) s += x;
        const double elapsed = std::chrono::duration<double>(
                                   std::chrono::steady_clock::now() - start_time)
                                   .count();
        std::cout << "--- ui_frames=" << ui_frame << " avg_latency=" << (s / lat_copy.size())
                  << "s runtime=" << elapsed
                  << "s layout=" << (use_dist ? "distributed" : "resultant") << " ---\n";
      }
    }

    for (size_t i = 0; i < waves.size(); ++i) {
      std::cout << "\n=== tactile_summary device " << i << " ===\n"
                << waves[i].get().tactile_summary() << "\n";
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
