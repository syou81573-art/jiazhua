// W02 E-SKIN interactive sample (wave02-poc / MOzi).
// Close to sample/python/sharpa_eskin_w02_interactive.py:
//   hand force map, click-to-chart, min force, scale, time unit, sample count, scroll.
//
// Layout is read from eskin_display_layout_wave02_poc.py (shipped next to the
// Python sample, or the in-repo tactile_sdk copy).

#include "SharpaWaveSDK.h"

#include <opencv2/opencv.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

constexpr int kPointCount = 281;
constexpr int kHistoryCap = 800;
constexpr int kViewW = 1440;
constexpr int kViewH = 860;
constexpr int kRightW = 440;
constexpr int kToolbarH = 48;
constexpr float kFingerGap = 48.f;
constexpr float kThumbShift = 64.f;

const cv::Scalar kBg(247, 246, 244);
const cv::Scalar kSurface(255, 255, 255);
const cv::Scalar kLine(226, 224, 220);
const cv::Scalar kInk(32, 28, 24);
const cv::Scalar kMuted(130, 122, 112);
const cv::Scalar kAccent(196, 98, 28);
const cv::Scalar kIdle(250, 248, 246);
const cv::Scalar kEdge(176, 168, 158);

const cv::Scalar kColors[] = {
    cv::Scalar(46, 92, 214),  cv::Scalar(72, 156, 36),  cv::Scalar(196, 112, 24),
    cv::Scalar(168, 64, 176), cv::Scalar(36, 150, 176), cv::Scalar(40, 96, 196),
    cv::Scalar(64, 64, 210),  cv::Scalar(32, 128, 196), cv::Scalar(150, 72, 48),
    cv::Scalar(120, 48, 140), cv::Scalar(48, 160, 120), cv::Scalar(90, 90, 40),
};

