#include "Renderer.h"
#include <d3dcompiler.h>
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "dxgi.lib")

__declspec(align(16)) struct StereoConfig {
  int InputMode;
  int InputHalfFull;
  int Bypass;
  int ShowOverlay;
  int FPTopEyeLines;
  int FPBottomEyeLines;
  float FullBarSize;
  float FPEyeAlign;
  float OverlayParallax;
};

const char *g_ShaderCode = R"(
Texture2D InputTexture : register(t0);
Texture2D OverlayTexture : register(t1);
SamplerState Sampler : register(s0);
SamplerState SamplerPoint : register(s1);

cbuffer StereoConfig : register(b1) {
    int InputMode;
    int InputHalfFull;
    int Bypass;
    int ShowOverlay;
    int FPTopEyeLines;
    int FPBottomEyeLines;
    float FullBarSize;
    float FPEyeAlign;
    float OverlayParallax;
}

struct VSInput { uint vertexID : SV_VertexID; };
struct PSInput { float4 position : SV_Position; float2 uv : TEXCOORD0; };

PSInput VSMain(VSInput input) {
    PSInput output;
    output.uv = float2((input.vertexID << 1) & 2, input.vertexID & 2);
    output.position = float4(output.uv * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f), 0.0f, 1.0f);
    return output;
}

float4 PSMain(PSInput input) : SV_Target {
    float2 uv = input.uv;
    bool isLeft = uv.x < 0.5f;
    float2 eyeUV = uv;
    eyeUV.x = isLeft ? (uv.x * 2.0f) : ((uv.x - 0.5f) * 2.0f);
    
    float2 sampleUV;
    if (Bypass != 0) {
        sampleUV = eyeUV;
    } else if (InputMode == 0) { // Frame Packing
      float width, totalLines;
      InputTexture.GetDimensions(width, totalLines);
      float topLines = clamp(float(FPTopEyeLines), 1.0f, totalLines - 1.0f);
      float bottomLines = clamp(float(FPBottomEyeLines), 1.0f, totalLines - 1.0f);
      float bottomStart = totalLines - bottomLines;

      float sharedUsable = max(1.0f, min(topLines, bottomLines));

      float span = max(1.0f, sharedUsable - 1.0f);
      float leftLine = eyeUV.y * span;
      float rightLineBase = bottomStart;
      float rightLine = rightLineBase + FPEyeAlign + eyeUV.y * span;
      rightLine = clamp(rightLine, rightLineBase, totalLines - 1.0f);

      sampleUV.x = eyeUV.x;
      sampleUV.y = isLeft ? ((leftLine + 0.5f) / totalLines) : ((rightLine + 0.5f) / totalLines);
    } else if (InputMode == 1) { // Half SBS
      float srcY = (InputHalfFull != 0)
        ? (eyeUV.y * (1.0f - 2.0f * FullBarSize) + FullBarSize)
        : eyeUV.y;
        sampleUV.x = isLeft ? (eyeUV.x * 0.5f) : (eyeUV.x * 0.5f + 0.5f);
      sampleUV.y = srcY;
    } else if (InputMode == 2) { // Half TAB
      float srcX = (InputHalfFull != 0)
        ? (eyeUV.x * (1.0f - 2.0f * FullBarSize) + FullBarSize)
        : eyeUV.x;
      sampleUV.x = srcX;
        sampleUV.y = isLeft ? (eyeUV.y * 0.5f) : (eyeUV.y * 0.5f + 0.5f);
    } else {
        sampleUV = eyeUV;
    }
    
    float4 color = InputTexture.Sample(Sampler, sampleUV);

    if (ShowOverlay != 0) {
        // Pixel-Perfect Hardware Overlay (REV 21)
        // Quantize UVs to absolute pixels and sample from the exact center (+0.5)
        float eyePX = floor(eyeUV.x * 1920.0f);
        float eyePY = floor(eyeUV.y * 1080.0f);
        float2 quantUV = float2((eyePX + 0.5f) / 1920.0f, (eyePY + 0.5f) / 1080.0f);
        
        float4 overlay = OverlayTexture.Sample(SamplerPoint, quantUV);
        color.rgb = lerp(color.rgb, overlay.rgb, overlay.a);
    }

    return color;
}
)";

Renderer::Renderer() {}

Renderer::~Renderer() { DestroyOutputSwapChain(); }

