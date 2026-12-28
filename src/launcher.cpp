// The start-up launcher (see launcher.h): a Saturday night at the stadium, drawn with Dear ImGui (SDL3 + the renderer's
// Direct3D 11 device, gfx_d3d11.c) in the game window before the game loads. The menu is a row of felt pennants, the title
// is in varsity letters (varsity.inc), and everything wears the school colors chosen on their page. KICKOFF starts the
// game; the settings live in ncaa06.ini. Its workings come from the NFL 2K5 port's launcher.
#include "launcher.h"

extern "C" {
#include "gfx_d3d11.h"
#include "keyboard.h"
}

#include <SDL3/SDL.h>
#include <SDL3/SDL_dialog.h>
#include <d3d11.h>
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_sdl3.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

// ---- Look ---------------------------------------------------------------------------------------------------
ImVec4 Rgb(int r, int g, int b, float a = 1.0f) { return ImVec4(r / 255.0f, g / 255.0f, b / 255.0f, a); }
ImVec4 Hex(unsigned v, float a = 1.0f) { return Rgb(v >> 16 & 255, v >> 8 & 255, v & 255, a); }
ImVec4 Mix(const ImVec4& a, const ImVec4& b, float t, float alpha = 1.0f) {
  return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, alpha);
}
ImVec4 Alpha(const ImVec4& c, float a) { return ImVec4(c.x, c.y, c.z, a); }
ImU32 U32(const ImVec4& c) { return ImGui::ColorConvertFloat4ToU32(c); }

struct School { const char* key; const char* name; unsigned first, second; };
const School kSchools[] = {
    {"cardinal-gold", "Cardinal & Gold", 0x8f1d2c, 0xffc72c},   {"scarlet-gray", "Scarlet & Gray", 0xb3121d, 0xb9c0c6},
    {"crimson-cream", "Crimson & Cream", 0x7d1420, 0xf8ecc9},   {"orange-white", "Burnt Orange & White", 0xb35108, 0xf7f3ea},
    {"blue-maize", "Blue & Maize", 0x10376b, 0xffcb05},         {"blue-orange", "Royal & Orange", 0x1a3fa8, 0xf26a21},
    {"navy-silver", "Navy & Silver", 0x1a2a4a, 0xc3cbd3},       {"purple-gold", "Purple & Gold", 0x4a2380, 0xf2c13a},
    {"green-gold", "Forest & Gold", 0x14532d, 0xdcb95a},        {"garnet-black", "Garnet & Sand", 0x6d1a2d, 0xd9c08c}};
const int kSchoolCount = int(sizeof kSchools / sizeof kSchools[0]);

ImVec4 gFirst, gFirstHi, gFirstDark, gSecond;       // the school's
const ImVec4 kPanel = Rgb(0x0d, 0x11, 0x1b, 0.93f);
const ImVec4 kTile = Rgb(0x1e, 0x24, 0x33), kTileHi = Rgb(0x2c, 0x34, 0x48);
const ImVec4 kWhite = Rgb(0xf6, 0xf4, 0xee);
const ImVec4 kGrey = Rgb(0xa6, 0xad, 0xbb);
const ImVec4 kGreyDim = Rgb(0x6a, 0x72, 0x82);
const ImVec4 kWarn = Rgb(0xff, 0xc8, 0x4a);
const ImVec4 kOk = Rgb(0x6f, 0xdc, 0x7d);

const float kBodySizes[] = {14, 17, 20, 24, 29, 35, 42};
ImFont* g_body[7] = {};
ImFont* g_bold[7] = {};
float g_s = 1.0f;  // layout scale: window height / 720

ImFont* pick(ImFont* (&fonts)[7], float want) {
  int best = 0;
  for (int i = 0; i < 7; ++i)
    if (std::fabs(kBodySizes[i] - want) < std::fabs(kBodySizes[best] - want)) best = i;
  return fonts[best] ? fonts[best] : ImGui::GetIO().Fonts->Fonts[0];
}

std::string exe_dir() {
  const char* base = SDL_GetBasePath();  // with a trailing separator
  return base ? base : "";
}
std::string ini_path() { return exe_dir() + "ncaa06.ini"; }

double now_s() {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}
bool file_exists(const std::string& p) { return std::ifstream(p, std::ios::binary).good(); }

// ---- The game files: <dir>\default.xbe and its certificate ---------------------------------------------------------
struct GameCheck {
  std::string dir;
  bool ok = false;
  std::string title, region, error;
};
const char* const kNoXbe = "There is no default.xbe";
// The build this program was made from: its link time (+0x114) and entry point (+0x128). Another one's code is elsewhere.
const std::uint32_t kXbeTime = 0x428FE127u, kXbeEntry = 0xA8F9E495u;

void check_xbe(GameCheck& c, const unsigned char* head, std::size_t size) {  // default.xbe's first 4 KB
  if (!size) {
    c.error = kNoXbe;
    return;
  }
  if (size < 0x180 || std::memcmp(head, "XBEH", 4)) {
    c.error = "default.xbe is not an Xbox program";
    return;
  }
  std::uint32_t base = 0, cert = 0, time = 0, entry = 0;
  std::memcpy(&base, &head[0x104], 4);
  std::memcpy(&time, &head[0x114], 4);
  std::memcpy(&cert, &head[0x118], 4);
  std::memcpy(&entry, &head[0x128], 4);
  if (cert > base && cert - base + 0xA4 <= size) {
    const unsigned char* cb = &head[cert - base];
    std::uint32_t regions = 0;
    std::memcpy(&regions, cb + 0xA0, 4);
    for (int i = 0; i < 40; ++i) {
      const unsigned ch = unsigned(cb[0xC + i * 2] | (cb[0xD + i * 2] << 8));
      if (!ch) break;
      c.title += ch < 128 ? char(ch) : '?';
    }
    c.region = (regions & 1 ? std::string("North America, ") : "") + (regions & 2 ? "Japan, " : "") + (regions & 4 ? "Europe / Australia, " : "");
    if (c.region.size() > 2) c.region.resize(c.region.size() - 2);
  }
  if (c.title.find("NCAA Football 06") == std::string::npos) {
    c.error = "This is not NCAA Football 06 (" + (c.title.empty() ? std::string("no title") : c.title) + ")";
    return;
  }
  if (time != kXbeTime || entry != kXbeEntry) {
    c.error = "This is another or a changed release of NCAA Football 06. Only the original North American disc works";
    return;
  }
  c.ok = true;
}
void check_game(GameCheck& c, const std::string& dir) {
  c = GameCheck{};
  c.dir = dir;
  std::ifstream f(dir + "\\default.xbe", std::ios::binary);
  std::vector<unsigned char> head(0x1000);
  if (f) f.read(reinterpret_cast<char*>(head.data()), std::streamsize(head.size()));
  check_xbe(c, head.data(), std::size_t(f.gcount()));
}

#include "disc_image.inc"
#include "varsity.inc"

// ---- State --------------------------------------------------------------------------------------------------
enum Page { PageGame, PageDisplay, PageGraphics, PageControls, PageColors, PageCount };
const char* const kPageNames[PageCount] = {"GAME DAY", "DISPLAY", "GRAPHICS", "CONTROLS", "SCHOOL COLORS"};
const char* const kPageBlurbs[PageCount] = {"Game files, sound", "Window and shape", "Sharpness, smoothing", "Keyboard, gamepads", "Dress the launcher"};

