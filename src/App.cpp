#include "imgui.h"
#include "App.h"
#include "Capture.h"
#include "Renderer.h"
#include "backends/imgui_impl_dx11.h"
#include "backends/imgui_impl_win32.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static App* g_App = nullptr;

App::App() {
    g_App = this;
    m_renderer = std::make_unique<Renderer>();
    m_capture = std::make_unique<Capture>();
}

App::~App() {
    StopCapture();
    if (m_hwndOutput) DestroyWindow(m_hwndOutput);
    if (m_hwndSettings) DestroyWindow(m_hwndSettings);
    
    if (m_overlayRTV) m_overlayRTV.Reset();
    if (m_overlaySRV) m_overlaySRV.Reset();

    if (m_imguiContext) {
        ImGui::SetCurrentContext(m_imguiContext);
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext(m_imguiContext);
    }
    if (m_overlayContext) {
        ImGui::DestroyContext(m_overlayContext);
    }
    
    UnregisterClassW(L"SettingsClass", m_hInstance);
    UnregisterClassW(L"OutputClass", m_hInstance);
}

bool App::Initialize(HINSTANCE hInstance, int nCmdShow) {
  m_hInstance = hInstance;

  WNDCLASSEXW wc = {sizeof(WNDCLASSEXW),
                    CS_CLASSDC,
                    SettingsWndProc,
                    0,
                    0,
                    hInstance,
                    nullptr,
                    LoadCursor(nullptr, IDC_ARROW),
                    nullptr,
                    nullptr,
                    L"SettingsClass",
                    nullptr};
  RegisterClassExW(&wc);

  wc.lpfnWndProc = OutputWndProc;
  wc.lpszClassName = L"OutputClass";
  RegisterClassExW(&wc);

  m_hwndSettings = CreateWindowW(L"SettingsClass", L"3DConsoleBridge-AR",
                                 WS_POPUP | WS_BORDER, 100, 100, 260, 310,
                                 nullptr, nullptr, wc.hInstance, nullptr);

  if (!m_hwndSettings)
    return false;

  if (!m_renderer->Initialize(m_hwndSettings)) return false;
  if (!m_capture->Initialize(m_renderer->GetDevice())) return false;

  RefreshDeviceList();
  
  // Automatic Device Selection rule from GEMINI.md
  for (int i = 0; i < (int)m_availableDevices.size(); ++i) {
    if (m_availableDevices[i].name.find(L"USB3.0 UHD") != std::wstring::npos) {
      m_selectedDeviceIdx = i;
      break;
    }
  }

  if (!m_availableDevices.empty()) {
    RefreshFormatList();
    // Default to highest resolution at highest refresh rate (GEMINI.md rule)
    int bestIdx = 0;
    for (int i = 1; i < m_availableFormats.size(); ++i) {
      auto &f = m_availableFormats[i];
      auto &b = m_availableFormats[bestIdx];
      if (f.width * f.height > b.width * b.height) {
        bestIdx = i;
      } else if (f.width * f.height == b.width * b.height) {
        if ((double)f.fpsNumerator / f.fpsDenominator >
            (double)b.fpsNumerator / b.fpsDenominator) {
          bestIdx = i;
        }
      }
    }
    m_selectedFormatIdx = bestIdx;
  }

  m_imguiContext = ImGui::CreateContext();
  ImGui::SetCurrentContext(m_imguiContext);
  ImGuiIO &io = ImGui::GetIO();
  (void)io;
  io.IniFilename = nullptr;

  // Load daring bold font for buttons
  m_boldFont = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arialbd.ttf", 16.0f);
  if (!m_boldFont) io.Fonts->AddFontDefault();

  ImGui::StyleColorsDark();
  ImGuiStyle &style = ImGui::GetStyle();
  style.WindowRounding = 8.0f;
  style.FrameRounding = 6.0f;
  style.GrabRounding = 6.0f;
  style.PopupRounding = 6.0f;
  style.ItemSpacing = ImVec2(4, 4);
  style.Colors[ImGuiCol_WindowBg] = ImVec4(0.06f, 0.06f, 0.07f, 1.0f);
  style.Colors[ImGuiCol_Border] = ImVec4(0.2f, 0.2f, 0.2f, 1.0f);
  style.Colors[ImGuiCol_FrameBg] = ImVec4(0.15f, 0.16f, 0.18f, 1.0f);
  style.Colors[ImGuiCol_Header] = ImVec4(0.25f, 0.26f, 0.28f, 1.0f);
  style.Colors[ImGuiCol_Button] = ImVec4(0.18f, 0.45f, 0.85f, 1.0f);
  style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.25f, 0.55f, 0.95f, 1.0f);
  style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.15f, 0.35f, 0.75f, 1.0f);
  
  ImGui_ImplWin32_Init(m_hwndSettings);
  ImGui_ImplDX11_Init(m_renderer->GetDevice().Get(), m_renderer->GetContext().Get());

  ImGuiIO& ioSet = ImGui::GetIO();
  void* platData = ioSet.BackendPlatformUserData;
  void* rendData = ioSet.BackendRendererUserData;
  const char* platName = ioSet.BackendPlatformName;
  const char* rendName = ioSet.BackendRendererName;

  // Create TOTALLY ISOLATED Overlay Context with its own font atlas
  // Create TOTALLY ISOLATED Overlay Context with its own font atlas
  m_overlayContext = ImGui::CreateContext(); 
  ImGui::SetCurrentContext(m_overlayContext);
  ImGui::GetIO().Fonts->AddFontDefault();
  ImGui::GetIO().Fonts->Build();
  ImGuiIO& ioOv = ImGui::GetIO();
  ioOv.IniFilename = nullptr;
  ioOv.BackendPlatformUserData = platData;
  ioOv.BackendRendererUserData = rendData;
  ioOv.BackendPlatformName = platName;
  ioOv.BackendRendererName = rendName;
  
  ImGui::StyleColorsDark();

  // Create Overlay Texture (1920x1080) - Direct 1:1 mapping in shader
  D3D11_TEXTURE2D_DESC td = {};
  td.Width = 1920;
  td.Height = 1080;
  td.MipLevels = 1;
  td.ArraySize = 1;
  td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  td.SampleDesc.Count = 1;
  td.Usage = D3D11_USAGE_DEFAULT;
  td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
  
  Microsoft::WRL::ComPtr<ID3D11Texture2D> overlayTex;
  HRESULT hr = m_renderer->GetDevice()->CreateTexture2D(&td, nullptr, &overlayTex);
  if (SUCCEEDED(hr)) {
      m_renderer->GetDevice()->CreateRenderTargetView(overlayTex.Get(), nullptr, &m_overlayRTV);
      m_renderer->GetDevice()->CreateShaderResourceView(overlayTex.Get(), nullptr, &m_overlaySRV);
  }

  ShowWindow(m_hwndSettings, nCmdShow);
  UpdateWindow(m_hwndSettings);

  return true;
}

