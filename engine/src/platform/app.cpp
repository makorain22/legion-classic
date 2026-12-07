#include "pioneer/core/profiler.hpp"
#include "pioneer/platform/app.hpp"

#include <algorithm>
#include <utility>

#include <glad/gl.h>
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>

#include "pioneer/assets/image.hpp"
#include "pioneer/core/log.hpp"
#include "pioneer/render/gl.hpp"

namespace pioneer {

namespace {
constexpr double kTickSeconds = 1.0 / 15.0;
constexpr int kMaxTicksPerFrame = 4;

void applyImGuiStyle() {
  // 9.22: a modern dark look - slate glass, soft rounding, thin light borders, a warm accent - in place of the
  // brass-and-olive period style.
  ImGuiStyle& s = ImGui::GetStyle();
  ImGui::StyleColorsDark();
  s.WindowRounding = 6;
  s.ChildRounding = 4;
  s.FrameRounding = 3;
  s.PopupRounding = 4;
  s.ScrollbarRounding = 6;
  s.GrabRounding = 3;
  s.TabRounding = 3;
  s.WindowBorderSize = 1;
  s.FrameBorderSize = 0;
  s.WindowPadding = ImVec2(10, 10);
  s.FramePadding = ImVec2(8, 4);
  s.ItemSpacing = ImVec2(8, 5);
  s.ScrollbarSize = 10;
  ImVec4* c = s.Colors;
  const ImVec4 accent(0.87f, 0.73f, 0.41f, 1.0f);
  c[ImGuiCol_WindowBg] = ImVec4(0.086f, 0.098f, 0.110f, 0.94f);
  c[ImGuiCol_PopupBg] = ImVec4(0.070f, 0.080f, 0.090f, 0.97f);
  c[ImGuiCol_Border] = ImVec4(1.0f, 1.0f, 1.0f, 0.12f);
  c[ImGuiCol_TitleBg] = ImVec4(0.06f, 0.07f, 0.08f, 1.0f);
  c[ImGuiCol_TitleBgActive] = ImVec4(0.11f, 0.12f, 0.14f, 1.0f);
  c[ImGuiCol_FrameBg] = ImVec4(1.0f, 1.0f, 1.0f, 0.06f);
  c[ImGuiCol_FrameBgHovered] = ImVec4(1.0f, 1.0f, 1.0f, 0.10f);
  c[ImGuiCol_FrameBgActive] = ImVec4(1.0f, 1.0f, 1.0f, 0.14f);
  c[ImGuiCol_Button] = ImVec4(1.0f, 1.0f, 1.0f, 0.07f);
  c[ImGuiCol_ButtonHovered] = ImVec4(1.0f, 1.0f, 1.0f, 0.15f);
  c[ImGuiCol_ButtonActive] = ImVec4(accent.x, accent.y, accent.z, 0.55f);
  c[ImGuiCol_Header] = ImVec4(1.0f, 1.0f, 1.0f, 0.08f);
  c[ImGuiCol_HeaderHovered] = ImVec4(1.0f, 1.0f, 1.0f, 0.14f);
  c[ImGuiCol_HeaderActive] = ImVec4(accent.x, accent.y, accent.z, 0.45f);
  c[ImGuiCol_Tab] = ImVec4(1.0f, 1.0f, 1.0f, 0.05f);
  c[ImGuiCol_TabHovered] = ImVec4(1.0f, 1.0f, 1.0f, 0.14f);
  c[ImGuiCol_TabSelected] = ImVec4(accent.x, accent.y, accent.z, 0.35f);
  c[ImGuiCol_CheckMark] = accent;
  c[ImGuiCol_SliderGrab] = accent;
  c[ImGuiCol_SliderGrabActive] = ImVec4(1.0f, 0.86f, 0.52f, 1.0f);
  c[ImGuiCol_Separator] = ImVec4(1.0f, 1.0f, 1.0f, 0.10f);
  c[ImGuiCol_Text] = ImVec4(0.92f, 0.93f, 0.91f, 1.0f);
  c[ImGuiCol_TextDisabled] = ImVec4(0.56f, 0.59f, 0.60f, 1.0f);
  c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
  c[ImGuiCol_ScrollbarGrab] = ImVec4(1.0f, 1.0f, 1.0f, 0.16f);
}
}  // namespace

bool App::init(const AppConfig& cfg) {
  cfg_ = cfg;
  if (cfg.offscreen) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
    PNR_ERROR("SDL_Init failed: %s", SDL_GetError());
    return false;
  }

  if (char* pref = SDL_GetPrefPath("Makorain", "LegionClassic")) {
    userDir_ = pref;
    SDL_free(pref);
  }

  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
  SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);  // silhouettes (9.22)