struct Point {
  int index = 0;
  float x = 0;
  float y = 0;
};
struct Group {
  std::string module;
  float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
struct Layout {
  float width = 1557;
  float height = 918;
  float box_w = 44;
  float box_h = 32;
  std::vector<Group> groups;
  std::vector<Point> points;
};

struct Trace {
  int index = 0;
  cv::Scalar color;
  std::deque<std::pair<double, float>> history;
  cv::Rect remove;
  bool remove_valid = false;
};

struct Button {
  std::string name;
  cv::Rect rect;
};

int finger_col(int index) {
  if ((index >= 36 && index < 48) || (index >= 150 && index < 178)) return 0;
  if ((index >= 24 && index < 36) || (index >= 122 && index < 150)) return 1;
  if ((index >= 12 && index < 24) || (index >= 94 && index < 122)) return 2;
  if ((index >= 0 && index < 12) || (index >= 66 && index < 94)) return 3;
  return -1;
}

float y_shift_for(int index) {
  if ((index >= 48 && index < 66) || (index >= 178 && index < 217)) return kThumbShift;
  return 0.f;
}

float y_shift_module(const std::string& module) {
  if (module == "THUMB_IP" || module == "THUMB_MCP") return kThumbShift;
  return 0.f;
}

int col_module(const std::string& module) {
  if (module == "LITTLE_DIP" || module == "LITTLE_PIP") return 0;
  if (module == "RING_DIP" || module == "RING_PIP") return 1;
  if (module == "MIDDLE_DIP" || module == "MIDDLE_PIP") return 2;
  if (module == "INDEX_DIP" || module == "INDEX_PIP") return 3;
  return -1;
}

const char* module_title(const std::string& module) {
  if (module == "INDEX_DIP") return "Index DIP";
  if (module == "MIDDLE_DIP") return "Middle DIP";
  if (module == "RING_DIP") return "Ring DIP";
  if (module == "LITTLE_DIP") return "Little DIP";
  if (module == "THUMB_IP") return "Thumb IP";
  if (module == "INDEX_PIP") return "Index PIP";
  if (module == "MIDDLE_PIP") return "Middle PIP";
  if (module == "RING_PIP") return "Ring PIP";
  if (module == "LITTLE_PIP") return "Little PIP";
  if (module == "THUMB_MCP") return "Thumb MCP";
  if (module == "PALM") return "Palm";
  return module.c_str();
}

bool read_file(const std::filesystem::path& path, std::string* out) {
  std::ifstream in(path);
  if (!in) return false;
  std::ostringstream ss;
  ss << in.rdbuf();
  *out = ss.str();
  return true;
}

float take_float_after(const std::string& s, size_t pos, const char* key, size_t* end) {
  auto at = s.find(key, pos);
  if (at == std::string::npos || at > pos + 400) return 0.f;
  at = s.find_first_of("-0123456789.", at + std::char_traits<char>::length(key));
  if (at == std::string::npos) return 0.f;
  char* stop = nullptr;
  float v = std::strtof(s.c_str() + at, &stop);
  if (end) *end = static_cast<size_t>(stop - s.c_str());
  return v;
}

bool load_layout(const std::filesystem::path& path, Layout* layout) {
  std::string text;
  if (!read_file(path, &text)) return false;
  auto box_w = text.find("BOX_W");
  if (box_w != std::string::npos) layout->box_w = take_float_after(text, box_w, "=", nullptr);
  auto box_h = text.find("BOX_H");
  if (box_h != std::string::npos) layout->box_h = take_float_after(text, box_h, "=", nullptr);
  auto width = text.find("\"width\"");
  if (width != std::string::npos) layout->width = take_float_after(text, width, ":", nullptr);
  auto height = text.find("\"height\"");
  if (height != std::string::npos) layout->height = take_float_after(text, height, ":", nullptr);

  const size_t points_at = text.find("\"points\"");
  size_t cursor = 0;
  while (points_at != std::string::npos) {
    auto at = text.find("\"module\":", cursor);
    if (at == std::string::npos || at > points_at) break;
    auto q1 = text.find('\'', at);
    auto q2 = q1 == std::string::npos ? std::string::npos : text.find('\'', q1 + 1);
    if (q1 == std::string::npos || q2 == std::string::npos) break;
    Group group;
    group.module = text.substr(q1 + 1, q2 - q1 - 1);
    size_t end = q2;
    group.x0 = take_float_after(text, q2, "\"x0\"", &end);
    group.y0 = take_float_after(text, end, "\"y0\"", &end);
    group.x1 = take_float_after(text, end, "\"x1\"", &end);
    group.y1 = take_float_after(text, end, "\"y1\"", &end);
    layout->groups.push_back(group);
    cursor = end;
    if (layout->groups.size() > 32) break;
  }

  cursor = text.find("\"points\"");
  if (cursor == std::string::npos) cursor = 0;
  while (true) {
    auto at = text.find("\"index\"", cursor);
    if (at == std::string::npos) break;
    size_t end = at;
    Point point;
    point.index = static_cast<int>(take_float_after(text, at, ":", &end));
    point.x = take_float_after(text, end, "\"x\"", &end);
    point.y = take_float_after(text, end, "\"y\"", &end);
    layout->points.push_back(point);
    cursor = end;
  }
  return layout->points.size() >= static_cast<size_t>(kPointCount);
}

std::filesystem::path find_layout(const char* argv0) {
  namespace fs = std::filesystem;
  std::vector<fs::path> candidates;
  if (const char* env = std::getenv("W02_ESKIN_LAYOUT")) candidates.emplace_back(env);
  fs::path exe = fs::absolute(argv0).parent_path();
  candidates.push_back(exe / "eskin_display_layout_wave02_poc.py");
  candidates.push_back(exe / "../python/eskin_display_layout_wave02_poc.py");
  candidates.push_back(exe / "../../python/eskin_display_layout_wave02_poc.py");
  candidates.push_back("eskin_display_layout_wave02_poc.py");
  candidates.push_back("../python/eskin_display_layout_wave02_poc.py");
  candidates.push_back("../../src/hardware/tactile_sdk/config/static/eskin_display_layout_wave02_poc.py");
  candidates.push_back("../src/hardware/tactile_sdk/config/static/eskin_display_layout_wave02_poc.py");
  candidates.push_back(exe / "../../../src/hardware/tactile_sdk/config/static/eskin_display_layout_wave02_poc.py");
  candidates.push_back(exe / "../../../../src/hardware/tactile_sdk/config/static/eskin_display_layout_wave02_poc.py");
  for (const auto& path : candidates) {
    std::error_code ec;
    if (fs::is_regular_file(path, ec)) return fs::weakly_canonical(path, ec);
  }
  return {};
}

cv::Scalar heat_color(float value, float floor, float peak) {
  float span = std::max(1e-4f, peak - floor);
  float t = std::clamp((value - floor) / span, 0.f, 1.f);
  int r = 255, g, b;
  if (t < 0.55f) {
    float u = t / 0.55f;
    g = static_cast<int>(248 - u * 70);
    b = static_cast<int>(244 - u * 150);
  } else {
    float u = (t - 0.55f) / 0.45f;
    g = static_cast<int>(178 - u * 130);
    b = static_cast<int>(94 - u * 70);
  }
  return cv::Scalar(std::max(0, b), std::max(0, g), r);
}

void text_at(cv::Mat& img, const std::string& s, cv::Point org, double scale, cv::Scalar color,
             int thick = 1) {
  cv::putText(img, s, org, cv::FONT_HERSHEY_SIMPLEX, scale, color, thick, cv::LINE_AA);
}

class View {
 public:
  explicit View(Layout layout) : layout_(std::move(layout)) {}

  int max_curves = 6;
  float min_force = 0.f;
  int max_samples = 200;
  int time_unit = 1;  // 0 ms, 1 s, 2 frames
  float force_scale = 0.f;  // 0 = auto
  std::string note = "click a contact point";
  bool editing = false;
  std::string edit;