void App::RefreshDeviceList() {
    m_availableDevices = m_capture->EnumerateDevices();
    if (m_selectedDeviceIdx >= (int)m_availableDevices.size()) {
        m_selectedDeviceIdx = 0;
    }
}

void App::RefreshFormatList() {
    if (m_selectedDeviceIdx >= 0 && m_selectedDeviceIdx < (int)m_availableDevices.size()) {
        m_availableFormats = m_capture->GetSupportedFormats(m_availableDevices[m_selectedDeviceIdx].symbolicLink);
        m_selectedFormatIdx = 0; 
    } else {
        m_availableFormats.clear();
    }
}

// Helper to find 3840x1080 monitor
struct MonitorData {
  HMONITOR hMonitor = nullptr;
  RECT rect = {0};
};

BOOL CALLBACK MonitorEnumProc(HMONITOR hMonitor, HDC hdcMonitor,
                              LPRECT lprcMonitor, LPARAM dwData) {
  auto *md = reinterpret_cast<MonitorData *>(dwData);
  if (lprcMonitor->bottom - lprcMonitor->top == 1080 &&
      lprcMonitor->right - lprcMonitor->left == 3840) {
    md->hMonitor = hMonitor;
    md->rect = *lprcMonitor;
    return FALSE; // Stop enumerating
  }
  return TRUE;
}

