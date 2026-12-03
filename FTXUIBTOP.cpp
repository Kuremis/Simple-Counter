//
// Created by andrewd on 04.12.2026.
//
// btop-lite — монитор ресурсов Linux на FTXUI.
// Читает /proc и /sys, обновляется раз в секунду.
#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <dirent.h>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace ftxui;

// ----------------------------- структуры данных -----------------------------

struct CpuTimes {          // снимок счётчиков времени CPU из /proc/stat
  long long total = 0;     // сумма всех полей (сколько «тиков» прошло)
  long long idle = 0;      // idle + iowait (сколько из них CPU простаивал)
};

struct ProcInfo {          // одна строка таблицы процессов
  int pid = 0;
  std::string name;        // имя из /proc/<pid>/comm
  long long rss_kb = 0;    // резидентная память, КБ (/proc/<pid>/status)
};

struct SystemInfo {        // всё, что показываем на экране
  double cpu_usage = 0.0;              // общая загрузка CPU, 0..1
  std::vector<double> core_usage;      // загрузка каждого ядра, 0..1
  long long mem_total_kb = 0, mem_avail_kb = 0;
  long long swap_total_kb = 0, swap_free_kb = 0;
  double uptime_s = 0, load1 = 0, load2 = 0, load3 = 0;
  double temp_c = 0; bool has_temp = false;
  std::vector<ProcInfo> procs;         // топ процессов по памяти
};

// ------------------------------- утилиты -----------------------------------