  cv::Mat render(const std::vector<float>* values, const std::string& status, cv::Size size) {
    width_ = std::max(960, size.width);
    height_ = std::max(640, size.height);
    buttons_.clear();
    tiles_.clear();
    cv::Mat canvas(height_, width_, CV_8UC3, kBg);
    cv::rectangle(canvas, cv::Rect(0, 0, width_, kToolbarH), kSurface, cv::FILLED);
    cv::line(canvas, {0, kToolbarH - 1}, {width_ - 1, kToolbarH - 1}, kLine, 1, cv::LINE_AA);
    text_at(canvas, "W02 E-SKIN", {18, 30}, 0.7, kInk, 2);
    text_at(canvas, status, {220, 30}, 0.45, kMuted);

    int left = width_ - kRightW;
    draw_hand(canvas, values, 0, kToolbarH, left, height_);
    draw_side(canvas, values, left, kToolbarH, width_, height_);
    cv::line(canvas, {left, kToolbarH}, {left, height_ - 1}, kLine, 1, cv::LINE_AA);
    return canvas;
  }

  std::string handle_click(int x, int y) {
    if (editing) {
      bool on_edit = false;
      for (const auto& button : buttons_) {
        if (button.name == "force_edit" && button.rect.contains(cv::Point(x, y))) on_edit = true;
      }
      if (!on_edit) commit_edit();
      else return "type min force, Enter applies, Esc cancels";
    }
    for (const auto& button : buttons_) {
      if (button.rect.contains(cv::Point(x, y))) return on_button(button.name);
    }
    for (auto& trace : traces_) {
      if (trace.remove_valid && trace.remove.contains(cv::Point(x, y))) {
        int index = trace.index;
        traces_.erase(std::remove_if(traces_.begin(), traces_.end(),
                                     [&](const Trace& t) { return t.index == index; }),
                      traces_.end());
        return "removed #" + std::to_string(index);
      }
    }
    for (const auto& tile : tiles_) {
      if (!tile.rect.contains(cv::Point(x, y))) continue;
      return toggle(tile.index);
    }
    return {};
  }

  bool handle_wheel(int x, int y, int delta) {
    if (chart_view_.width <= 0 || delta == 0 || !chart_view_.contains(cv::Point(x, y))) return false;
    return scroll(delta > 0 ? -80 : 80);
  }

  // Returns true if the key was consumed (including cancel). Sets *quit on Esc when not editing.
  bool handle_key(int key, bool* quit) {
    if (editing) {
      if (key == 27) {
        editing = false;
        edit.clear();
        note = "min force edit cancelled";
        return true;
      }
      if (key == 13 || key == 10) {
        commit_edit();
        return true;
      }
      if (key == 8 || key == 127) {
        if (!edit.empty()) edit.pop_back();
        return true;
      }
      if (key >= '0' && key <= '9') {
        if (edit.size() < 8) edit.push_back(static_cast<char>(key));
        return true;
      }
      if (key == '.' && edit.find('.') == std::string::npos && edit.size() < 8) {
        edit.push_back('.');
        return true;
      }
      return true;
    }
    if (key == 27) {
      *quit = true;
      return true;
    }
    if (key == '-' || key == '_') {
      max_curves = std::max(1, max_curves - 1);
      trim_traces();
      note = "curves=" + std::to_string(max_curves);
      return true;
    }
    if (key == '=' || key == '+') {
      max_curves = std::min(12, max_curves + 1);
      note = "curves=" + std::to_string(max_curves);
      return true;
    }
    if (key == '[') {
      min_force = std::max(0.f, min_force - 0.01f);
      note = "min force";
      return true;
    }
    if (key == ']') {
      min_force = std::min(100.f, min_force + 0.01f);
      note = "min force";
      return true;
    }
    if (key == ',' || key == '<') {
      max_samples = std::max(30, max_samples - 30);
      trim_history();
      note = "samples=" + std::to_string(max_samples);
      return true;
    }
    if (key == '.' || key == '>') {
      max_samples = std::min(800, max_samples + 30);
      note = "samples=" + std::to_string(max_samples);
      return true;
    }
    if (key == 't' || key == 'T') {
      time_unit = (time_unit + 1) % 3;
      note = std::string("time unit=") + (time_unit == 0 ? "ms" : time_unit == 1 ? "s" : "frames");
      return true;
    }
    if (key == 'c' || key == 'C') {
      traces_.clear();
      scroll_ = 0;
      note = "cleared";
      return true;
    }
    if (key == 'j') {
      scroll(80);
      return true;
    }
    if (key == 'k') {
      scroll(-80);
      return true;
    }
    if (key == 'm' || key == 'M') {
      editing = true;
      edit = format_force(min_force);
      note = "type min force, Enter applies";
      return true;
    }
    return false;
  }

  void push(const std::vector<float>& values) {
    double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (!values.empty()) {
      float peak = *std::max_element(values.begin(), values.end());
      peak_ = std::max(peak_ * 0.995f, std::max(peak, std::max(min_force, 0.05f)));
    }
    for (auto& trace : traces_) {
      float value = (trace.index >= 0 && trace.index < static_cast<int>(values.size()))
                        ? values[trace.index]
                        : 0.f;
      trace.history.emplace_back(now, value);
      while (static_cast<int>(trace.history.size()) > max_samples) trace.history.pop_front();
    }
  }

  const Layout& layout() const { return layout_; }