bool Renderer::Initialize(HWND hwndSettings) {
  DXGI_SWAP_CHAIN_DESC sd = {};
  sd.BufferCount = 2;
  sd.BufferDesc.Width = 0;
  sd.BufferDesc.Height = 0;
  sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  sd.BufferDesc.RefreshRate.Numerator = 60;
  sd.BufferDesc.RefreshRate.Denominator = 1;
  sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
  sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  sd.OutputWindow = hwndSettings;
  sd.SampleDesc.Count = 1;
  sd.SampleDesc.Quality = 0;
  sd.Windowed = TRUE;
  sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

  UINT createDeviceFlags =
      D3D11_CREATE_DEVICE_VIDEO_SUPPORT | D3D11_CREATE_DEVICE_BGRA_SUPPORT;

  D3D_FEATURE_LEVEL featureLevel;
  const D3D_FEATURE_LEVEL featureLevelArray[2] = {D3D_FEATURE_LEVEL_11_0,
                                                  D3D_FEATURE_LEVEL_10_0};

  ComPtr<IDXGISwapChain> swapChain;
  HRESULT hr = D3D11CreateDeviceAndSwapChain(
      nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags,
      featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &swapChain, &m_device,
      &featureLevel, &m_context);

  if (FAILED(hr))
    return false;
  swapChain.As(&m_swapChainSettings);

  ComPtr<ID3D10Multithread> multithread;
  if (SUCCEEDED(m_context.As(&multithread))) {
    multithread->SetMultithreadProtected(TRUE);
  } else if (SUCCEEDED(m_device.As(&multithread))) {
    multithread->SetMultithreadProtected(TRUE);
  }

  ComPtr<ID3D11Texture2D> pBackBuffer;
  m_swapChainSettings->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
  m_device->CreateRenderTargetView(pBackBuffer.Get(), nullptr, &m_rtvSettings);

  if (!CompileShaders())
    return false;

  D3D11_BUFFER_DESC cbDesc = {};
  cbDesc.Usage = D3D11_USAGE_DYNAMIC;
  cbDesc.ByteWidth = sizeof(StereoConfig);
  cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
  cbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
  m_device->CreateBuffer(&cbDesc, nullptr, &m_cbStereo);

  D3D11_SAMPLER_DESC sampDesc = {};
  sampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
  sampDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
  sampDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
  sampDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
  m_device->CreateSamplerState(&sampDesc, &m_sampler);

  // Point Sampler for sharp overlay text
  sampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
  m_device->CreateSamplerState(&sampDesc, &m_pointSampler);

  return true;
}

bool Renderer::CompileShaders() {
  ComPtr<ID3DBlob> vsBlob, psBlob, errorBlob;

  HRESULT hr =
      D3DCompile(g_ShaderCode, strlen(g_ShaderCode), "Shader", nullptr, nullptr,
                 "VSMain", "vs_5_0", 0, 0, &vsBlob, &errorBlob);
  if (FAILED(hr))
    return false;
  m_device->CreateVertexShader(vsBlob->GetBufferPointer(),
                               vsBlob->GetBufferSize(), nullptr,
                               &m_fullscreenVS);

  hr = D3DCompile(g_ShaderCode, strlen(g_ShaderCode), "Shader", nullptr,
                  nullptr, "PSMain", "ps_5_0", 0, 0, &psBlob, &errorBlob);
  if (FAILED(hr))
    return false;
  m_device->CreatePixelShader(psBlob->GetBufferPointer(),
                              psBlob->GetBufferSize(), nullptr, &m_stereoPS);

  return true;
}

bool Renderer::CreateOutputSwapChain(HWND hwndOutput) {
  DestroyOutputSwapChain();

  ComPtr<IDXGIDevice> dxgiDevice;
  m_device.As(&dxgiDevice);
  ComPtr<IDXGIAdapter> dxgiAdapter;
  dxgiDevice->GetAdapter(&dxgiAdapter);
  ComPtr<IDXGIFactory2> dxgiFactory;
  dxgiAdapter->GetParent(IID_PPV_ARGS(&dxgiFactory));

  DXGI_SWAP_CHAIN_DESC1 sd = {};
  sd.BufferCount = 2;
  sd.Width = 3840;
  sd.Height = 1080;
  sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
  sd.SampleDesc.Count = 1;

  HRESULT hr = dxgiFactory->CreateSwapChainForHwnd(
      m_device.Get(), hwndOutput, &sd, nullptr, nullptr, &m_swapChainOutput);
  if (FAILED(hr))
    return false;

  ComPtr<ID3D11Texture2D> pBackBuffer;
  m_swapChainOutput->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
  m_device->CreateRenderTargetView(pBackBuffer.Get(), nullptr, &m_rtvOutput);

  return true;
}

