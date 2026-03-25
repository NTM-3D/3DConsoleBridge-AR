#pragma once

#include <d3d11.h>
#include <dxgi1_2.h>
#include <windows.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;

enum class InputStereoMode { FramePacking = 0, HalfSBS = 1, HalfTAB = 2 };

class Renderer {
public:
  Renderer();
  ~Renderer();

  bool Initialize(HWND hwndSettings);
  bool CreateOutputSwapChain(HWND hwndOutput);
  void DestroyOutputSwapChain();

  void BeginSettingsFrame();
  void EndSettingsFrame();

  bool RenderOutputFrame(Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> inputTexture,
                         Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> overlayTexture,
                         InputStereoMode mode, int inputHalfFull,
                         float fullBarSize, int fpTopEyeLines,
                         int fpBottomEyeLines,
                         float fpEyeAlign,
                         bool bypass, bool showOverlay, float parallax,
                         double *outPresentBlockMs = nullptr);

  ComPtr<ID3D11Device> GetDevice() const { return m_device; }
  ComPtr<ID3D11DeviceContext> GetContext() const { return m_context; }

private:
  bool CompileShaders();

  ComPtr<ID3D11Device> m_device;
  ComPtr<ID3D11DeviceContext> m_context;

  // Settings Window SwapChain
  ComPtr<IDXGISwapChain1> m_swapChainSettings;
  ComPtr<ID3D11RenderTargetView> m_rtvSettings;

  // Output Window SwapChain (Flip Discard)
  ComPtr<IDXGISwapChain1> m_swapChainOutput;
  ComPtr<ID3D11RenderTargetView> m_rtvOutput;

  // Pipeline State
  ComPtr<ID3D11VertexShader> m_fullscreenVS;
  ComPtr<ID3D11PixelShader> m_stereoPS;
  ComPtr<ID3D11SamplerState> m_sampler;
  ComPtr<ID3D11SamplerState> m_pointSampler;
  ComPtr<ID3D11Buffer> m_cbStereo;
};