struct Pick {  // a dialog's answer (it may come on another thread)
  std::mutex mutex;
  std::string picked;
};
std::string taken(Pick& p) {
  std::string s;
  std::lock_guard<std::mutex> lock(p.mutex);
  s.swap(p.picked);
  return s;
}
void SDLCALL on_pick(void* user, const char* const* files, int) {
  auto* p = static_cast<Pick*>(user);
  std::lock_guard<std::mutex> lock(p->mutex);
  p->picked = files && files[0] ? files[0] : "";
}

struct Launcher {
  NcaaSettings* s = nullptr;
  int page = PageGame;
  GameCheck game;
  char dirBuf[1024] = {};
  Pick dirPick, imagePick, imageDir;  // the dialogs' answers: the game's folder, the disc image, where to unpack it
  char imageTo[1024] = {};
  DiscImage image;
  bool imageShown = false;
  Unpacker unpack;
  bool kickoff = false, quit = false;
  SDL_Window* window = nullptr;
  std::vector<int> msaaModes;  // sample counts this GPU renders (1 always)
  double t0 = 0;
};

std::string game_dir_of(const NcaaSettings* s) {
  char buf[1100];
  ncaa_settings_game_dir(s, buf, sizeof buf);
  return buf;
}

void apply_style(int school) {
  const School& sc = kSchools[school];
  gFirst = Hex(sc.first);
  gFirstHi = Mix(gFirst, Rgb(255, 255, 255), 0.16f);
  gFirstDark = Mix(gFirst, Rgb(0, 0, 0), 0.38f);
  gSecond = Hex(sc.second);
  ImGuiStyle& st = ImGui::GetStyle();
  st = ImGuiStyle();
  st.WindowRounding = 0; st.ChildRounding = 0; st.FrameRounding = 3; st.GrabRounding = 3; st.PopupRounding = 3;
  st.WindowBorderSize = 0; st.FrameBorderSize = 0; st.ChildBorderSize = 0;
  st.FramePadding = ImVec2(10, 7);
  st.ItemSpacing = ImVec2(10, 9);
  ImVec4* c = st.Colors;
  c[ImGuiCol_Text] = kWhite;
  c[ImGuiCol_TextDisabled] = kGreyDim;
  c[ImGuiCol_WindowBg] = c[ImGuiCol_ChildBg] = Rgb(0, 0, 0, 0);
  c[ImGuiCol_PopupBg] = Rgb(0x16, 0x1b, 0x28, 0.99f);
  c[ImGuiCol_Border] = c[ImGuiCol_Separator] = Rgb(0x33, 0x3b, 0x4d);
  c[ImGuiCol_FrameBg] = c[ImGuiCol_TableHeaderBg] = kTile;
  c[ImGuiCol_FrameBgHovered] = c[ImGuiCol_ButtonHovered] = kTileHi;
  c[ImGuiCol_FrameBgActive] = Rgb(0x3a, 0x44, 0x5c);
  c[ImGuiCol_Button] = Rgb(0x26, 0x2e, 0x40);
  c[ImGuiCol_ButtonActive] = c[ImGuiCol_Header] = gFirstDark;
  c[ImGuiCol_HeaderHovered] = gFirst;
  c[ImGuiCol_HeaderActive] = gFirstHi;
  c[ImGuiCol_CheckMark] = c[ImGuiCol_NavCursor] = gSecond;
  c[ImGuiCol_ScrollbarBg] = Rgb(0, 0, 0, 0.2f);
  c[ImGuiCol_ScrollbarGrab] = kTileHi;
  c[ImGuiCol_TableBorderStrong] = c[ImGuiCol_TableBorderLight] = Rgb(0x2a, 0x31, 0x42);
  c[ImGuiCol_TableRowBg] = Rgb(0, 0, 0, 0);
  c[ImGuiCol_TableRowBgAlt] = Rgb(0xff, 0xff, 0xff, 0.04f);
}

void load_fonts() {  // Segoe UI from the system when present, else ImGui's own
  ImGuiIO& io = ImGui::GetIO();
  const char* windir = std::getenv("WINDIR");
  const std::string fonts = std::string(windir ? windir : "C:\\Windows") + "\\Fonts\\";
  auto first = [&](std::initializer_list<const char*> names) {
    for (const char* n : names)
      if (file_exists(fonts + n)) return fonts + n;
    return std::string();
  };
  const std::string regular = first({"segoeui.ttf", "arial.ttf"}), boldf = first({"segoeuib.ttf", "arialbd.ttf"});
  io.Fonts->Clear();
  ImFontConfig cfg;
  cfg.OversampleH = 2;
  auto add = [&](const std::string& file, float size) -> ImFont* {
    ImFont* f = file.empty() ? nullptr : io.Fonts->AddFontFromFileTTF(file.c_str(), size, &cfg);
    if (!f) {
      ImFontConfig d;
      d.SizePixels = size;
      f = io.Fonts->AddFontDefault(&d);
    }
    return f;
  };
  for (int i = 0; i < 7; ++i) {
    g_body[i] = add(regular, kBodySizes[i]);
    g_bold[i] = add(boldf, kBodySizes[i]);
  }
  io.FontDefault = g_body[1];
}

void text_at(ImDrawList* dl, ImFont* f, ImVec2 p, const ImVec4& c, const char* s) { dl->AddText(f, f->FontSize, p, U32(c), s); }
ImVec2 text_size(ImFont* f, const char* s) { return f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, s); }

// ---- Backdrop: the stadium at night -------------------------------------------------------------------------------
float noise(unsigned n) {  // 0..1, the same every time
  n = (n << 13) ^ n;
  n = n * (n * n * 15731u + 789221u) + 1376312589u;
  return float(n & 0xFFFFFF) / float(0x1000000);
}