 private:
  Layout layout_;
  std::vector<Trace> traces_;
  std::vector<Button> buttons_;
  struct Tile {
    int index;
    cv::Rect rect;
  };
  std::vector<Tile> tiles_;
  int width_ = kViewW;
  int height_ = kViewH;
  int scroll_ = 0;
  int scroll_max_ = 0;
  cv::Rect chart_view_;
  float peak_ = 0.2f;
  int color_cursor_ = 0;

  static std::string format_force(float v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.2f", v);
    return buf;
  }

  void commit_edit() {
    try {
      if (!edit.empty() && edit != ".") min_force = std::clamp(std::stof(edit), 0.f, 100.f);
    } catch (...) {
    }
    editing = false;
    note = "min force=" + format_force(min_force);
    edit.clear();
  }

  void trim_traces() {
    while (static_cast<int>(traces_.size()) > max_curves) traces_.erase(traces_.begin());
  }

  void trim_history() {
    for (auto& trace : traces_) {
      while (static_cast<int>(trace.history.size()) > max_samples) trace.history.pop_front();
    }
  }

  bool scroll(int delta) {
    if (scroll_max_ <= 0) {
      scroll_ = 0;
      return false;
    }
    int before = scroll_;
    scroll_ = std::clamp(scroll_ + delta, 0, scroll_max_);
    return scroll_ != before;
  }

  std::string toggle(int index) {
    for (auto it = traces_.begin(); it != traces_.end(); ++it) {
      if (it->index == index) {
        traces_.erase(it);
        return "deselected #" + std::to_string(index);
      }
    }
    if (static_cast<int>(traces_.size()) >= max_curves) {
      return "curve limit " + std::to_string(max_curves) + " reached";
    }
    Trace trace;
    trace.index = index;
    trace.color = kColors[color_cursor_ % 12];
    ++color_cursor_;
    traces_.push_back(std::move(trace));
    scroll_ = 1000000000;
    return "selected #" + std::to_string(index);
  }

  std::string on_button(const std::string& name) {
    if (name == "curves_dec") {
      max_curves = std::max(1, max_curves - 1);
      trim_traces();
      return "curves=" + std::to_string(max_curves);
    }
    if (name == "curves_inc") {
      max_curves = std::min(12, max_curves + 1);
      return "curves=" + std::to_string(max_curves);
    }
    if (name == "force_dec") {
      min_force = std::max(0.f, min_force - 0.01f);
      return "min force=" + format_force(min_force);
    }
    if (name == "force_inc") {
      min_force = std::min(100.f, min_force + 0.01f);
      return "min force=" + format_force(min_force);
    }
    if (name == "force_edit") {
      editing = true;
      edit = format_force(min_force);
      return "type min force, Enter applies, Esc cancels";
    }
    if (name == "samples_dec") {
      max_samples = std::max(30, max_samples - 30);
      trim_history();
      return "samples=" + std::to_string(max_samples);
    }
    if (name == "samples_inc") {
      max_samples = std::min(800, max_samples + 30);
      return "samples=" + std::to_string(max_samples);
    }
    if (name == "clear") {
      traces_.clear();
      scroll_ = 0;
      return "cleared";
    }
    if (name == "time:0" || name == "time:1" || name == "time:2") {
      time_unit = name.back() - '0';
      return std::string("time unit=") + (time_unit == 0 ? "ms" : time_unit == 1 ? "s" : "frames");
    }
    if (name.rfind("scale:", 0) == 0) {
      force_scale = name == "scale:auto" ? 0.f : std::stof(name.substr(6));
      return force_scale <= 0.f ? "scale=auto" : "scale=0-" + std::to_string(static_cast<int>(force_scale)) + "N";
    }
    if (name == "scroll_up") {
      scroll(-120);
      return "scroll up";
    }
    if (name == "scroll_down") {
      scroll(120);
      return "scroll down";
    }
    return name;
  }

  int sx(float x, int col) const {
    float shift = col < 0 ? 0.f : col * kFingerGap;
    return static_cast<int>(std::lround(origin_x_ + (x + shift) * scale_));
  }
  int sy(float y, float extra) const {
    return static_cast<int>(std::lround(origin_y_ + (y + extra) * scale_));
  }

  float origin_x_ = 0, origin_y_ = 0, scale_ = 1;

