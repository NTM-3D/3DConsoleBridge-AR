#pragma once

#include <atomic>
#include <d3d11.h>
#include <map>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <string>
#include <vector>
#include <windows.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;
struct CaptureDeviceInfo {
  std::wstring name;
  std::wstring symbolicLink;
};

struct CaptureFormat {
  UINT32 width;
  UINT32 height;
  UINT32 fpsNumerator;
  UINT32 fpsDenominator;
  std::string name; // "1920x1080 @ 60fps"
};

class CaptureCallback; // Custom IMFSourceReaderCallback implementation

class Capture {
public:
  Capture();
  ~Capture();

  bool Initialize(ComPtr<ID3D11Device> dx11Device);

  std::vector<CaptureDeviceInfo> EnumerateDevices();
  std::vector<CaptureFormat>
  GetSupportedFormats(const std::wstring &symbolicLink);

  // Call after user clicks "Start"
  bool StartDevice(const std::wstring &symbolicLink, int formatIndex);
  void StopDevice();

  // The Renderer will pull the latest texture from here during RenderOutput
  ComPtr<ID3D11ShaderResourceView> GetLatestFrameSRV();
  UINT32 GetInputFrameCount();
  double GetLastSampleTime();

private:
  ComPtr<IMFDXGIDeviceManager> m_dxgiManager;
  UINT m_resetToken = 0;

  ComPtr<IMFSourceReader> m_sourceReader;
  ComPtr<CaptureCallback> m_callback;

  // Shared thread-safe texture for the latest frame
  ComPtr<IMFSample> m_latestSample;
  std::map<ID3D11Texture2D *, ComPtr<ID3D11ShaderResourceView>> m_srvCache;
  ComPtr<ID3D11ShaderResourceView> m_latestFrameSRV;
  CRITICAL_SECTION m_frameLock;
  std::atomic<bool> m_isStopping{false};

  UINT32 m_frameCount = 0;
  LARGE_INTEGER m_qpcFreq;
  LARGE_INTEGER m_lastSampleQPC = {0};

  UINT32 GetFrameCountDelta();
  double GetLatencyMs();

  friend class CaptureCallback;
};