void draw_backdrop(ImDrawList* dl, ImVec2 sz, double t) {
  const float w = sz.x, h = sz.y;
  const float rim = h * 0.30f, wall = h * 0.735f, turf = h * 0.755f;  // the stand's top, its wall, the grass
  // the last light of a fall evening
  dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(w, rim * 0.62f), U32(Hex(0x060a18)), U32(Hex(0x060a18)), U32(Hex(0x1a2140)), U32(Hex(0x1a2140)));
  dl->AddRectFilledMultiColor(ImVec2(0, rim * 0.62f), ImVec2(w, wall), U32(Hex(0x1a2140)), U32(Hex(0x1a2140)), U32(Hex(0x6b3a3a)), U32(Hex(0x6b3a3a)));
  // the light towers
  static const float towers[3][2] = {{0.45f, 0.44f}, {0.69f, 0.44f}, {0.93f, 0.40f}};  // (clear of the title)
  for (const auto& tower : towers) {
    const float x = w * tower[0], y = rim * tower[1], bw = 74 * g_s, bh = 26 * g_s;
    dl->AddRectFilled(ImVec2(x - 3 * g_s, y), ImVec2(x + 3 * g_s, wall), U32(Hex(0x0c1020)));
    for (int k = 7; k > 0; --k) dl->AddCircleFilled(ImVec2(x, y), k * 24 * g_s, U32(Rgb(0xff, 0xf2, 0xcf, 0.022f)), 48);
    dl->AddRectFilled(ImVec2(x - bw / 2, y - bh / 2), ImVec2(x + bw / 2, y + bh / 2), U32(Hex(0x161b2c)), 2 * g_s);
    for (int r = 0; r < 2; ++r)
      for (int c = 0; c < 6; ++c) {
        const ImVec2 b(x - bw / 2 + (c + 0.5f) * bw / 6, y - bh / 2 + (r + 0.5f) * bh / 2);
        dl->AddCircleFilled(b, 5.6f * g_s, U32(Rgb(0xff, 0xf0, 0xc8, 0.35f)), 12);
        dl->AddCircleFilled(b, 3.6f * g_s, U32(Hex(0xfffbee)), 12);
      }
  }
  // the bowl, full: whole blocks of it in the one color or the other, as a student section dresses
  std::vector<ImVec2> bowl;
  for (int i = 0; i <= 24; ++i) {
    const float x = w * i / 24.0f, u = x / w * 2 - 1;
    bowl.push_back(ImVec2(x, rim + (1 - u * u) * h * 0.075f));
  }
  for (int i = 0; i < 24; ++i) dl->AddQuadFilled(bowl[i], bowl[i + 1], ImVec2(bowl[i + 1].x, wall), ImVec2(bowl[i].x, wall), U32(Hex(0x101526)));
  const float px = 9.0f * g_s;
  const int cols = int(w / px) + 1, rows = 34;
  for (int r = 0; r < rows; ++r)
    for (int c = 0; c < cols; ++c) {
      const float x = c * px + (r & 1 ? px * 0.5f : 0), u = x / w * 2 - 1;
      const float top = rim + (1 - u * u) * h * 0.075f + 8 * g_s, y = top + (wall - top) * (r + 0.5f) / rows;
      const unsigned id = unsigned(r * 4099 + c * 131);
      const int section = int((u + 1) * 9);
      if (std::fabs((u + 1) * 9 - section - 0.5f) > 0.47f || r == 16) continue;  // the aisles
      const float n = noise(id);
      const bool second = (section % 2 == 0) == (r < 16);
      ImVec4 col = n < 0.1f ? Rgb(0xe8, 0xe4, 0xda) : n < 0.2f ? Rgb(0x2a, 0x30, 0x44) : second ? gSecond : gFirstHi;
      const float jump = std::max(0.0f, float(std::sin(t * 1.1 - u * 3.2))) ;  // the wave going round
      col = Mix(col, Rgb(0x0c, 0x10, 0x20), 0.62f - 0.22f * jump * jump * jump * jump + 0.12f * noise(id + 7));
      dl->AddRectFilled(ImVec2(x, y - jump * jump * jump * jump * 3 * g_s), ImVec2(x + px * 0.62f, y + 5.5f * g_s), U32(col), 2 * g_s);
    }
  for (int i = 0; i < 7; ++i) {  // cameras
    const double beat = t * 1.6 + i * 0.37;
    const unsigned k = unsigned(beat) * 7919u + i * 104729u;
    const float f = float(beat - std::floor(beat));
    if (f > 0.12f) continue;
    const ImVec2 p(noise(k) * w, rim + h * 0.10f + noise(k + 1) * (wall - rim - h * 0.12f));
    dl->AddCircleFilled(p, 9 * g_s, U32(Rgb(255, 255, 255, 0.20f)), 16);
    dl->AddCircleFilled(p, 2.6f * g_s, U32(Rgb(255, 255, 255, 0.95f)), 12);
  }
  // the wall, then the field from the sideline: yard lines and hash marks running to a point far behind the wall
  dl->AddRectFilled(ImVec2(0, wall), ImVec2(w, turf), U32(gFirstDark));
  dl->AddRectFilled(ImVec2(0, wall), ImVec2(w, wall + 3 * g_s), U32(gSecond));
  dl->AddRectFilledMultiColor(ImVec2(0, turf), sz, U32(Hex(0x1c5a2a)), U32(Hex(0x1c5a2a)), U32(Hex(0x2f8a3d)), U32(Hex(0x2f8a3d)));
  const float mid = w * 0.5f, spread = 2.1f, step = 108 * g_s;  // px at the wall
  auto at = [&](float x, float d) {  // d: 0 the far sideline, 1 the window's bottom
    return ImVec2(mid + (x - mid) * (1 + (spread - 1) * d), turf + (h - turf) * d);
  };
  const int n = int(mid / step) + 1;
  for (int i = -n; i <= n; ++i) {
    if (i & 1) dl->AddQuadFilled(at(mid + i * step, 0), at(mid + (i + 1) * step, 0), at(mid + (i + 1) * step, 1), at(mid + i * step, 1), U32(Rgb(0, 0, 0, 0.07f)));
    const float half = 1.3f * g_s;
    dl->AddQuadFilled(at(mid + i * step - half, 0.05f), at(mid + i * step + half, 0.05f), at(mid + i * step + half, 1), at(mid + i * step - half, 1), U32(Rgb(255, 255, 255, 0.62f)));
    for (int k = 1; k < 5; ++k)
      for (float d : {0.09f, 0.60f}) {
        const float x = mid + (i + k / 5.0f) * step;
        dl->AddLine(at(x, d), at(x, d + 0.055f), U32(Rgb(255, 255, 255, 0.50f)), 2 * g_s);
      }
  }
  dl->AddRectFilled(ImVec2(0, turf + 3 * g_s), ImVec2(w, turf + 7 * g_s), U32(Rgb(255, 255, 255, 0.75f)));
  // October: a few leaves
  static const unsigned leaf[] = {0xc8641e, 0xd9962a, 0x9c3b1c, 0xb8812b};
  for (unsigned i = 0; i < 16; ++i) {
    const float speed = 0.035f + 0.03f * noise(i * 31 + 5);
    const float v = std::fmod(float(t) * speed + noise(i * 17 + 1), 1.0f);
    const float a = float(t) * (0.8f + noise(i + 90)) + i;
    const ImVec2 p(std::fmod(noise(i * 53 + 2) + v * 0.35f, 1.0f) * w + std::sin(a) * 18 * g_s, v * h * 1.05f - 10 * g_s);
    const float c = std::cos(a) * 6 * g_s, s = std::sin(a) * 6 * g_s, f = 0.35f + 0.65f * std::fabs(std::sin(a * 1.7f));
    dl->AddQuadFilled(ImVec2(p.x + c, p.y + s), ImVec2(p.x - s * 0.5f * f, p.y + c * 0.5f * f), ImVec2(p.x - c, p.y - s), ImVec2(p.x + s * 0.5f * f, p.y - c * 0.5f * f),
                      U32(Hex(leaf[i % 4], 0.8f)));
  }
}

void draw_header(ImDrawList* dl, ImVec2 sz, const Launcher& l) {
  const float x = 48 * g_s, y = 30 * g_s, h = 54 * g_s;
  varsity_text(dl, ImVec2(x, y), h, U32(gFirst), U32(gSecond), U32(Rgb(0, 0, 0, 1)), "NCAA FOOTBALL 06");
  ImFont* sub = pick(g_bold, 17 * g_s);
  const char* line = "SATURDAY NIGHT UNDER THE LIGHTS";
  const ImVec2 lp(x + 2 * g_s, y + h + 13 * g_s);
  text_at(dl, sub, ImVec2(lp.x + 1 * g_s, lp.y + 1 * g_s), Rgb(0, 0, 0), line);
  text_at(dl, sub, lp, kWhite, line);
  const ImVec2 ls = text_size(sub, line);
  text_at(dl, sub, ImVec2(lp.x + ls.x + 18 * g_s, lp.y), gSecond, "PC EDITION");
  ImFont* f = pick(g_bold, 15 * g_s);
  const char* st = l.game.ok ? "READY TO PLAY" : "GAME FILES NEEDED";
  const ImVec2 ss = text_size(f, st);
  const ImVec2 pb(sz.x - 48 * g_s, y + 12 * g_s + ss.y + 16 * g_s), pa(pb.x - ss.x - 46 * g_s, y + 12 * g_s);
  dl->AddRectFilled(pa, pb, U32(kPanel), 4 * g_s);
  dl->AddCircleFilled(ImVec2(pa.x + 18 * g_s, (pa.y + pb.y) * 0.5f), 5 * g_s, U32(l.game.ok ? kOk : kWarn));
  text_at(dl, f, ImVec2(pa.x + 32 * g_s, pa.y + 8 * g_s), kWhite, st);
}