  void draw_hand(cv::Mat& canvas, const std::vector<float>* values, int x0, int y0, int x1, int y1) {
    const int pad = 18;
    float layout_w = layout_.width + 3 * kFingerGap;
    float layout_h = layout_.height + kThumbShift;
    float avail_w = std::max(1, x1 - x0 - pad * 2);
    float avail_h = std::max(1, y1 - y0 - pad * 2);
    scale_ = std::min(avail_w / layout_w, avail_h / layout_h);
    origin_x_ = x0 + pad + (avail_w - layout_w * scale_) * 0.5f;
    origin_y_ = y0 + pad + (avail_h - layout_h * scale_) * 0.5f;
    for (const auto& group : layout_.groups) {
      int col = col_module(group.module);
      float shift = y_shift_module(group.module);
      cv::Rect rect(sx(group.x0, col), sy(group.y0, shift),
                    std::max(1, sx(group.x1, col) - sx(group.x0, col)),
                    std::max(1, sy(group.y1, shift) - sy(group.y0, shift)));
      cv::rectangle(canvas, rect, kSurface, cv::FILLED);
      cv::rectangle(canvas, rect, kLine, 1);
      text_at(canvas, module_title(group.module), {rect.x + 6, std::max(y0 + 14, rect.y - 6)}, 0.4, kMuted, 1);
    }
    float half_w = std::max(6.f, layout_.box_w * 0.5f * scale_ - 1.f);
    float half_h = std::max(6.f, layout_.box_h * 0.5f * scale_ - 1.f);
    float heat_peak = force_scale > 0.f ? force_scale : peak_;
    struct Drawn {
      int index;
      cv::Rect rect;
      float raw;
      bool active;
    };
    std::vector<Drawn> drawn;
    drawn.reserve(layout_.points.size());
    for (const auto& point : layout_.points) {
      int cx = sx(point.x, finger_col(point.index));
      int cy = sy(point.y, y_shift_for(point.index));
      cv::Rect rect(static_cast<int>(std::lround(cx - half_w)), static_cast<int>(std::lround(cy - half_h)),
                    static_cast<int>(std::lround(half_w * 2)), static_cast<int>(std::lround(half_h * 2)));
      float raw = 0.f;
      if (values && point.index >= 0 && point.index < static_cast<int>(values->size())) raw = (*values)[point.index];
      bool active = raw >= min_force && raw > 0.f;
      drawn.push_back({point.index, rect, raw, active});
      tiles_.push_back({point.index, rect});
    }
    for (const auto& tile : drawn) {
      cv::rectangle(canvas, tile.rect, tile.active ? heat_color(tile.raw, min_force, heat_peak) : kIdle, cv::FILLED);
    }
    for (const auto& tile : drawn) {
      const Trace* selected = nullptr;
      for (const auto& trace : traces_) {
        if (trace.index == tile.index) selected = &trace;
      }
      cv::rectangle(canvas, tile.rect, selected ? selected->color : kEdge, selected ? 2 : 1);
      char buf[16];
      std::snprintf(buf, sizeof(buf), "%.2f", tile.raw);
      cv::Scalar color = (tile.active && tile.raw >= heat_peak * 0.72f) ? cv::Scalar(255, 255, 255) : kInk;
      int baseline = 0;
      double scale = tile.rect.width >= 34 ? 0.35 : 0.28;
      auto sz = cv::getTextSize(buf, cv::FONT_HERSHEY_SIMPLEX, scale, 1, &baseline);
      cv::Point org(tile.rect.x + std::max(0, (tile.rect.width - sz.width) / 2),
                    tile.rect.y + (tile.rect.height + sz.height) / 2 - 1);
      text_at(canvas, buf, org, scale, color, 1);
    }
  }

  cv::Rect stepper(cv::Mat& canvas, int x, int y, const std::string& label, const std::string& value,
                   const std::string& dec, const std::string& inc, const std::string& value_name) {
    text_at(canvas, label, {x, y + 16}, 0.42, kMuted, 1);
    int baseline = 0;
    auto label_sz = cv::getTextSize(label, cv::FONT_HERSHEY_SIMPLEX, 0.42, 1, &baseline);
    x += label_sz.width + 8;
    cv::Rect minus(x, y, 26, 24);
    cv::rectangle(canvas, minus, kSurface, cv::FILLED);
    cv::rectangle(canvas, minus, kLine, 1);
    text_at(canvas, "-", {x + 8, y + 17}, 0.5, kInk, 1);
    buttons_.push_back({dec, minus});
    x += 30;
    bool is_edit = value_name == "force_edit";
    std::string shown = (is_edit && editing) ? edit + "|" : value;
    auto value_sz = cv::getTextSize(shown, cv::FONT_HERSHEY_SIMPLEX, 0.45, 1, &baseline);
    int vw = std::max(is_edit ? 58 : 36, value_sz.width + 12);
    cv::Rect field(x, y, vw, 24);
    if (is_edit) {
      cv::rectangle(canvas, field, editing ? cv::Scalar(242, 250, 255) : kSurface, cv::FILLED);
      cv::rectangle(canvas, field, editing ? kAccent : kLine, 1);
      buttons_.push_back({value_name, field});
    }
    text_at(canvas, shown, {x + 6, y + 17}, 0.45, kInk, 1);
    x += vw + 4;
    cv::Rect plus(x, y, 26, 24);
    cv::rectangle(canvas, plus, kSurface, cv::FILLED);
    cv::rectangle(canvas, plus, kLine, 1);
    text_at(canvas, "+", {x + 7, y + 17}, 0.5, kInk, 1);
    buttons_.push_back({inc, plus});
    return cv::Rect(x + 30, y, 1, 24);
  }