void App::StartCapture() {
  if (m_bCaptureActive)
    return;

  if (m_availableDevices.empty() || m_selectedDeviceIdx < 0 ||
      m_selectedDeviceIdx >= (int)m_availableDevices.size()) {
    return;
  }

  if (!m_capture->StartDevice(m_availableDevices[m_selectedDeviceIdx].symbolicLink,
                              m_selectedFormatIdx)) {
    return;
  }

  MonitorData targetRect;
  EnumDisplayMonitors(nullptr, nullptr, MonitorEnumProc,
                      reinterpret_cast<LPARAM>(&targetRect));

  int x = 3840, y = 0, w = 3840, h = 1080; // Secondary by default
  if (targetRect.hMonitor) {
    x = targetRect.rect.left;
    y = targetRect.rect.top;
  }

  m_hwndOutput = CreateWindowExW(
      WS_EX_TOPMOST, L"OutputClass", L"3DConsoleBridge-AR", WS_POPUP | WS_VISIBLE,
      x, y, w, h, nullptr, nullptr, m_hInstance, nullptr);

  if (m_hwndOutput) {
     m_renderer->CreateOutputSwapChain(m_hwndOutput);
     m_bCaptureActive = true;
  } else {
     m_capture->StopDevice();
  }
}

void App::StopCapture() {
  if (!m_bCaptureActive)
    return;
  m_bCaptureActive = false;
  m_capture->StopDevice();
  m_renderer->DestroyOutputSwapChain();
  if (m_hwndOutput) {
    HWND hwnd = m_hwndOutput;
    m_hwndOutput = nullptr;
    DestroyWindow(hwnd);
  }
}

void App::RenderSettingsUI() {
  ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoResize |
                                  ImGuiWindowFlags_NoMove |
                                  ImGuiWindowFlags_NoCollapse;
  const ImGuiViewport *viewport = ImGui::GetMainViewport();
  ImGui::SetNextWindowPos(viewport->WorkPos);
  ImGui::SetNextWindowSize(viewport->WorkSize);

  ImGui::Begin("3DConsoleBridge-AR", &m_bRunning, window_flags);
  ImGui::PushItemWidth(-1.0f);

  ImGui::TextDisabled("Capture devices");
  ImGui::Separator();

  std::string currentDevice = "None";
  if (!m_availableDevices.empty() && m_selectedDeviceIdx < (int)m_availableDevices.size()) {
    std::wstring ws = m_availableDevices[m_selectedDeviceIdx].name;
    currentDevice = std::string(ws.begin(), ws.end());
  }

  if (ImGui::BeginCombo("##CaptureDeviceCombo", currentDevice.c_str())) {
    for (int i = 0; i < (int)m_availableDevices.size(); ++i) {
      bool is_selected = (m_selectedDeviceIdx == i);
      std::wstring ws = m_availableDevices[i].name;
      std::string nameStr(ws.begin(), ws.end());
      if (ImGui::Selectable(nameStr.c_str(), is_selected)) {
        m_selectedDeviceIdx = i;
        RefreshFormatList();
      }
      if (is_selected)
        ImGui::SetItemDefaultFocus();
    }
    ImGui::EndCombo();
  }

  ImGui::Dummy(ImVec2(0.0f, 5.0f));
  ImGui::TextDisabled("Resolution / Framerate");
  ImGui::Separator();

  std::string currentFormat =
      m_availableFormats.empty() ? "None"
                                 : m_availableFormats[m_selectedFormatIdx].name;
  if (ImGui::BeginCombo("##ResolutionCombo", currentFormat.c_str())) {
    for (int i = 0; i < (int)m_availableFormats.size(); ++i) {
      bool is_selected = (m_selectedFormatIdx == i);
      if (ImGui::Selectable(m_availableFormats[i].name.c_str(), is_selected)) {
        m_selectedFormatIdx = i;
      }
      if (is_selected)
        ImGui::SetItemDefaultFocus();
    }
    ImGui::EndCombo();
  }

  ImGui::Dummy(ImVec2(0.0f, 5.0f));
  ImGui::TextDisabled("Input format");
  ImGui::Separator();

  const char *formats[] = {"Frame Packing", "Half SBS", "Half TAB"};
  ImGui::Combo("##FormatCombo", &m_inputStereoMode, formats,
               IM_ARRAYSIZE(formats));

  if (m_inputStereoMode == 0) {
    ImGui::SliderInt("##FPLines", &m_fpBlankingLines, 1, 90);
  } else {
    ImGui::Dummy(ImVec2(0.0f, ImGui::GetFrameHeight()));
  }

  ImGui::Dummy(ImVec2(0.0f, 10.0f));

  float windowWidth = ImGui::GetWindowSize().x;
  float windowHeight = ImGui::GetWindowSize().y;
  float buttonWidth = (windowWidth - 24.0f) * 0.5f;
  float buttonHeight = 38.0f;

  ImGui::SetCursorPosX((windowWidth - buttonWidth) * 0.5f);

  if (m_boldFont)
    ImGui::PushFont(m_boldFont);
  ImGui::SetWindowFontScale(1.5f);
  if (!m_bCaptureActive) {
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.7f, 0.2f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                          ImVec4(0.3f, 0.8f, 0.3f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,
                          ImVec4(0.1f, 0.6f, 0.1f, 1.0f));
    if (ImGui::Button("START", ImVec2(buttonWidth, buttonHeight))) {
      StartCapture();
    }
    ImGui::PopStyleColor(3);
  } else {
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.8f, 0.2f, 0.2f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                          ImVec4(0.9f, 0.3f, 0.3f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,
                          ImVec4(0.7f, 0.1f, 0.1f, 1.0f));
    if (ImGui::Button("STOP", ImVec2(buttonWidth, buttonHeight))) {
      StopCapture();
    }
    ImGui::PopStyleColor(3);
  }
  ImGui::SetWindowFontScale(1.0f);
  if (m_boldFont)
    ImGui::PopFont();

  ImGui::PopItemWidth();
  ImGui::End();
}