// ---- Widgets ---------------------------------------------------------------------------------------------------
void heading(const char* s) {
  ImGui::PushFont(pick(g_bold, 24 * g_s));
  ImGui::TextColored(kWhite, "%s", s);
  ImGui::PopFont();
  const ImVec2 p = ImGui::GetCursorScreenPos();  // the two stripes of a jersey's sleeve
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilled(ImVec2(p.x, p.y - 5 * g_s), ImVec2(p.x + 56 * g_s, p.y - 2 * g_s), U32(gSecond));
  dl->AddRectFilled(ImVec2(p.x, p.y), ImVec2(p.x + 56 * g_s, p.y + 3 * g_s), U32(gFirstHi));
  ImGui::Dummy(ImVec2(1, 8 * g_s));
}
void note(const char* s) {
  ImGui::PushStyleColor(ImGuiCol_Text, kGrey);
  ImGui::PushTextWrapPos(ImGui::GetContentRegionMax().x);
  ImGui::TextUnformatted(s);
  ImGui::PopTextWrapPos();
  ImGui::PopStyleColor();
}
void gap() { ImGui::Dummy(ImVec2(1, 10 * g_s)); }
// A row of option tiles (one chosen): label on top, a short line under it.
void tiles(const char* id, int* value, const int* values, const char* const* labels, const char* const* lines, int n) {
  const float space = 10 * g_s, w = (ImGui::GetContentRegionAvail().x - space * (n - 1)) / n, h = 62 * g_s;
  ImFont* big = pick(g_bold, 20 * g_s);
  ImFont* smallF = pick(g_body, 14 * g_s);
  for (int i = 0; i < n; ++i) {
    if (i) ImGui::SameLine(0, space);
    ImGui::PushID(id);
    ImGui::PushID(i);
    const ImVec2 p = ImGui::GetCursorScreenPos(), q(p.x + w, p.y + h);
    if (ImGui::InvisibleButton("##tile", ImVec2(w, h))) *value = values[i];
    const bool on = *value == values[i];
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, q, U32(on ? gFirst : ImGui::IsItemHovered() ? kTileHi : kTile), 4 * g_s);
    if (on) dl->AddRect(p, q, U32(gSecond), 4 * g_s, 0, 2 * g_s);
    text_at(dl, big, ImVec2(p.x + 12 * g_s, p.y + 9 * g_s), kWhite, labels[i]);
    text_at(dl, smallF, ImVec2(p.x + 12 * g_s, p.y + 13 * g_s + big->FontSize), on ? Alpha(kWhite, 0.85f) : kGrey, lines[i]);
    ImGui::PopID();
    ImGui::PopID();
  }
}

// ---- The disc image ----------------------------------------------------------------------------------------------
std::string gb(std::uint64_t b) {
  char t[32];
  std::snprintf(t, sizeof t, "%.1f GB", double(b) / 1e9);
  return t;
}
void image_picked(Launcher& l, const char* utf8) {
  if (l.unpack.running) return;
  l.image = open_image(utf8);
  l.imageShown = true;
  l.unpack.error.clear();
  std::snprintf(l.imageTo, sizeof l.imageTo, "%s", free_name(exe_dir() + "game").c_str());
  std::fprintf(stderr, "[launcher] disc image: %s, %u files, %llu bytes\n", l.image.error.empty() ? "good" : l.image.error.c_str(),
               unsigned(l.image.files.size()), static_cast<unsigned long long>(l.image.bytes));
}
void set_game_dir(Launcher& l, const std::string& dir) {
  l.s->game_dir[0] = 0;
  if (_stricmp(game_dir_of(l.s).c_str(), dir.c_str())) std::snprintf(l.s->game_dir, sizeof l.s->game_dir, "%s", dir.c_str());
  std::snprintf(l.dirBuf, sizeof l.dirBuf, "%s", l.s->game_dir);
}
void dialogs_poll(Launcher& l) {
  const std::string dir = taken(l.dirPick), at = taken(l.imagePick), to = taken(l.imageDir);
  if (!dir.empty() && !l.unpack.running) set_game_dir(l, dir);
  if (!at.empty()) image_picked(l, at.c_str());
  if (!to.empty() && !l.unpack.running) {
    l.unpack.error.clear();
    std::snprintf(l.imageTo, sizeof l.imageTo, "%s", free_name(to + (to.back() == '\\' ? "" : "\\") + "NCAA Football 06").c_str());
  }
  if (!l.unpack.running || !l.unpack.ended) return;
  l.unpack.thread.join();
  l.unpack.running = false;
  std::fprintf(stderr, "[launcher] unpacking to %s: %s, %.1f s\n", l.unpack.to.c_str(), l.unpack.error.empty() ? "done" : l.unpack.error.c_str(),
               now_s() - l.unpack.t0);
  if (!l.unpack.error.empty()) return;
  set_game_dir(l, l.unpack.to);
  check_game(l.game, game_dir_of(l.s));
  l.imageShown = false;
  ncaa_settings_save(l.s);
}
void image_section(Launcher& l) {
  Unpacker& u = l.unpack;
  if (u.running) {
    const std::uint64_t done = u.done;
    const double part = u.total ? double(done) / double(u.total) : 0, t = now_s() - u.t0;
    char line[96];
    if (part > 0.02 && part < 1) std::snprintf(line, sizeof line, "%d%%, %d s left", int(part * 100), int(t / part * (1 - part)) + 1);
    else std::snprintf(line, sizeof line, "%d%%", int(part * 100));
    ImGui::TextWrapped("Unpacking %s of %s into %s", gb(done).c_str(), gb(u.total).c_str(), u.to.c_str());
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, gFirstHi);
    ImGui::ProgressBar(float(part), ImVec2(-1, 30 * g_s), line);
    ImGui::PopStyleColor();
    // (at the right: UNPACK was at the left, and a double click on it must not stop it again)
    ImGui::SetCursorPosX(ImGui::GetContentRegionMax().x - ImGui::CalcTextSize(" STOP ").x - 2 * ImGui::GetStyle().FramePadding.x);
    if (ImGui::Button(" STOP ")) u.stop = true;
    return;
  }
  static const SDL_DialogFileFilter kinds[] = {{"Xbox disc image", "iso;xiso;img;bin"}, {"All files", "*"}};
  if (ImGui::Button(" CHOOSE DISC IMAGE (.ISO) ")) SDL_ShowOpenFileDialog(on_pick, &l.imagePick, l.window, kinds, 2, nullptr, false);
  if (!l.imageShown) {
    note("Unpacked once, about 3.8 GB; the game then runs from that folder. You can also drop the file on this window.");
    return;
  }
  ImGui::SameLine(0, 16 * g_s);
  ImGui::AlignTextToFramePadding();
  {
    const std::wstring n = l.image.file.substr(l.image.file.find_last_of(L"\\/") + 1);
    std::string t(n.size() * 4 + 1, 0);
    t.resize(std::size_t(WideCharToMultiByte(CP_UTF8, 0, n.c_str(), int(n.size()), &t[0], int(t.size()), nullptr, nullptr)));
    ImGui::TextUnformatted(t.c_str());
  }
  if (!l.image.error.empty()) {
    ImGui::PushStyleColor(ImGuiCol_Text, kWarn);
    ImGui::TextWrapped("%s", l.image.error.c_str());
    ImGui::PopStyleColor();
    return;
  }
  ULARGE_INTEGER room{};
  std::string up = l.imageTo;
  up = up.substr(0, up.find_last_of('\\') + 1);
  const bool known = GetDiskFreeSpaceExA(up.c_str(), &room, nullptr, nullptr) != 0;
  const bool fits = !known || room.QuadPart > l.image.bytes + (64ull << 20);
  ImGui::TextWrapped("%s, %s. It goes into %s", l.image.game.title.c_str(), gb(l.image.bytes).c_str(), l.imageTo);
  if (!fits) ImGui::TextColored(kWarn, "Not enough room there: %s free", gb(room.QuadPart).c_str());
  if (!u.error.empty()) ImGui::TextColored(kWarn, "%s", u.error.c_str());
  bool plain = true;  // the game opens its files by the system's own letters
  for (const char* p = l.imageTo; *p; ++p) plain = plain && static_cast<unsigned char>(*p) < 128;
  if (!plain) ImGui::TextColored(kWarn, "The game can't use a folder with accents or other special letters in its name. Choose another one");
  ImGui::BeginDisabled(!fits || !plain);
  if (ImGui::Button(" UNPACK ")) u.start(l.image, l.imageTo);
  ImGui::EndDisabled();
  ImGui::SameLine();
  if (ImGui::Button(" ANOTHER FOLDER ")) SDL_ShowOpenFolderDialog(on_pick, &l.imageDir, l.window, up.c_str(), false);
}