#ifndef NDEBUG
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG);
#endif

  SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
  if (cfg.fullscreen) flags |= SDL_WINDOW_FULLSCREEN;
  // 4x multisampling smooths the edges of the 3D models; without it if the
  // driver can't.
  for (int samples : {4, 0}) {
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, samples > 0 ? 1 : 0);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, samples);
    window_ = SDL_CreateWindow(cfg.title.c_str(), cfg.width, cfg.height, flags);
    if (!window_) continue;
    gl_ = SDL_GL_CreateContext(window_);
    if (gl_ || samples == 0) break;
    SDL_DestroyWindow(window_);
    window_ = nullptr;
  }
  if (!window_) {
    PNR_ERROR("SDL_CreateWindow failed: %s", SDL_GetError());
    return false;
  }
  fullscreen_ = cfg.fullscreen;
  if (!gl_) {
    PNR_ERROR("Could not create an OpenGL 3.3 context: %s", SDL_GetError());
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Legion Classic",
                             "Your graphics driver does not support OpenGL 3.3.\n"
                             "Please update your graphics driver.",
                             window_);
    return false;
  }
  SDL_GL_MakeCurrent(window_, gl_);
  if (!gladLoadGL(reinterpret_cast<GLADloadfunc>(SDL_GL_GetProcAddress))) {
    PNR_ERROR("Failed to load OpenGL functions");
    return false;
  }
  SDL_GL_SetSwapInterval(cfg.vsync && !cfg.offscreen ? 1 : 0);
  gl::installDebugOutput();
  PNR_INFO("OpenGL %s | %s", reinterpret_cast<const char*>(glGetString(GL_VERSION)),
           reinterpret_cast<const char*>(glGetString(GL_RENDERER)));

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = nullptr;  // layout is saved by the game itself later
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  // Tool windows can be docked to each other and to the screen's edges: hold
  // Shift while dragging one by its title (so no window docks by accident).
  io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
  io.ConfigDockingWithShift = true;
  applyImGuiStyle();
  ImGui_ImplSDL3_InitForOpenGL(window_, gl_);
  ImGui_ImplOpenGL3_Init("#version 330");

  updateSize();
  return true;
}

void App::updateSize() {
  SDL_GetWindowSizeInPixels(window_, &pw_, &ph_);
  int ww = 0, wh = 0;
  SDL_GetWindowSize(window_, &ww, &wh);
  pixelScale_ = ww > 0 ? static_cast<float>(pw_) / static_cast<float>(ww) : 1.0f;
}

void App::toggleFullscreen() {
  fullscreen_ = !fullscreen_;
  SDL_SetWindowFullscreen(window_, fullscreen_);
}

bool App::startRecording(const std::string& path, int everyN, int fps) {
  stopRecording();
  const std::string cmd = "ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgba -s " + std::to_string(pw_) + "x" +
                          std::to_string(ph_) + " -r " + std::to_string(fps) +
                          " -i - -vf vflip -c:v libx264 -preset veryfast -crf 20 -pix_fmt yuv420p \"" + path + "\"";
#ifdef _WIN32
  rec_ = _popen(cmd.c_str(), "wb");
#else
  rec_ = popen(cmd.c_str(), "w");
#endif
  recEvery_ = std::max(1, everyN);
  if (rec_) PNR_INFO("Recording to %s", path.c_str());
  else PNR_ERROR("Could not start ffmpeg for %s", path.c_str());
  return rec_ != nullptr;
}

void App::stopRecording() {
  if (!rec_) return;
#ifdef _WIN32
  _pclose(rec_);
#else
  pclose(rec_);
#endif
  rec_ = nullptr;
  PNR_INFO("Recording finished");
}

bool App::saveScreenshot(const std::string& path) const {
  Image img(pw_, ph_);
  glPixelStorei(GL_PACK_ALIGNMENT, 4);
  glReadPixels(0, 0, pw_, ph_, GL_RGBA, GL_UNSIGNED_BYTE, img.px.data());
  // OpenGL's origin is bottom-left; PNGs are top-down.
  for (int y = 0; y < ph_ / 2; ++y)
    for (int x = 0; x < pw_; ++x) std::swap(img.at(x, y), img.at(x, ph_ - 1 - y));
  for (auto& p : img.px) p.a = 255;
  const bool ok = img.savePng(path);
  if (ok) PNR_INFO("Screenshot saved: %s", path.c_str());
  else PNR_ERROR("Could not save screenshot: %s", path.c_str());
  return ok;
}