static double clamp01(double v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

static std::string pct(double f) {                 // 0.42 -> "42%"
  char buf[16];
  std::snprintf(buf, sizeof buf, "%3.0f%%", f * 100.0);
  return buf;
}

static std::string mb(long long kb) {              // КБ -> "123.4 MB"
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.1f MB", kb / 1024.0);
  return buf;
}

static std::string num(double v) {                 // число с двумя знаками
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.2f", v);
  return buf;
}

static std::string uptime_str(double s) {          // секунды -> "3h 07m"
  int h = static_cast<int>(s) / 3600;
  int m = (static_cast<int>(s) % 3600) / 60;
  char buf[32];
  std::snprintf(buf, sizeof buf, "%dh %02dm", h, m);
  return buf;
}

static Color usage_color(double u) {               // цвет по загрузке
  if (u < 0.5) return Color::Green;
  if (u < 0.8) return Color::Yellow;
  return Color::Red;
}

// --------------------------- чтение /proc, /sys -----------------------------

// Возвращает счётчики для строк "cpu" и "cpu0..cpuN" из /proc/stat.
static std::vector<CpuTimes> read_cpu_all() {
  std::vector<CpuTimes> out;
  std::ifstream f("/proc/stat");
  std::string line;
  while (std::getline(f, line)) {
    if (line.rfind("cpu", 0) != 0) break;  // cpu-строки идут первыми
    std::istringstream ss(line);
    std::string key;
    ss >> key;                              // "cpu" или "cpu0"
    std::vector<long long> vals;
    long long v;
    while (ss >> v) vals.push_back(v);
    CpuTimes t;
    if (vals.size() > 3) t.idle = vals[3];              // idle
    if (vals.size() > 4) t.idle += vals[4];             // + iowait
    for (long long x : vals) t.total += x;              // сумма всех полей
    out.push_back(t);
  }
  return out;
}

// Загрузка = 1 - (сколько простаивали) / (сколько прошло).
static double cpu_usage_between(const CpuTimes& prev, const CpuTimes& cur) {
  long long dt = cur.total - prev.total;
  long long di = cur.idle - prev.idle;
  if (dt <= 0) return 0.0;
  return clamp01(1.0 - static_cast<double>(di) / static_cast<double>(dt));
}

class Monitor {
 public:
  // Один снимок всей системы. Дельты CPU считаются относительно прошлого вызова.
  SystemInfo sample() {
    SystemInfo info;

    // --- CPU ---
    std::vector<CpuTimes> cur = read_cpu_all();
    if (!prev_.empty() && prev_.size() == cur.size()) {
      info.cpu_usage = cpu_usage_between(prev_[0], cur[0]);
      for (size_t i = 1; i < cur.size(); ++i)
        info.core_usage.push_back(cpu_usage_between(prev_[i], cur[i]));
    }
    prev_ = std::move(cur);

    read_mem(info);
    read_uptime_load(info);
    read_temp(info);
    read_procs(info);
    return info;
  }

 private:
  std::vector<CpuTimes> prev_;

  static void read_mem(SystemInfo& info) {
    std::ifstream f("/proc/meminfo");
    std::string line;
    while (std::getline(f, line)) {
      std::istringstream ss(line);
      std::string key;
      long long v;
      if (!(ss >> key >> v)) continue;
      if (key == "MemTotal:") info.mem_total_kb = v;
      else if (key == "MemAvailable:") info.mem_avail_kb = v;
      else if (key == "SwapTotal:") info.swap_total_kb = v;
      else if (key == "SwapFree:") info.swap_free_kb = v;
    }
  }

  static void read_uptime_load(SystemInfo& info) {
    { std::ifstream f("/proc/uptime"); f >> info.uptime_s; }
    { std::ifstream f("/proc/loadavg"); f >> info.load1 >> info.load2 >> info.load3; }
  }

  static void read_temp(SystemInfo& info) {
    for (int i = 0; i < 10; ++i) {
      std::ifstream f("/sys/class/thermal/thermal_zone" + std::to_string(i) + "/temp");
      double t = 0;
      if (f >> t) { info.temp_c = t / 1000.0; info.has_temp = true; return; }
    }
  }

  static void read_procs(SystemInfo& info) {
    DIR* dir = opendir("/proc");
    if (!dir) return;
    dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
      std::string name = entry->d_name;
      bool digits = !name.empty();
      for (char c : name) if (c < '0' || c > '9') { digits = false; break; }
      if (!digits) continue;                       // пропускаем не-PID

      std::string base = "/proc/" + name;
      ProcInfo p;
      p.pid = std::stoi(name);

      { std::ifstream f(base + "/comm"); std::getline(f, p.name); }

      std::ifstream f(base + "/status");
      std::string line;
      while (std::getline(f, line)) {
        if (line.rfind("VmRSS:", 0) == 0) {        // резидентная память
          std::istringstream ss(line.substr(6));
          ss >> p.rss_kb;
          break;
        }
      }
      if (p.rss_kb > 0) info.procs.push_back(p);
    }
    closedir(dir);

    std::sort(info.procs.begin(), info.procs.end(),
              [](const ProcInfo& a, const ProcInfo& b) { return a.rss_kb > b.rss_kb; });
    if (info.procs.size() > 12) info.procs.resize(12);  // топ-12
  }
};

// ------------------------------ отрисовка ----------------------------------