// ---- Pages -----------------------------------------------------------------------------------------------------
void page_game(Launcher& l) {
  NcaaSettings& s = *l.s;
  heading("GAME FILES");
  if (l.game.ok) {
    ImGui::TextColored(kOk, "%s", l.game.title.c_str());
    ImGui::SameLine();
    ImGui::TextColored(kGrey, "%s, in %s", l.game.region.c_str(), l.game.dir.c_str());
  } else {
    ImGui::PushStyleColor(ImGuiCol_Text, kWarn);
    ImGui::TextWrapped("%s", l.game.error == kNoXbe ? "No game files found yet." : l.game.error.c_str());
    ImGui::PopStyleColor();
    ImGui::TextColored(kGreyDim, "Looked in %s", l.game.dir.c_str());
  }
  note("The folder with your disc's files (default.xbe and what is beside it). Leave it empty to look next to the program.");
  ImGui::BeginDisabled(l.unpack.running);
  ImGui::SetNextItemWidth(-ImGui::CalcTextSize(" BROWSE ").x - ImGui::GetStyle().ItemSpacing.x - 2 * ImGui::GetStyle().FramePadding.x);
  if (ImGui::InputTextWithHint("##dir", "Found by itself", l.dirBuf, sizeof l.dirBuf)) std::snprintf(s.game_dir, sizeof s.game_dir, "%s", l.dirBuf);
  ImGui::SameLine();
  if (ImGui::Button(" BROWSE ")) {
    const std::string start = game_dir_of(&s);
    SDL_ShowOpenFolderDialog(on_pick, &l.dirPick, l.window, start.c_str(), false);
  }
  ImGui::EndDisabled();
  gap();
  heading("DISC IMAGE");
  image_section(l);
  gap();
  heading("OPTIONS");
  bool sound = !s.mute, show = s.show_launcher != 0;
  if (ImGui::Checkbox("Sound", &sound)) s.mute = !sound;
  ImGui::SameLine(0, 40 * g_s);
  if (ImGui::Checkbox("Show this launcher first", &show)) s.show_launcher = show;
  note("Escape during the game always brings you back here. A game being played is not kept, so save first.");
}

void page_display(Launcher& l) {
  NcaaSettings& s = *l.s;
  heading("PICTURE SHAPE");
  {
    static const int v[] = {NCAA_ASPECT_4_3, NCAA_ASPECT_16_9, NCAA_ASPECT_STRETCH};
    static const char* const lab[] = {"4:3", "16:9", "STRETCH"};
    static const char* const ln[] = {"The standard picture", "The game's widescreen", "Fill the window"};
    tiles("aspect", &s.aspect, v, lab, ln, 3);
  }
  note(s.aspect == NCAA_ASPECT_16_9 ? "The game's own widescreen: the camera shows more of the field to both sides. Menus and the title are stretched to fit."
       : s.aspect == NCAA_ASPECT_STRETCH ? "The 4:3 picture, pulled to the window's shape, whatever that is."
                                         : "Black bars where the window is wider or taller than the picture.");
  gap();
  heading("WINDOW");
  {
    static const int v[] = {0, 1};
    static const char* const lab[] = {"WINDOW", "FULL SCREEN"};
    static const char* const ln[] = {"Resize it as you like", "The whole display"};
    tiles("mode", &s.fullscreen, v, lab, ln, 2);
  }
  note("F11 switches during the game.");
  if (s.fullscreen) return;
  struct Size { int w, h; };
  static const Size k43[] = {{960, 720}, {1280, 960}, {1440, 1080}, {1600, 1200}, {1920, 1440}};
  static const Size k169[] = {{1280, 720}, {1600, 900}, {1920, 1080}, {2560, 1440}};
  const bool wide = s.aspect != NCAA_ASPECT_4_3;
  const Size* list = wide ? k169 : k43;
  char cur[32];
  std::snprintf(cur, sizeof cur, "%d x %d", s.window_w, s.window_h);
  ImGui::Spacing();
  ImGui::AlignTextToFramePadding();
  ImGui::TextColored(kGrey, "Window size");
  ImGui::SameLine(140 * g_s);
  ImGui::SetNextItemWidth(220 * g_s);
  if (ImGui::BeginCombo("##size", cur)) {
    for (int i = 0; i < (wide ? 4 : 5); ++i) {
      char b[32];
      std::snprintf(b, sizeof b, "%d x %d", list[i].w, list[i].h);
      if (ImGui::Selectable(b, s.window_w == list[i].w && s.window_h == list[i].h)) s.window_w = list[i].w, s.window_h = list[i].h;
    }
    ImGui::EndCombo();
  }
}

void page_graphics(Launcher& l) {
  NcaaSettings& s = *l.s;
  heading("RESOLUTION");
  {
    static const int v[] = {0, 1, 2, 3, 4, 6};
    static const char* const lab[] = {"AUTO", "1x", "2x", "3x", "4x", "6x"};
    static const char* const ln[] = {"Fit the window", "640 x 480", "1280 x 960", "1920 x 1440", "2560 x 1920", "3840 x 2880"};
    tiles("scale", &s.scale, v, lab, ln, 6);
  }
  note("Multiples of what the Xbox drew. Higher is sharper and works the graphics card harder.");
  gap();
  heading("ANTIALIASING");
  {
    int v[4], n = 0;
    const char *lab[4], *ln[4];
    static const char* const names[] = {"OFF", "2x", "4x", "8x"};
    static const char* const lines[] = {"As the Xbox drew it", "Smoother edges", "Smooth edges", "Smoothest edges"};
    for (int m : l.msaaModes) {
      const int k = m == 1 ? 0 : m == 2 ? 1 : m == 4 ? 2 : 3;
      v[n] = m; lab[n] = names[k]; ln[n] = lines[k]; ++n;
    }
    tiles("msaa", &s.msaa, v, lab, ln, n);
  }
  gap();
  heading("TEXTURE FILTERING");
  {
    static const int v[] = {1, 2, 4, 8, 16};
    static const char* const lab[] = {"OFF", "2x", "4x", "8x", "16x"};
    static const char* const ln[] = {"The game's own", "", "", "", "Sharpest"};
    tiles("aniso", &s.aniso, v, lab, ln, 5);
  }
  note("Keeps the turf and the yard lines sharp far down the field.");
}