int App::Run() {
  m_bRunning = true;
  MSG msg = {};
  while (m_bRunning) {
    if (PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
      TranslateMessage(&msg);
      DispatchMessage(&msg);
      if (msg.message == WM_QUIT) m_bRunning = false;
    } else {
      // Pass 1: Settings UI (Interactive)
      ImGui::SetCurrentContext(m_imguiContext);
      ImGui::GetIO().DisplaySize = ImVec2(260, 310);
      ImGui_ImplWin32_NewFrame();
      ImGui_ImplDX11_NewFrame();
      ImGui::NewFrame();
      if (m_hwndSettings && IsWindowVisible(m_hwndSettings)) {
        RenderSettingsUI();
      }
      ImGui::Render();
      
      if (m_hwndSettings && IsWindowVisible(m_hwndSettings)) {
          m_renderer->BeginSettingsFrame();
          ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
          m_renderer->EndSettingsFrame();
      }

      // Pass 2: Performance Overlay (Non-interactive)
      if (m_bCaptureActive && m_bShowOverlay && m_overlayRTV) {
          ImGui::SetCurrentContext(m_overlayContext);
          ImGui::GetIO().DisplaySize = ImVec2(1920, 1080);
          ImGui::GetIO().DeltaTime = 1.0f / 60.0f; 
          ImGui_ImplDX11_NewFrame();
          ImGui::NewFrame(); 
          RenderPerformanceOverlay();
          ImGui::Render();

          float clearColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
          m_renderer->GetContext()->ClearRenderTargetView(m_overlayRTV.Get(), clearColor);
          D3D11_VIEWPORT vp = { 0.0f, 0.0f, 1920.0f, 1080.0f, 0.0f, 1.0f };
          m_renderer->GetContext()->RSSetViewports(1, &vp);
          ID3D11RenderTargetView* rtv = m_overlayRTV.Get();
          m_renderer->GetContext()->OMSetRenderTargets(1, &rtv, nullptr);
          ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
          ID3D11RenderTargetView* nullRTV = nullptr;
          m_renderer->GetContext()->OMSetRenderTargets(1, &nullRTV, nullptr);
      }

      if (m_bCaptureActive && m_hwndOutput) {
        RenderOutput();
      }
      
      Sleep(1);
    }
  }
  return (int)msg.wParam;
}

void App::RenderOutput() {
  if (!m_hwndOutput) return;

  m_outputFrameCount++;
  DWORD currentTime = GetTickCount();
  if (currentTime - m_lastFpsUpdateTime >= 1000) {
      UINT32 currentInputCount = m_capture->GetInputFrameCount();
      m_inputFps = (double)(currentInputCount - m_lastInputFrameCount) * 1000.0 / (currentTime - m_lastFpsUpdateTime);
      m_lastInputFrameCount = currentInputCount;
      
      m_outputFps = (double)m_outputFrameCount * 1000.0 / (currentTime - m_lastFpsUpdateTime);
      m_outputFrameCount = 0;
      m_lastFpsUpdateTime = currentTime;
  }

  // Calculate transformation latency with moving average for stability (only if sample exists)
  double lastSampleTime = m_capture->GetLastSampleTime();
  if (lastSampleTime > 0.0) {
      LARGE_INTEGER qpc, freq;
      QueryPerformanceCounter(&qpc);
      QueryPerformanceFrequency(&freq);
      double newLatency = ( (double)qpc.QuadPart / freq.QuadPart - lastSampleTime ) * 1000.0;
      if (m_latencyMs < 0.01) m_latencyMs = newLatency;
      else m_latencyMs = m_latencyMs * 0.95 + newLatency * 0.05;
  } else {
      m_latencyMs = 0.0;
  }
  auto frameSRV = m_capture->GetLatestFrameSRV();
  m_renderer->RenderOutputFrame(frameSRV, m_bShowOverlay ? m_overlaySRV : nullptr, 
      static_cast<InputStereoMode>(m_inputStereoMode), 
      m_fpBlankingLines, m_bBypassTransformation, m_bShowOverlay, 0.005f);
}