int App::run(Scene& scene) {
  uint64_t prev = SDL_GetTicksNS();
  double acc = 0;
  int fpsFrames = 0, frame = 0;
  bool running = true;

  while (running && !scene.wantsQuit()) {
    prof::beginFrame();
    PNR_PROFILE("Frame");
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      ImGui_ImplSDL3_ProcessEvent(&e);
      const ImGuiIO& io = ImGui::GetIO();
      if (e.type == SDL_EVENT_QUIT) running = false;
      if (e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED || e.type == SDL_EVENT_WINDOW_RESIZED) updateSize();
      if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
        const bool altEnter = e.key.key == SDLK_RETURN && (e.key.mod & SDL_KMOD_ALT);
        if (e.key.key == SDLK_F11 || altEnter) {
          toggleFullscreen();
          continue;
        }
      }
      scene.onEvent(e, io.WantCaptureMouse, io.WantCaptureKeyboard);
    }

    const uint64_t now = SDL_GetTicksNS();
    double dt = cfg_.fixedFrameTime ? 1.0 / std::max(1, cfg_.fixedFps) : static_cast<double>(now - prev) / 1e9;
    prev = now;
    if (dt > 0.25) dt = 0.25;

    // Fixed-rate simulation. If we fall behind, drop time (slow-motion)
    // rather than running ever more ticks per frame.
    acc += dt * scene.timeScale();
    int ticks = 0;
    while (acc >= kTickSeconds && ticks < kMaxTicksPerFrame) {
      PNR_PROFILE("Tick");
      scene.onTick();
      acc -= kTickSeconds;
      ++ticks;
    }
    simBehind_ = acc >= kTickSeconds;
    if (simBehind_) acc = 0;
    ticksLastFrame_ = ticks;

    {
      PNR_PROFILE("Update");
      scene.onUpdate(static_cast<float>(dt), static_cast<float>(acc / kTickSeconds));
    }

    glViewport(0, 0, pw_, ph_);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (cfg_.maxFrames > 0 && frame + 1 >= cfg_.maxFrames && !cfg_.screenshotOnExit.empty() && cfg_.screenshotWithoutInterface &&
        pendingShot_.empty())
      requestScreenshot(cfg_.screenshotOnExit, false);  // --photo: the last frame, without the interface
    {
      PNR_PROFILE("Render");
      scene.onRender();
    }
    if (!pendingShot_.empty() && !shotWithInterface_) {
      saveScreenshot(pendingShot_);  // the scene alone
      pendingShot_.clear();
    }
    {
      PNR_PROFILE("Interface");
      ImGui_ImplOpenGL3_NewFrame();
      ImGui_ImplSDL3_NewFrame();
      ImGui::NewFrame();
      scene.onImGui();
      ImGui::Render();
      ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }

    ++frame;
    if (rec_ && frame % recEvery_ == 0) {
      recBuf_.resize(static_cast<size_t>(pw_) * ph_ * 4);
      glPixelStorei(GL_PACK_ALIGNMENT, 4);
      glReadPixels(0, 0, pw_, ph_, GL_RGBA, GL_UNSIGNED_BYTE, recBuf_.data());
      std::fwrite(recBuf_.data(), 1, recBuf_.size(), rec_);
    }
    if (!pendingShot_.empty()) {
      saveScreenshot(pendingShot_);
      pendingShot_.clear();
    }
    if (cfg_.maxFrames > 0 && frame >= cfg_.maxFrames) {
      if (!cfg_.screenshotOnExit.empty() && !cfg_.screenshotWithoutInterface) saveScreenshot(cfg_.screenshotOnExit);
      running = false;
    }
    {
      PNR_PROFILE("Present");
      SDL_GL_SwapWindow(window_);
    }
    if (fpsLimit_ > 0 && !cfg_.offscreen) {
      const uint64_t frameNs = 1000000000ull / static_cast<uint64_t>(fpsLimit_);
      const uint64_t spent = SDL_GetTicksNS() - now;
      if (spent < frameNs) {
        PNR_PROFILE("Frame limiter (idle)");
        SDL_DelayPrecise(frameNs - spent);
      }
    }

    ++fpsFrames;
    const double real = static_cast<double>(SDL_GetTicksNS() - now) / 1e6;
    frameMs_ = frameMs_ * 0.9 + real * 0.1;
    if (fpsFrames >= 30) {
      fps_ = 1000.0 / std::max(0.001, frameMs_);
      fpsFrames = 0;
    }
  }
  return 0;
}

void App::setVsync(bool on) {
  cfg_.vsync = on;
  if (gl_) SDL_GL_SetSwapInterval(on && !cfg_.offscreen ? 1 : 0);
}

void App::setMouseLock(bool on) {
  mouseLock_ = on;
  if (window_ && !cfg_.offscreen) SDL_SetWindowMouseGrab(window_, on);
}

void App::shutdown() {
  stopRecording();
  if (ImGui::GetCurrentContext()) {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
  }
  if (gl_) SDL_GL_DestroyContext(gl_);
  if (window_) SDL_DestroyWindow(window_);
  SDL_Quit();
}

}  // namespace pioneer