void page_controls(Launcher&) {
  heading("GAMEPADS");
  int count = 0;
  SDL_JoystickID* ids = SDL_GetGamepads(&count);
  if (!count) note("None connected. You can connect one now or during the game.");
  for (int i = 0; i < count; ++i) {
    const char* name = SDL_GetGamepadNameForID(ids[i]);
    ImGui::TextColored(kOk, "Player %d", i + 1);
    ImGui::SameLine(110 * g_s);
    ImGui::TextUnformatted(name ? name : "Gamepad");
  }
  SDL_free(ids);
  gap();
  heading("KEYBOARD");
  ImGui::PushFont(pick(g_body, 16 * g_s));
  if (ImGui::BeginTable("keys", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchSame)) {
    for (int i = 0; i < 2; ++i) ImGui::TableSetupColumn("Key"), ImGui::TableSetupColumn("Xbox controller");
    ImGui::TableHeadersRow();
    std::vector<std::pair<std::string, std::string>> rows;
    for (std::size_t i = 0; i < xbox_key_map_count; ++i) rows.emplace_back(xbox_key_map[i].keys, xbox_key_map[i].guest);
    rows.emplace_back("F11", "Full screen on / off");
    rows.emplace_back("Escape", "Back to this launcher");
    const std::size_t half = (rows.size() + 1) / 2;
    for (std::size_t r = 0; r < half; ++r) {
      ImGui::TableNextRow();
      for (int c = 0; c < 2; ++c) {
        const std::size_t i = r + c * half;
        if (i >= rows.size()) break;
        ImGui::TableSetColumnIndex(c * 2);
        ImGui::TextColored(gSecond, "%s", rows[i].first.c_str());
        ImGui::TableSetColumnIndex(c * 2 + 1);
        ImGui::TextUnformatted(rows[i].second.c_str());
      }
    }
    ImGui::EndTable();
  }
  ImGui::PopFont();
}

void page_colors(Launcher& l) {
  heading("SCHOOL COLORS");
  note("Pick your side. This dresses the launcher and its crowd; the game keeps its own teams and uniforms.");
  ImGui::Spacing();
  const float space = 14 * g_s, w = (ImGui::GetContentRegionAvail().x - space) / 2, h = 62 * g_s;
  ImFont* f = pick(g_bold, 18 * g_s);
  for (int i = 0; i < kSchoolCount; ++i) {
    if (i & 1) ImGui::SameLine(0, space);
    ImGui::PushID(i);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    if (ImGui::InvisibleButton("##school", ImVec2(w, h))) l.s->colors = i;
    const bool on = l.s->colors == i;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), U32(on || ImGui::IsItemHovered() ? kTileHi : kTile), 4 * g_s);
    const ImVec2 a(p.x + 14 * g_s, p.y + 9 * g_s), b(p.x + 104 * g_s, p.y + h * 0.5f), c(a.x, p.y + h - 9 * g_s);
    dl->AddTriangleFilled(a, b, c, U32(Hex(kSchools[i].first)));
    dl->AddRectFilled(a, ImVec2(a.x + 9 * g_s, c.y), U32(Hex(kSchools[i].second)));
    dl->AddTriangle(a, b, c, U32(Hex(kSchools[i].second)), 2 * g_s);
    if (on) dl->AddRect(p, ImVec2(p.x + w, p.y + h), U32(gSecond), 4 * g_s, 0, 2 * g_s);
    text_at(dl, f, ImVec2(p.x + 120 * g_s, p.y + (h - f->FontSize) * 0.5f), kWhite, kSchools[i].name);
    ImGui::PopID();
  }
}

// ---- The frame ---------------------------------------------------------------------------------------------------
void draw_pennant(ImDrawList* dl, ImVec2 p, float w, float h, bool on, bool hov) {
  const float cut = h * 0.17f;
  const ImVec2 q[4] = {p, ImVec2(p.x + w, p.y + cut), ImVec2(p.x + w, p.y + h - cut), ImVec2(p.x, p.y + h)};
  const ImVec4 felt = on ? gFirst : hov ? Mix(gFirstDark, gFirst, 0.45f, 0.97f) : Alpha(Mix(gFirstDark, Rgb(0x0d, 0x11, 0x1b), 0.55f), 0.95f);
  dl->AddConvexPolyFilled(q, 4, U32(felt));
  dl->AddRectFilled(p, ImVec2(p.x + 10 * g_s, p.y + h), U32(on ? gSecond : Mix(gSecond, Rgb(0, 0, 0), 0.4f)));
  if (on) dl->AddPolyline(q, 4, U32(gSecond), ImDrawFlags_Closed, 2 * g_s);
  for (int k = 0; k < 2; ++k)  // its ties
    dl->AddCircleFilled(ImVec2(p.x + 5 * g_s, p.y + (k ? h - 9 * g_s : 9 * g_s)), 2 * g_s, U32(Rgb(0x10, 0x14, 0x20)), 8);
}