void Renderer::DestroyOutputSwapChain() {
  m_rtvOutput.Reset();
  m_swapChainOutput.Reset();
}

void Renderer::BeginSettingsFrame() {
  float clearColor[4] = {0.15f, 0.15f, 0.15f, 1.0f};
  m_context->ClearRenderTargetView(m_rtvSettings.Get(), clearColor);
  ID3D11RenderTargetView *rtv = m_rtvSettings.Get();
  m_context->OMSetRenderTargets(1, &rtv, nullptr);
}

void Renderer::EndSettingsFrame() {
  m_swapChainSettings->Present(1, 0); // VSync enabled for UI
}

bool Renderer::RenderOutputFrame(Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> inputTexture,
                                 Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> overlayTexture,
                                 InputStereoMode mode, int inputHalfFull,
                                 float fullBarSize, int fpTopEyeLines,
                                 int fpBottomEyeLines,
                                 float fpEyeAlign,
                                 bool bypass, bool showOverlay, float parallax,
                                 double *outPresentBlockMs) {
  if (!m_rtvOutput || !m_swapChainOutput)
    return false;

  // 1. Reset pipeline state to clear ImGui pollution
  m_context->RSSetScissorRects(0, nullptr);
  m_context->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
  m_context->OMSetDepthStencilState(nullptr, 0);
  m_context->IASetInputLayout(nullptr);
  m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

  // 2. Clear and Set Render Target
  float clearColor[4] = {0.0f, 0.0f, 0.0f, 1.0f};
  m_context->ClearRenderTargetView(m_rtvOutput.Get(), clearColor);
  ID3D11RenderTargetView *rtv = m_rtvOutput.Get();
  m_context->OMSetRenderTargets(1, &rtv, nullptr);

  D3D11_VIEWPORT vp = {0.0f, 0.0f, 3840.0f, 1080.0f, 0.0f, 1.0f};
  m_context->RSSetViewports(1, &vp);

  if (inputTexture) {
    // 3. Update Constant Buffer (b1)
    D3D11_MAPPED_SUBRESOURCE mappedResource;
    if (SUCCEEDED(m_context->Map(m_cbStereo.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource))) {
      StereoConfig *config = (StereoConfig *)mappedResource.pData;
      config->InputMode = (int)mode;
      config->InputHalfFull = inputHalfFull;
      config->Bypass = bypass ? 1 : 0;
      config->ShowOverlay = showOverlay ? 1 : 0;
      config->FPTopEyeLines = fpTopEyeLines;
      config->FPBottomEyeLines = fpBottomEyeLines;
      config->FullBarSize = fullBarSize;
      config->FPEyeAlign = fpEyeAlign;
      config->OverlayParallax = parallax;
      m_context->Unmap(m_cbStereo.Get(), 0);
    }

    // 4. Bind Pipeline
    m_context->VSSetShader(m_fullscreenVS.Get(), nullptr, 0);
    m_context->PSSetShader(m_stereoPS.Get(), nullptr, 0);

    ID3D11Buffer *cbs[] = {m_cbStereo.Get()};
    m_context->PSSetConstantBuffers(1, 1, cbs); // Bind to b1

    ID3D11ShaderResourceView *srvs[] = {inputTexture.Get(), overlayTexture.Get()};
    m_context->PSSetShaderResources(0, 2, srvs);

    ID3D11SamplerState *samplers[] = {m_sampler.Get(), m_pointSampler.Get()};
    m_context->PSSetSamplers(0, 2, samplers);

    m_context->Draw(3, 0);

    // 5. Cleanup SRVs
    ID3D11ShaderResourceView *nullSRVs[2] = {nullptr, nullptr};
    m_context->PSSetShaderResources(0, 2, nullSRVs);
  }

  LARGE_INTEGER t0, t1, freq;
  QueryPerformanceCounter(&t0);
  HRESULT hr = m_swapChainOutput->Present(1, 0);
  QueryPerformanceCounter(&t1);
  QueryPerformanceFrequency(&freq);
  if (outPresentBlockMs) {
    *outPresentBlockMs = ((double)(t1.QuadPart - t0.QuadPart) * 1000.0) / (double)freq.QuadPart;
  }
  return SUCCEEDED(hr);
}