  void chip_row(cv::Mat& canvas, int x, int y, const std::string& label,
                const std::vector<std::pair<std::string, std::string>>& chips, const std::string& selected) {
    text_at(canvas, label, {x, y + 16}, 0.42, kMuted, 1);
    int baseline = 0;
    x += cv::getTextSize(label, cv::FONT_HERSHEY_SIMPLEX, 0.42, 1, &baseline).width + 10;
    for (const auto& chip : chips) {
      int tw = cv::getTextSize(chip.first, cv::FONT_HERSHEY_SIMPLEX, 0.4, 1, &baseline).width + 14;
      cv::Rect rect(x, y, tw, 24);
      bool on = chip.second == selected;
      cv::rectangle(canvas, rect, on ? kAccent : kSurface, cv::FILLED);
      cv::rectangle(canvas, rect, on ? kAccent : kLine, 1);
      text_at(canvas, chip.first, {x + 6, y + 16}, 0.4, on ? cv::Scalar(255, 255, 255) : kInk, 1);
      buttons_.push_back({chip.second, rect});
      x += tw + 4;
    }
  }

  void draw_side(cv::Mat& canvas, const std::vector<float>* values, int x0, int y0, int x1, int y1) {
    cv::rectangle(canvas, cv::Rect(x0, y0, x1 - x0, y1 - y0), cv::Scalar(248, 249, 250), cv::FILLED);
    const int bar = 36;
    auto bar_bg = [&](int row) {
      cv::rectangle(canvas, cv::Rect(x0, y0 + row * bar, x1 - x0, bar), kSurface, cv::FILLED);
      cv::line(canvas, {x0, y0 + (row + 1) * bar - 1}, {x1 - 1, y0 + (row + 1) * bar - 1}, kLine, 1);
    };
    bar_bg(0);
    auto after = stepper(canvas, x0 + 12, y0 + 6, "Curves", std::to_string(max_curves), "curves_dec",
                         "curves_inc", "");
    cv::Rect clear(after.x, y0 + 6, 64, 24);
    cv::rectangle(canvas, clear, cv::Scalar(196, 214, 236), cv::FILLED);
    text_at(canvas, "Clear", {clear.x + 12, clear.y + 17}, 0.42, kAccent, 1);
    buttons_.push_back({"clear", clear});

    bar_bg(1);
    stepper(canvas, x0 + 12, y0 + bar + 6, "Min force", format_force(min_force), "force_dec", "force_inc",
            "force_edit");
    bar_bg(2);
    chip_row(canvas, x0 + 12, y0 + bar * 2 + 6, "Time",
             {{"ms", "time:0"}, {"s", "time:1"}, {"frames", "time:2"}}, "time:" + std::to_string(time_unit));
    bar_bg(3);
    stepper(canvas, x0 + 12, y0 + bar * 3 + 6, "Samples", std::to_string(max_samples), "samples_dec",
            "samples_inc", "");
    bar_bg(4);
    std::string scale_sel = force_scale <= 0.f ? "scale:auto" : "scale:" + std::to_string(static_cast<int>(force_scale));
    chip_row(canvas, x0 + 12, y0 + bar * 4 + 6, "Scale",
             {{"Auto", "scale:auto"}, {"1N", "scale:1"}, {"5N", "scale:5"}, {"10N", "scale:10"}, {"30N", "scale:30"}},
             scale_sel);

    int top = y0 + bar * 5 + 6;
    int bottom = y1 - 8;
    chart_view_ = cv::Rect(x0, top, std::max(1, x1 - x0), std::max(1, bottom - top));
    if (traces_.empty()) {
      scroll_ = 0;
      scroll_max_ = 0;
      text_at(canvas, "Click a contact point to add a chart", {x0 + 16, top + 28}, 0.45, kMuted);
      return;
    }
    int count = static_cast<int>(traces_.size());
    int gap = 8;
    int chart_h = count <= 2 ? 148 : (count <= 4 ? 132 : 124);
    int content_h = count * chart_h + (count - 1) * gap;
    int view_h = chart_view_.height;
    scroll_max_ = std::max(0, content_h - view_h);
    scroll_ = std::clamp(scroll_, 0, scroll_max_);
    int scroll_w = scroll_max_ > 0 ? 16 : 0;
    int full_w = std::max(1, x1 - x0 - 24 - scroll_w);
    int chart_w = full_w;
    if (count <= 2) chart_w = std::min(full_w, std::max(300, static_cast<int>(chart_h * 2.4)));
    else if (count <= 3) chart_w = std::min(full_w, std::max(320, static_cast<int>(chart_h * 2.6)));

    cv::Mat buf(std::max(content_h, view_h), std::max(1, x1 - x0), CV_8UC3, cv::Scalar(248, 249, 250));
    for (int i = 0; i < count; ++i) {
      draw_chart(buf, traces_[i], 12, i * (chart_h + gap), 12 + chart_w, i * (chart_h + gap) + chart_h, values);
    }
    buf(cv::Rect(0, scroll_, buf.cols, view_h)).copyTo(canvas(chart_view_));
    for (auto& trace : traces_) {
      if (!trace.remove_valid) continue;
      trace.remove.x += x0;
      trace.remove.y += top - scroll_;
      if (trace.remove.y + trace.remove.height < top || trace.remove.y > bottom) trace.remove_valid = false;
    }
    if (scroll_max_ > 0) {
      cv::Rect track(x1 - 14, top, 10, view_h);
      cv::rectangle(canvas, track, cv::Scalar(230, 234, 236), cv::FILLED);
      int thumb_h = std::max(28, view_h * view_h / (view_h + scroll_max_));
      thumb_h = std::min(thumb_h, view_h);
      int travel = std::max(1, view_h - thumb_h);
      int thumb_y = top + travel * scroll_ / std::max(1, scroll_max_);
      cv::rectangle(canvas, cv::Rect(track.x, thumb_y, track.width, thumb_h), kAccent, cv::FILLED);
      cv::Rect up(x1 - 16, top, 14, 18);
      cv::Rect down(x1 - 16, bottom - 18, 14, 18);
      cv::rectangle(canvas, up, kSurface, cv::FILLED);
      cv::rectangle(canvas, down, kSurface, cv::FILLED);
      text_at(canvas, "^", {up.x + 2, up.y + 13}, 0.4, kInk);
      text_at(canvas, "v", {down.x + 3, down.y + 13}, 0.4, kInk);
      buttons_.push_back({"scroll_up", up});
      buttons_.push_back({"scroll_down", down});
    }
  }