void draw_launcher(Launcher& l, double t) {
  const ImVec2 sz = ImGui::GetIO().DisplaySize;
  ImDrawList* bg = ImGui::GetBackgroundDrawList();
  draw_backdrop(bg, sz, t);
  draw_header(bg, sz, l);

  const float top = 140 * g_s, left = 48 * g_s, navW = 250 * g_s, bottom = sz.y - 120 * g_s;
  ImGui::SetNextWindowPos(ImVec2(0, 0));
  ImGui::SetNextWindowSize(sz);
  ImGui::Begin("##launcher", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground |
                                          ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  ImFont* navF = pick(g_bold, 20 * g_s);
  ImFont* navS = pick(g_body, 14 * g_s);
  for (int i = 0; i < PageCount; ++i) {
    const float h = 72 * g_s;
    const ImVec2 p(left, top + i * (h + 10 * g_s));
    ImGui::SetCursorScreenPos(p);
    ImGui::PushID(i);
    if (ImGui::InvisibleButton("##nav", ImVec2(navW, h))) l.page = i;
    ImGui::PopID();
    draw_pennant(dl, p, navW, h, l.page == i, ImGui::IsItemHovered());
    const float y = p.y + (h - navF->FontSize - navS->FontSize - 3 * g_s) * 0.5f;
    text_at(dl, navF, ImVec2(p.x + 26 * g_s, y), kWhite, kPageNames[i]);
    text_at(dl, navS, ImVec2(p.x + 26 * g_s, y + navF->FontSize + 3 * g_s), l.page == i ? Alpha(kWhite, 0.85f) : kGrey, kPageBlurbs[i]);
  }

  const ImVec2 pa(left + navW + 20 * g_s, top), pb(sz.x - 48 * g_s, bottom);
  dl->AddRectFilled(pa, pb, U32(kPanel), 4 * g_s);
  dl->AddRectFilled(pa, ImVec2(pb.x, pa.y + 4 * g_s), U32(gFirstHi));
  dl->AddRectFilled(ImVec2(pa.x, pa.y + 6 * g_s), ImVec2(pb.x, pa.y + 8 * g_s), U32(gSecond));
  ImGui::SetCursorScreenPos(ImVec2(pa.x + 28 * g_s, pa.y + 26 * g_s));
  ImGui::BeginChild("##page", ImVec2(pb.x - pa.x - 56 * g_s, pb.y - pa.y - 40 * g_s), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
  ImGui::PushFont(pick(g_body, 17 * g_s));
  switch (l.page) {
    case PageGame: page_game(l); break;
    case PageDisplay: page_display(l); break;
    case PageGraphics: page_graphics(l); break;
    case PageColors: page_colors(l); break;
    default: page_controls(l); break;
  }
  ImGui::PopFont();
  ImGui::EndChild();

  // the bottom: a summary, QUIT and KICKOFF
  const bool can = l.game.ok && !l.unpack.running;
  {
    ImFont* f = pick(g_body, 15 * g_s);
    const NcaaSettings& s = *l.s;
    auto times = [](int n, const char* off) { return n > 1 ? std::to_string(n) + "x" : std::string(off); };
    char line[256];
    std::snprintf(line, sizeof line, "%s   |   %s   |   Resolution %s   |   AA %s   |   Filtering %s   |   Sound %s",
                  s.aspect == NCAA_ASPECT_16_9 ? "16:9" : s.aspect == NCAA_ASPECT_STRETCH ? "Stretched" : "4:3",
                  s.fullscreen ? "Full screen" : (std::to_string(s.window_w) + " x " + std::to_string(s.window_h)).c_str(),
                  s.scale ? (std::to_string(s.scale) + "x").c_str() : "auto", times(s.msaa, "off").c_str(), times(s.aniso, "off").c_str(), s.mute ? "off" : "on");
    const float by = bottom + 28 * g_s;
    const ImVec2 ls = text_size(f, line);
    dl->AddRectFilled(ImVec2(left, by + 4 * g_s), ImVec2(left + ls.x + 24 * g_s, by + 34 * g_s), U32(Rgb(0, 0, 0, 0.62f)), 3 * g_s);
    text_at(dl, f, ImVec2(left + 12 * g_s, by + 19 * g_s - ls.y * 0.5f), kWhite, line);

    const ImVec2 ks(250 * g_s, 66 * g_s), qs(110 * g_s, 66 * g_s);
    const ImVec2 kp(sz.x - 48 * g_s - ks.x, bottom + 14 * g_s), qp(kp.x - 14 * g_s - qs.x, kp.y);
    ImGui::SetCursorScreenPos(qp);
    if (ImGui::InvisibleButton("##quit", qs)) l.quit = true;
    dl->AddRectFilled(qp, ImVec2(qp.x + qs.x, qp.y + qs.y), U32(ImGui::IsItemHovered() ? kTileHi : kPanel), 4 * g_s);
    ImFont* qf = pick(g_bold, 20 * g_s);
    const ImVec2 qt = text_size(qf, "QUIT");
    text_at(dl, qf, ImVec2(qp.x + (qs.x - qt.x) * 0.5f, qp.y + (qs.y - qt.y) * 0.5f), kWhite, "QUIT");

    ImGui::SetCursorScreenPos(kp);
    ImGui::BeginDisabled(!can);
    if (ImGui::InvisibleButton("##kickoff", ks)) l.kickoff = true;
    ImGui::EndDisabled();
    const bool kh = ImGui::IsItemHovered() && can;
    const ImVec2 ke(kp.x + ks.x, kp.y + ks.y);
    if (can) {
      const float g = 5 * g_s * float(0.5 + 0.5 * std::sin(t * 3.0));
      dl->AddRectFilled(ImVec2(kp.x - g, kp.y - g), ImVec2(ke.x + g, ke.y + g), U32(Alpha(gSecond, 0.35f)), 7 * g_s);
    }
    dl->AddRectFilled(kp, ke, U32(!can ? kTile : kh ? gFirstHi : gFirst), 5 * g_s);
    dl->AddRect(ImVec2(kp.x + 5 * g_s, kp.y + 5 * g_s), ImVec2(ke.x - 5 * g_s, ke.y - 5 * g_s), U32(can ? gSecond : kGreyDim), 3 * g_s, 0, 2 * g_s);
    const float vh = 32 * g_s, vw = varsity_width("KICKOFF", vh);
    varsity_text(dl, ImVec2(kp.x + (ks.x - vw) * 0.5f, kp.y + (ks.y - vh) * 0.5f), vh, U32(can ? kWhite : kGreyDim), U32(can ? gFirstDark : kPanel), U32(Rgb(0, 0, 0)), "KICKOFF");
  }
  ImGui::End();

  // Enter and a gamepad's Start = KICKOFF (Enter on a control chosen with the arrows presses that); the shoulders turn the page
  if (can && (ImGui::IsKeyPressed(ImGuiKey_GamepadStart, false) ||
              (ImGui::IsKeyPressed(ImGuiKey_Enter, false) && !ImGui::GetIO().WantTextInput && !ImGui::GetIO().NavVisible)))
    l.kickoff = true;
  if (ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false)) l.page = (l.page + PageCount - 1) % PageCount;
  if (ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false)) l.page = (l.page + 1) % PageCount;
}

int clamp_choice(int v, std::initializer_list<int> allowed) {
  for (int a : allowed)
    if (a == v) return v;
  return 1;
}

// NCAA_LAUNCHER_MOUSE (launcher.h), on top of whatever SDL reported this frame. The file of a picture to take, or "".
std::string test_mouse(double t) {
  struct Ev { double at; std::string what, rest; };
  static std::vector<Ev> evs;
  static bool read = false;
  static std::size_t next = 0;
  static float mx = -1, my = -1;
  if (!read) {
    read = true;
    const char* e = std::getenv("NCAA_LAUNCHER_MOUSE");
    const std::string s = e ? e : "";
    for (std::size_t p = 0; p < s.size();) {
      const std::size_t q = std::min(s.find(',', p), s.size());
      const std::string one = s.substr(p, q - p);
      p = q + 1;
      const std::size_t c1 = one.find(':'), c2 = one.find(':', c1 + 1);
      if (c1 != std::string::npos && c2 != std::string::npos) evs.push_back({std::atof(one.c_str()) / 1000.0, one.substr(c1 + 1, c2 - c1 - 1), one.substr(c2 + 1)});
    }
  }
  if (evs.empty()) return "";
  std::string shot;
  int button = -1;
  if (next < evs.size() && t >= evs[next].at) {
    const Ev& v = evs[next++];
    if (v.what == "shot") shot = v.rest;
    else std::sscanf(v.rest.c_str(), "%f:%f", &mx, &my), button = v.what == "down" ? 1 : v.what == "up" ? 0 : -1;
  }
  ImGui::GetIO().AddMousePosEvent(mx, my);
  if (button >= 0) ImGui::GetIO().AddMouseButtonEvent(0, button == 1);
  return shot;
}

}  // namespace