void App::RenderPerformanceOverlay() {
    ImDrawList* drawList = ImGui::GetForegroundDrawList();
    drawList->PushClipRectFullScreen();

    ImU32 textColor = IM_COL32(255, 255, 255, 255);
    ImU32 boxColor = IM_COL32(0, 0, 0, 115); // 45% alpha black
    
    char lines[3][64];
    sprintf(lines[0], "Input : %.1f FPS", m_inputFps);
    sprintf(lines[1], "Output: %.1f FPS", m_outputFps);
    sprintf(lines[2], "Latency: %.2f ms", m_latencyMs);

    // Calculate box width based on first line + 12px padding
    ImFont* font = ImGui::GetFont();
    float fontSize = ImGui::GetFontSize();
    ImVec2 firstLineSize = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, lines[0]);
    
    float boxWidth = firstLineSize.x + 24.0f; // 12px left + 12px right padding
    float boxHeight = 76.0f; // 12px top + 3 lines*20px + 12px bottom = 12 + 60 + 12 = 84, rounded to 76
    float posX = 1920.0f - boxWidth - 40.0f;
    float posY = 40.0f;
    
    // Add rounded corners (rounding = 6.0f)
    drawList->AddRectFilled(ImVec2(posX, posY), ImVec2(posX + boxWidth, posY + boxHeight), boxColor, 6.0f);

    for (int i = 0; i < 3; i++) {
        drawList->AddText(ImVec2(posX + 12, posY + 12 + i * 20), textColor, lines[i]);
    }
    
    drawList->PopClipRect();
}

LRESULT CALLBACK App::SettingsWndProc(HWND hWnd, UINT msg, WPARAM wParam,
                                      LPARAM lParam) {
  if (msg == WM_KEYDOWN && g_App) {
      if (wParam == '1') {
          g_App->m_bBypassTransformation = !g_App->m_bBypassTransformation;
          return 0;
      }
      if (wParam == '2') {
          g_App->m_bShowOverlay = !g_App->m_bShowOverlay;
          return 0;
      }
  }

  if (g_App && g_App->m_imguiContext) {
      ImGui::SetCurrentContext(g_App->m_imguiContext);
      if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) {
          return true;
      }
  }
  
  switch (msg) {
  case WM_NCHITTEST: {
    LRESULT hit = DefWindowProcW(hWnd, msg, wParam, lParam);
    if (hit == HTCLIENT) {
      POINT pt;
      GetCursorPos(&pt);
      ScreenToClient(hWnd, &pt);
      RECT rc;
      GetClientRect(hWnd, &rc);
      if (pt.y < 30 && pt.x < rc.right - 50)
        return HTCAPTION;
    }
    return hit;
  }
  case WM_DESTROY:
    if (hWnd == g_App->m_hwndSettings) {
      PostQuitMessage(0);
    }
    return 0;
  }
  return DefWindowProcW(hWnd, msg, wParam, lParam);
}

LRESULT CALLBACK App::OutputWndProc(HWND hWnd, UINT msg, WPARAM wParam,
                                    LPARAM lParam) {
  if (msg == WM_KEYDOWN && g_App) {
      if (wParam == '1') {
          g_App->m_bBypassTransformation = !g_App->m_bBypassTransformation;
          return 0;
      }
      if (wParam == '2') {
          g_App->m_bShowOverlay = !g_App->m_bShowOverlay;
          return 0;
      }
  }

  switch (msg) {
  case WM_KEYDOWN:
    if (wParam == VK_ESCAPE && g_App) {
      g_App->StopCapture();
      return 0;
    }
    break;
  case WM_DESTROY:
    return 0;
  }
  return DefWindowProcW(hWnd, msg, wParam, lParam);
}