  void draw_chart(cv::Mat& canvas, Trace& trace, int x0, int y0, int x1, int y1,
                  const std::vector<float>* values) {
    cv::rectangle(canvas, cv::Rect(x0, y0, x1 - x0, y1 - y0), kSurface, cv::FILLED);
    cv::rectangle(canvas, cv::Rect(x0, y0, x1 - x0, y1 - y0), kLine, 1);
    cv::rectangle(canvas, cv::Rect(x0, y0 + 8, 3, std::max(1, y1 - y0 - 16)), trace.color, cv::FILLED);
    float current = trace.history.empty() ? 0.f : trace.history.back().second;
    if (values && trace.index >= 0 && trace.index < static_cast<int>(values->size())) current = (*values)[trace.index];
    char title[64];
    std::snprintf(title, sizeof(title), "#%d  %.3f N", trace.index, current);
    text_at(canvas, title, {x0 + 12, y0 + 18}, 0.42, trace.color, 1);
    cv::Rect close_btn(x1 - 26, y0 + 6, 18, 18);
    cv::rectangle(canvas, close_btn, cv::Scalar(241, 243, 245), cv::FILLED);
    text_at(canvas, "x", {close_btn.x + 5, close_btn.y + 13}, 0.4, kMuted);
    trace.remove = close_btn;
    trace.remove_valid = true;

    int plot_x0 = x0 + 36;
    int plot_x1 = x1 - 8;
    int plot_y0 = y0 + 28;
    int plot_y1 = y1 - 16;
    if (plot_y1 - plot_y0 < 20 || plot_x1 - plot_x0 < 20) return;
    float series_peak = 0.f;
    for (const auto& sample : trace.history) series_peak = std::max(series_peak, sample.second);
    float y_max = force_scale > 0.f ? force_scale : std::max(series_peak * 1.2f, std::max(min_force, 0.05f));
    cv::line(canvas, {plot_x0, plot_y0}, {plot_x1, plot_y0}, cv::Scalar(230, 234, 236), 1);
    cv::line(canvas, {plot_x0, plot_y1}, {plot_x1, plot_y1}, cv::Scalar(230, 234, 236), 1);
    char ymax[16];
    std::snprintf(ymax, sizeof(ymax), "%.2f", y_max);
    text_at(canvas, ymax, {x0 + 4, plot_y0 + 10}, 0.32, kMuted);
    text_at(canvas, "0", {x0 + 8, plot_y1}, 0.32, kMuted);
    if (trace.history.size() < 2) return;
    std::vector<cv::Point> pts;
    pts.reserve(trace.history.size());
    int n = static_cast<int>(trace.history.size());
    int i = 0;
    for (const auto& sample : trace.history) {
      int px = plot_x0 + static_cast<int>(std::lround(static_cast<double>(i) / std::max(1, n - 1) * (plot_x1 - plot_x0)));
      float t = std::clamp(sample.second / std::max(y_max, 1e-4f), 0.f, 1.f);
      int py = plot_y1 - static_cast<int>(std::lround(t * (plot_y1 - plot_y0)));
      pts.emplace_back(px, py);
      ++i;
    }
    cv::polylines(canvas, pts, false, trace.color, 2, cv::LINE_AA);
    const char* right = time_unit == 0 ? "ms" : time_unit == 1 ? "0" : "0";
    char left[32] = "-";
    if (time_unit == 2) {
      std::snprintf(left, sizeof(left), "-%d", n - 1);
    } else {
      double span = trace.history.back().first - trace.history.front().first;
      if (time_unit == 0) std::snprintf(left, sizeof(left), "-%.0f", span * 1000.0);
      else std::snprintf(left, sizeof(left), "-%.1fs", span);
    }
    text_at(canvas, left, {plot_x0, y1 - 4}, 0.32, kMuted);
    text_at(canvas, right, {plot_x1 - 24, y1 - 4}, 0.32, kMuted);
  }
};

cv::Point map_click(const std::string& window, int x, int y, int canvas_w, int canvas_h) {
  if (x >= 0 && y >= 0 && x < canvas_w && y < canvas_h) return {x, y};
  try {
    cv::Rect image = cv::getWindowImageRect(window);
    if (image.width <= 0 || image.height <= 0) return {-1, -1};
    int ix = x, iy = y;
    if (ix < 0 || iy < 0 || ix >= image.width || iy >= image.height) return {-1, -1};
    return {ix * canvas_w / image.width, iy * canvas_h / image.height};
  } catch (...) {
    return {x, y};
  }
}

sharpa::SharpaWave* connect_first_hand(sharpa::SharpaWaveManager& manager) {
  std::this_thread::sleep_for(std::chrono::seconds(1));
  while (true) {
    for (const auto& device : manager.get_all_devices()) {
      if (device.device_type == sharpa::DeviceType::HAND) return &manager.connect(device.sn);
    }
    std::cout << "Waiting for HAND device...\n";
    std::this_thread::sleep_for(std::chrono::seconds(1));
  }
}

}  // namespace