// ---- Settings file -----------------------------------------------------------------------------------------------
extern "C" void ncaa_settings_load(NcaaSettings* s) {
  std::memset(s, 0, sizeof *s);
  s->window_w = 1280; s->window_h = 960;
  s->msaa = s->aniso = 1;
  s->show_launcher = 1;
  std::ifstream f(ini_path());
  std::string line;
  while (std::getline(f, line)) {
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
    const std::size_t eq = line.find('=');
    if (eq == std::string::npos || line[0] == ';' || line[0] == '#') continue;
    const std::string k = line.substr(0, eq), v = line.substr(eq + 1);
    const int n = std::atoi(v.c_str());
    if (k == "game") std::snprintf(s->game_dir, sizeof s->game_dir, "%s", v.c_str());
    else if (k == "saves") std::snprintf(s->save_dir, sizeof s->save_dir, "%s", v.c_str());
    else if (k == "fullscreen") s->fullscreen = n != 0;
    else if (k == "window") { int w = 0, h = 0; if (std::sscanf(v.c_str(), "%dx%d", &w, &h) == 2 && w >= 320 && h >= 240) s->window_w = w, s->window_h = h; }
    else if (k == "aspect") s->aspect = v == "16:9" ? NCAA_ASPECT_16_9 : v == "stretch" ? NCAA_ASPECT_STRETCH : NCAA_ASPECT_4_3;
    else if (k == "msaa") s->msaa = clamp_choice(n, {1, 2, 4, 8});
    else if (k == "aniso") s->aniso = clamp_choice(n, {1, 2, 4, 8, 16});
    else if (k == "resolution") s->scale = n < 1 ? 0 : std::min(n, 8);
    else if (k == "mute") s->mute = n != 0;
    else if (k == "launcher") s->show_launcher = n != 0;
    else if (k == "colors")
      for (int i = 0; i < kSchoolCount; ++i)
        if (v == kSchools[i].key) s->colors = i;
  }
}

extern "C" void ncaa_settings_save(const NcaaSettings* s) {
  const std::string tmp = ini_path() + ".tmp";  // a whole file or none
  std::ofstream f(tmp, std::ios::trunc);
  f << "; NCAA Football 06 (PC) settings, written by the launcher\n"
    << "game=" << s->game_dir << "\nsaves=" << s->save_dir << "\nfullscreen=" << s->fullscreen << "\nwindow=" << s->window_w << "x" << s->window_h
    << "\naspect=" << (s->aspect == NCAA_ASPECT_16_9 ? "16:9" : s->aspect == NCAA_ASPECT_STRETCH ? "stretch" : "4:3") << "\nmsaa=" << s->msaa
    << "\naniso=" << s->aniso << "\nresolution=" << (s->scale ? std::to_string(s->scale) : "auto") << "\nmute=" << s->mute
    << "\nlauncher=" << s->show_launcher << "\ncolors=" << kSchools[s->colors].key << "\n";
  f.close();
  std::error_code ec;
  if (f) std::filesystem::rename(tmp, ini_path(), ec);
  if (!f || ec) std::fprintf(stderr, "[launcher] could not write %s\n", ini_path().c_str());
}

extern "C" void ncaa_settings_game_dir(const NcaaSettings* s, char* out, int size) {
  std::string d = s->game_dir;
  if (d.empty()) {
    const std::string home = exe_dir();
    std::string up = home;
    while (d.empty() && !up.empty()) {  // up ends in '\'
      for (const char* n : {"game_files", "game"})
        if (d.empty() && file_exists(up + n + "\\default.xbe")) d = up + n;
      up.pop_back();
      up.resize(up.find_last_of('\\') + 1);
    }
    if (d.empty()) d = home + "game";
  }
  while (d.size() > 3 && (d.back() == '\\' || d.back() == '/')) d.pop_back();
  std::snprintf(out, std::size_t(size), "%s", d.c_str());
}

// ---- The loop ----------------------------------------------------------------------------------------------------
extern "C" int ncaa_launcher_run(NcaaSettings* s) {
  Launcher l;
  l.s = s;
  l.window = static_cast<SDL_Window*>(gfx_window());
  SDL_SetWindowMinimumSize(l.window, 640, 480);
  std::snprintf(l.dirBuf, sizeof l.dirBuf, "%s", s->game_dir);
  check_game(l.game, game_dir_of(s));
  l.t0 = now_s();
  auto* dev = static_cast<ID3D11Device*>(gfx_d3d_device());
  l.msaaModes.push_back(1);
  for (UINT m : {2u, 4u, 8u}) {
    UINT q1 = 0, q2 = 0;
    dev->CheckMultisampleQualityLevels(DXGI_FORMAT_B8G8R8A8_UNORM, m, &q1);
    dev->CheckMultisampleQualityLevels(DXGI_FORMAT_D24_UNORM_S8_UINT, m, &q2);
    if (q1 && q2) l.msaaModes.push_back(int(m));
  }
  if (std::find(l.msaaModes.begin(), l.msaaModes.end(), s->msaa) == l.msaaModes.end()) s->msaa = l.msaaModes.back();
  double testEnd = -1;
  bool testQuit = false;
  if (const char* lt = std::getenv("NCAA_LAUNCHER_TEST")) {
    testEnd = std::atof(lt);
    if (const char* c = std::strchr(lt, ':')) l.page = std::clamp(std::atoi(c + 1), 0, PageCount - 1);
    testQuit = std::strstr(lt, "quit") != nullptr;
  }
  std::fprintf(stderr, "[launcher] open: game %s (%s)\n", l.game.dir.c_str(), l.game.ok ? l.game.title.c_str() : l.game.error.c_str());

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
  io.IniFilename = nullptr;  // (no imgui.ini next to the game)
  load_fonts();
  int dressed = -1;
  ImGui_ImplSDL3_InitForD3D(l.window);
  ImGui_ImplDX11_Init(dev, static_cast<ID3D11DeviceContext*>(gfx_d3d_context()));
  if (const char* im = SDL_getenv("NCAA_LAUNCHER_IMAGE")) image_picked(l, im);  // (SDL's: UTF-8)

  bool closed = false;
  while (!l.kickoff && !l.quit && !closed) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      ImGui_ImplSDL3_ProcessEvent(&e);
      if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) closed = true;
      if (e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) gfx_window_resized();
      if (e.type == SDL_EVENT_DROP_FILE && e.drop.data) l.page = PageGame, image_picked(l, e.drop.data);
    }
    dialogs_poll(l);
    if (game_dir_of(s) != l.game.dir) check_game(l.game, game_dir_of(s));
    if (dressed != s->colors) apply_style(dressed = s->colors);
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    const double t = now_s() - l.t0;
    const std::string shot = test_mouse(t);
    ImGui::NewFrame();
    g_s = std::clamp(std::min(io.DisplaySize.y / 720.0f, io.DisplaySize.x / 1120.0f), 0.55f, 3.0f);
    draw_launcher(l, t);
    if (testEnd >= 0 && t >= testEnd) (testQuit ? l.quit : l.kickoff) = true;
    ImGui::Render();
    gfx_ui_frame_begin();
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    if (!shot.empty()) gfx_save_backbuffer_bmp(shot.c_str());
    if (const char* last = std::getenv("NCAA_LAUNCHER_SHOT"); last && testEnd >= 0 && (l.kickoff || l.quit)) gfx_save_backbuffer_bmp(last);
    gfx_ui_frame_end();
  }
  if (l.unpack.running) l.unpack.cancel();
  ImGui_ImplDX11_Shutdown();
  ImGui_ImplSDL3_Shutdown();
  ImGui::DestroyContext();
  ncaa_settings_save(s);
  std::fprintf(stderr, "[launcher] %s\n", l.kickoff ? "kickoff" : closed ? "window closed" : "quit");
  if (!l.kickoff) return 0;
  gfx_ui_frame_begin();  // black while the game loads, not the launcher's last picture
  gfx_ui_frame_end();
  return 1;
}