static Element render(const SystemInfo& info) {
  // Заголовок
  Element header = hbox({
      text(" btop-lite ") | bold | color(Color::Black) | bgcolor(Color::Cyan),
      text("  up " + uptime_str(info.uptime_s)) | dim,
      filler(),
      text("load " + num(info.load1) + " " + num(info.load2) + " " + num(info.load3)) | dim,
  });

  // Панель CPU: общий gauge + по строке на ядро
  Elements cores;
  for (size_t i = 0; i < info.core_usage.size(); ++i) {
    double u = info.core_usage[i];
    cores.push_back(hbox({
        text("cpu" + std::to_string(i)) | size(WIDTH, EQUAL, 6) | dim,
        gauge(static_cast<float>(u)) | flex | color(usage_color(u)),
        text(" " + pct(u)) | size(WIDTH, EQUAL, 5),
    }));
  }
  Element cpu_panel = vbox({
      hbox({
          text("CPU ") | bold,
          gauge(static_cast<float>(info.cpu_usage)) | flex | color(usage_color(info.cpu_usage)),
          text(" " + pct(info.cpu_usage)),
      }),
      separator(),
      vbox(std::move(cores)) | flex,
  }) | border | flex;

  // Правая панель: память, swap, температура
  double mem_used = info.mem_total_kb
      ? 1.0 - static_cast<double>(info.mem_avail_kb) / static_cast<double>(info.mem_total_kb)
      : 0.0;
  double swap_used = info.swap_total_kb
      ? 1.0 - static_cast<double>(info.swap_free_kb) / static_cast<double>(info.swap_total_kb)
      : 0.0;

  Elements right_items;
  right_items.push_back(text("Память") | bold);
  right_items.push_back(hbox({
      gauge(static_cast<float>(mem_used)) | flex | color(usage_color(mem_used)),
      text(" " + pct(mem_used)),
  }));
  right_items.push_back(text(" " + mb(info.mem_total_kb - info.mem_avail_kb) + " / " + mb(info.mem_total_kb)) | dim);
  right_items.push_back(separator());
  right_items.push_back(text("Swap") | bold);
  right_items.push_back(hbox({
      gauge(static_cast<float>(swap_used)) | flex | color(usage_color(swap_used)),
      text(" " + pct(swap_used)),
  }));
  right_items.push_back(text(" " + mb(info.swap_total_kb - info.swap_free_kb) + " / " + mb(info.swap_total_kb)) | dim);
  if (info.has_temp) {
    right_items.push_back(separator());
    right_items.push_back(text("Температура: " + num(info.temp_c) + " °C"));
  }
  Element right_panel = vbox(std::move(right_items)) | border | size(WIDTH, EQUAL, 44);

  // Таблица процессов
  Elements rows;
  rows.push_back(hbox({
      text("PID") | size(WIDTH, EQUAL, 8) | bold,
      text("ПРОЦЕСС") | flex | bold,
      text("RSS") | size(WIDTH, EQUAL, 12) | bold,
  }));
  rows.push_back(separator());
  for (const ProcInfo& p : info.procs) {
    rows.push_back(hbox({
        text(std::to_string(p.pid)) | size(WIDTH, EQUAL, 8) | dim,
        text(p.name) | flex,
        text(mb(p.rss_kb)) | size(WIDTH, EQUAL, 12),
    }));
  }
  Element procs_panel = vbox(std::move(rows)) | border | flex;

  return vbox({
      header,
      separator(),
      hbox({cpu_panel, text(" "), right_panel}),
      procs_panel,
      text("Esc/q — выход") | dim | center,
  });
}

// -------------------------------- main -------------------------------------

int main() {
  // Fullscreen: использует альтернативный экран терминала (как btop/htop).
  auto screen = ScreenInteractive::Fullscreen();
  Monitor monitor;

  SystemInfo info = monitor.sample();   // первый снимок (дельты CPU — со второго)

  // Фоновый поток раз в секунду просит главный цикл перерисоваться.
  std::atomic<bool> running{true};
  std::thread refresher([&] {
    while (running.load()) {
      std::this_thread::sleep_for(std::chrono::seconds(1));
      screen.PostEvent(Event::Custom);   // потокобезопасно
    }
  });

  // Renderer без интерактива — просто перерисовывает состояние info.
  auto renderer = Renderer([&] { return render(info); });

  auto app = CatchEvent(renderer, [&](Event e) {
    if (e == Event::Escape || e == Event::CtrlC || e == Event::Character('q')) {
      running.store(false);
      screen.Exit();
      return true;
    }
    if (e == Event::Custom) {             // пришло от refresher-потока
      info = monitor.sample();
      return true;
    }
    return false;
  });

  screen.Loop(app);                       // блокирующий главный цикл

  running.store(false);
  refresher.join();                       // дождаться фонового потока
  return 0;
}