int main(int argc, char** argv) {
  auto layout_path = find_layout(argc > 0 ? argv[0] : "");
  if (layout_path.empty()) {
    std::cerr << "eskin_display_layout_wave02_poc.py not found. Set W02_ESKIN_LAYOUT.\n";
    return 1;
  }
  Layout layout;
  if (!load_layout(layout_path, &layout)) {
    std::cerr << "Failed to parse layout: " << layout_path << "\n";
    return 1;
  }
  std::cout << "Layout " << layout_path << " points=" << layout.points.size()
            << " groups=" << layout.groups.size() << "\n";
  if (argc > 1 && std::string(argv[1]) == "--check-layout") return layout.points.size() >= 281 ? 0 : 2;

  auto& manager = sharpa::SharpaWaveManager::get_instance();
  auto* wave = connect_first_hand(manager);
  const auto info = wave->get_device_info();
  std::string variant;
  try {
    variant = wave->get_hand_variant();
  } catch (...) {
  }
  std::cout << "Connected " << info.sn << " variant=" << (variant.empty() ? "unknown" : variant) << "\n";
  if (!variant.empty() && variant != "mozi") {
    std::cout << "[warn] expected hand_variant=mozi; layout is still wave02 (281 pts).\n";
  }

  wave->start();
  auto err = wave->start_eskin();
  if (err.code != 0) {
    std::cerr << "start_eskin failed: code=" << err.code << " message=" << err.message << "\n";
    return 1;
  }

  View view(std::move(layout));
  const std::string window = "W02 E-SKIN";
  cv::namedWindow(window, cv::WINDOW_NORMAL | cv::WINDOW_GUI_NORMAL);
  cv::resizeWindow(window, kViewW, kViewH);
  cv::Size shown(kViewW, kViewH);
  std::string status = "click a contact point";
  std::pair<View*, cv::Size*> pack{&view, &shown};
  cv::setMouseCallback(
      window,
      [](int event, int x, int y, int flags, void* userdata) {
        auto* pack = static_cast<std::pair<View*, cv::Size*>*>(userdata);
        auto pt = map_click("W02 E-SKIN", x, y, pack->second->width, pack->second->height);
        if (pt.x < 0) return;
        if (event == cv::EVENT_MOUSEWHEEL) {
          pack->first->handle_wheel(pt.x, pt.y, cv::getMouseWheelDelta(flags));
          return;
        }
        if (event == cv::EVENT_LBUTTONDOWN) {
          auto msg = pack->first->handle_click(pt.x, pt.y);
          if (!msg.empty()) {
            pack->first->note = msg;
            std::cout << msg << "\n";
          }
        }
      },
      &pack);

  std::cout << "Keys: -/= curves  [/] min force  m type min force  ,/. samples  t time  c clear  j/k scroll  ESC quit\n";
  std::vector<float> last;
  bool printed = false;
  try {
    while (true) {
      auto frame = wave->fetch_eskin_frame(0.05);
      const std::vector<float>* values = nullptr;
      if (frame.channel != -1 && !frame.values.empty()) {
        last = frame.values;
        if (static_cast<int>(last.size()) == kPointCount + 4) last.erase(last.begin(), last.begin() + 4);
        view.push(last);
        values = &last;
        if (!printed) {
          auto mm = std::minmax_element(last.begin(), last.end());
          std::cout << "ELECSKIN_FORCE count=" << last.size() << " min=" << *mm.first << " max=" << *mm.second
                    << "\n";
          printed = true;
        }
        float peak = *std::max_element(last.begin(), last.end());
        char buf[160];
        std::snprintf(buf, sizeof(buf), "ch %d  frame %d  peak %.2f N  |  %s", frame.channel, frame.frame_id, peak,
                      view.note.c_str());
        status = buf;
      } else if (status.empty()) {
        status = view.note;
      }
      cv::Mat canvas = view.render(values ? &last : nullptr, status, shown);
      shown = canvas.size();
      cv::imshow(window, canvas);
      int key = cv::waitKey(10) & 0xFF;
      bool quit = false;
      view.handle_key(key == 255 ? -1 : key, &quit);
      if (quit) break;
    }
  } catch (const std::exception& ex) {
    std::cerr << ex.what() << "\n";
  }
  wave->stop_eskin();
  wave->stop();
  manager.disconnect_all();
  cv::destroyAllWindows();
  return 0;
}
