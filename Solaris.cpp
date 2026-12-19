#define WIN32_LEAN_AND_MEAN
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dwmapi.h>
#include <dxgi1_3.h>
#include <gdiplus.h>
#include <objidl.h>
#include <roapi.h>
#include <timeapi.h>
#include <windows.h>
#include <windowsx.h>
#include <winstring.h>
#define boolean bool
#include <cstdio>
#include <shlobj.h>
#include <string>
#include <windows.graphics.capture.h>
#include <windows.graphics.capture.interop.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;
namespace G = ABI::Windows::Graphics;
using namespace G::Capture;
extern "C" HRESULT WINAPI CreateDirect3D11DeviceFromDXGIDevice(IDXGIDevice *,
                                                               IInspectable **);
struct Rate : IInspectable {
  virtual HRESULT STDMETHODCALLTYPE getInterval(INT64 *) = 0;
  virtual HRESULT STDMETHODCALLTYPE setInterval(INT64) = 0;
};
struct Access : IUnknown {
  virtual HRESULT STDMETHODCALLTYPE GetInterface(REFIID, void **) = 0;
};
const GUID accessId = {0xa9b3d012,
                       0x3df2,
                       0x4ee3,
                       {0xb8, 0xd1, 0x86, 0x95, 0xf4, 0x57, 0xd3, 0xc1}};
#define OK(x)                                                                  \
  {                                                                            \
    HRESULT hr_ = (x);                                                         \
    if (FAILED(hr_)) {                                                         \
      char s[200];                                                             \
      sprintf(s, "Windows capture error %08lx at line %d", hr_, __LINE__);     \
      MessageBoxA(NULL, s, "Solaris", 0);                                      \
      return 1;                                                                \
    }                                                                          \
  }
template <class T> HRESULT factory(const wchar_t *name, ComPtr<T> &ptr) {
  HSTRING_HEADER h;
  HSTRING str;
  WindowsCreateStringReference(name, wcslen(name), &h, &str);
  return RoGetActivationFactory(str, IID_PPV_ARGS(ptr.GetAddressOf()));
}

#undef boolean
HWND panel, previous;
bool hud = true, insertKey = false;
bool selected = false, enabled = false, closing = false, keys = false;

std::wstring configPath;
UINT mods = MOD_CONTROL | MOD_ALT, key = VK_F8;
int toggleId = 2;
bool editing = false, registered = false;
const wchar_t *notice = nullptr;

bool valid(UINT m, UINT k) {
  if (m & ~(MOD_CONTROL | MOD_ALT | MOD_SHIFT))
    return false;
  if ((m == (MOD_CONTROL | MOD_ALT) && k == VK_F9) || k == VK_F12)
    return false;
  return (k >= '0' && k <= '9') || (k >= 'A' && k <= 'Z') ||
         (k >= VK_F1 && k <= VK_F24) || (k >= VK_NUMPAD0 && k <= VK_NUMPAD9) ||
         k == VK_HOME || k == VK_END || k == VK_PAUSE || k == VK_SPACE ||
         k == VK_PRIOR || k == VK_NEXT;
}
std::wstring bindingName() {
  std::wstring name;
  if (mods & MOD_CONTROL)
    name += L"Ctrl + ";
  if (mods & MOD_ALT)
    name += L"Alt + ";
  if (mods & MOD_SHIFT)
    name += L"Shift + ";
  if (key >= VK_F1 && key <= VK_F24)
    return name + L"F" + std::to_wstring(key - VK_F1 + 1);
  if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9)
    return name + L"Num " + std::to_wstring(key - VK_NUMPAD0);
  switch (key) {
  case VK_HOME:
    return name + L"Home";
  case VK_END:
    return name + L"End";
  case VK_PAUSE:
    return name + L"Pause";
  case VK_SPACE:
    return name + L"Space";
  case VK_PRIOR:
    return name + L"PgUp";
  case VK_NEXT:
    return name + L"PgDn";
  default:
    return name + wchar_t(key);
  }
}
bool saveBinding(UINT m, UINT k) {
  auto value = std::to_wstring((m << 8) | k);
  return !configPath.empty() &&
         WritePrivateProfileStringW(L"Shortcuts", L"ToggleStretch",
                                    value.c_str(), configPath.c_str());
}
void loadBinding() {
  wchar_t dir[MAX_PATH];
  if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, dir))) {
    std::wstring path = std::wstring(dir) + L"\\Solaris";
    if (CreateDirectoryW(path.c_str(), NULL) ||
        GetLastError() == ERROR_ALREADY_EXISTS)
      configPath = path + L"\\config.ini";
  }
  UINT code = configPath.empty()
                  ? 0
                  : GetPrivateProfileIntW(L"Shortcuts", L"ToggleStretch", 0,
                                          configPath.c_str());
  if (valid(code >> 8, code & 255)) {
    mods = code >> 8;
    key = code & 255;
  } else if (!saveBinding(mods, key))
    notice = L"Cannot write config.ini. Check folder permissions.";
  registered = RegisterHotKey(panel, toggleId, mods | MOD_NOREPEAT, key);
}
void bindKey(UINT k) {
  if (k == VK_CONTROL || k == VK_MENU || k == VK_SHIFT)
    return;
  editing = false;
  if (k == VK_ESCAPE)
    return;
  UINT m = (GetKeyState(VK_CONTROL) < 0 ? MOD_CONTROL : 0) |
           (GetKeyState(VK_MENU) < 0 ? MOD_ALT : 0) |
           (GetKeyState(VK_SHIFT) < 0 ? MOD_SHIFT : 0);
  if (!valid(m, k) || GetKeyState(VK_LWIN) < 0 || GetKeyState(VK_RWIN) < 0) {
    notice = L"Reserved or unsupported shortcut. Try another key.";
    return;
  }
  if (registered && m == mods && k == key)
    return;
  // Try the new registration before releasing a working shortcut.
  int next = toggleId == 2 ? 4 : 2;
  if (!RegisterHotKey(panel, next, m | MOD_NOREPEAT, k)) {
    notice = L"Shortcut unavailable. Choose a different one.";
    return;
  }
  if (!saveBinding(m, k)) {
    UnregisterHotKey(panel, next);
    notice = L"Cannot save shortcut. Check folder permissions.";
    return;
  }
  if (registered)
    UnregisterHotKey(panel, toggleId);
  mods = m;
  key = k;
  toggleId = next;
  registered = true;
}
int W, H, C, D;
void detect() {
  W = GetSystemMetrics(0);
  H = GetSystemMetrics(1);
  D = H - H % 3;
  C = D / 3 * 4;
}
struct Overlay {
  HWND window;
  ~Overlay() { DestroyWindow(window); }
};
int capture(HWND game) {
  ComPtr<ID3D11Device> dev;
  ComPtr<ID3D11DeviceContext> ctx;
  OK(D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL,
                       D3D11_CREATE_DEVICE_BGRA_SUPPORT, NULL, 0,
                       D3D11_SDK_VERSION, &dev, NULL, &ctx));
  ComPtr<IDXGIDevice1> dx;
  OK(dev.As(&dx));
  dx->SetMaximumFrameLatency(1);
  ComPtr<IInspectable> obj;
  OK(CreateDirect3D11DeviceFromDXGIDevice(dx.Get(), &obj));
  ComPtr<G::DirectX::Direct3D11::IDirect3DDevice> wd;
  OK(obj.As(&wd));
  ComPtr<IGraphicsCaptureItemInterop> inter;
  OK(factory(L"Windows.Graphics.Capture.GraphicsCaptureItem", inter));
  ComPtr<IGraphicsCaptureItem> item;
  OK(inter->CreateForWindow(game, IID_PPV_ARGS(item.GetAddressOf())));
  ComPtr<IDirect3D11CaptureFramePoolStatics2> fac;
  OK(factory(L"Windows.Graphics.Capture.Direct3D11CaptureFramePool", fac));
  ComPtr<IDirect3D11CaptureFramePool> pool;
  OK(fac->CreateFreeThreaded(wd.Get(), (G::DirectX::DirectXPixelFormat)87, 2,
                             {W, H}, &pool));
  ComPtr<IGraphicsCaptureSession> session;
  OK(pool->CreateCaptureSession(item.Get(), &session));
  ComPtr<IGraphicsCaptureSession2> options;
  if (SUCCEEDED(session.As(&options)))
    options->put_IsCursorCaptureEnabled(false);
  HWND view =
      CreateWindowExA(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE |
                          WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
                      "STATIC", "Solaris overlay", WS_POPUP, 0, 0, W, H, NULL,
                      NULL, GetModuleHandle(NULL), NULL);
  SetLayeredWindowAttributes(view, 0, 255, LWA_ALPHA);
  Overlay cleanup{view};
  ComPtr<IDXGIAdapter> adapter;
  OK(dx->GetAdapter(&adapter));
  ComPtr<IDXGIFactory2> f;
  OK(adapter->GetParent(IID_PPV_ARGS(f.GetAddressOf())));
  DXGI_SWAP_CHAIN_DESC1 desc = {};
  desc.Width = hud ? W : C;
  desc.Height = hud ? H : D;
  desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  desc.SampleDesc.Count = 1;
  desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  desc.BufferCount = 2;
  desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
  desc.Scaling = DXGI_SCALING_STRETCH;
  ComPtr<IDXGISwapChain1> swap;
  OK(f->CreateSwapChainForHwnd(dev.Get(), view, &desc, NULL, NULL, &swap));
  f->MakeWindowAssociation(view, DXGI_MWA_NO_ALT_ENTER);
  ComPtr<ID3D11Texture2D> back;
  OK(swap->GetBuffer(0, IID_PPV_ARGS(back.GetAddressOf())));

  // The game supplies a single composited texture. Keep the outside quarters
  // pixel-aligned and gradually return to 4:3 scaling near the crosshair.
  ComPtr<ID3D11RenderTargetView> target;
  ComPtr<ID3D11Texture2D> input;
  ComPtr<ID3D11ShaderResourceView> resource;
  ComPtr<ID3D11VertexShader> vs;
  ComPtr<ID3D11PixelShader> ps;
  ComPtr<ID3D11SamplerState> sampler;
  ComPtr<ID3D11Buffer> constants;
  const bool preserve = hud;
  if (preserve) {
    static const char shader[] = R"(
      Texture2D image : register(t0);
      SamplerState linearClamp : register(s0);
      cbuffer Layout : register(b0) { float2 screen; float ratio; float lastRow; };
      float4 vertex(uint id: SV_VertexID):SV_Position {
        return float4(id==1?3:-1,id==2?-3:1,0,1);
      }
      float4 pixel(float4 pos:SV_Position):SV_Target {
        float2 uv=pos.xy/screen;
        float offset=uv.x-0.5;
        float weight=1-smoothstep(0.10,0.25,abs(offset));
        // Preserve the scoreboard, chat and lower status bar across their width.
        weight*=smoothstep(0.10,0.28,uv.y)*(1-smoothstep(0.60,0.76,uv.y));
        uv.x+=offset*(ratio-1)*weight;
        uv.y=min(uv.y,lastRow);
        return float4(image.Sample(linearClamp,uv).rgb,1);
      })";
    ComPtr<ID3DBlob> v, p;
    OK(D3DCompile(shader, sizeof(shader) - 1, NULL, NULL, NULL, "vertex",
                  "vs_5_0", 0, 0, &v, NULL));
    OK(D3DCompile(shader, sizeof(shader) - 1, NULL, NULL, NULL, "pixel",
                  "ps_5_0", 0, 0, &p, NULL));
    OK(dev->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), NULL,
                               &vs));
    OK(dev->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), NULL,
                              &ps));
    OK(dev->CreateRenderTargetView(back.Get(), NULL, &target));
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = W;
    td.Height = H;
    td.MipLevels = td.ArraySize = td.SampleDesc.Count = 1;
    td.Format = desc.Format;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    OK(dev->CreateTexture2D(&td, NULL, &input));
    OK(dev->CreateShaderResourceView(input.Get(), NULL, &resource));
    D3D11_SAMPLER_DESC sd = {};
    sd.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
    sd.MaxAnisotropy = 1;
    OK(dev->CreateSamplerState(&sd, &sampler));
    D3D11_BUFFER_DESC bd = {};
    bd.ByteWidth = 16;
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    OK(dev->CreateBuffer(&bd, NULL, &constants));
    D3D11_VIEWPORT vp = {0, 0, float(W), float(H), 0, 1};
    ctx->RSSetViewports(1, &vp);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(vs.Get(), NULL, 0);
    ctx->PSSetShader(ps.Get(), NULL, 0);
    ctx->PSSetSamplers(0, 1, sampler.GetAddressOf());
    ctx->PSSetConstantBuffers(0, 1, constants.GetAddressOf());
  }
  GUID rateId = {0x67c0ea62,
                 0x1f85,
                 0x5061,
                 {0x92, 0x5a, 0x23, 0x9b, 0xe0, 0xac, 0x09, 0xcb}};
  ComPtr<Rate> rate;
  if (SUCCEEDED(session->QueryInterface(rateId, (void **)rate.GetAddressOf())))
    rate->setInterval(10000);
  OK(session->StartCapture());

  auto last = GetTickCount64();
  while (IsWindow(game) && enabled && !closing &&
         GetForegroundWindow() == game) {
    MSG msg;
    while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
      TranslateMessage(&msg);
      DispatchMessage(&msg);
    }
    if (!enabled || closing || !selected || preserve != hud ||
        GetForegroundWindow() != game)
      break;
    ComPtr<IDirect3D11CaptureFrame> frame;
    OK(pool->TryGetNextFrame(&frame));
    if (!frame) {
      if (GetTickCount64() - last > 1500)
        return 2;
      Sleep(1);
      continue;
    }
    last = GetTickCount64();
    G::SizeInt32 size;
    OK(frame->get_ContentSize(&size));
    if (abs(size.Width - W) > 4 || abs(size.Height - H) > 4 || size.Width < C)
      return 2;
    UINT left = (size.Width - C) / 2, rows = std::min(size.Height, D);
    ComPtr<G::DirectX::Direct3D11::IDirect3DSurface> surf;
    OK(frame->get_Surface(&surf));
    ComPtr<Access> a;
    OK(surf->QueryInterface(accessId, (void **)a.GetAddressOf()));
    ComPtr<ID3D11Texture2D> tex;
    OK(a->GetInterface(IID_PPV_ARGS(tex.GetAddressOf())));
    if (preserve) {
      ctx->CopyResource(input.Get(), tex.Get());
      float values[] = {float(W), float(H), float(C) / W,
                        (std::min(H, size.Height) - 0.5f) / H};
      ctx->UpdateSubresource(constants.Get(), 0, NULL, values, 0, 0);
      ctx->OMSetRenderTargets(1, target.GetAddressOf(), NULL);
      ctx->PSSetShaderResources(0, 1, resource.GetAddressOf());
      ctx->Draw(3, 0);
    } else {
      D3D11_BOX box = {left, 0, 0, left + UINT(C), rows, 1};
      ctx->CopySubresourceRegion(back.Get(), 0, 0, 0, 0, tex.Get(), 0, &box);
      box.top = rows - 1;
      for (UINT y = rows; y < UINT(D); ++y)
        ctx->CopySubresourceRegion(back.Get(), 0, 0, y, 0, tex.Get(), 0, &box);
    }
    if (!IsWindowVisible(view))
      ShowWindow(view, SW_SHOWNOACTIVATE);
    OK(swap->Present(0, 0));
  }
  return 0;
}
using namespace Gdiplus;
const int width = 520, height = 594;
const DWORD ink = 0xff41262c, muted = 0xff805d60, coral = 0xffdc3949,
            white = 0xffffffff;
int hover = 0;
bool failed = false;
void draw(Graphics &g) {
  g.SetSmoothingMode(SmoothingModeAntiAlias);
  g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
  g.Clear(Color(0xfffff6f4));
  auto box = [&](int x, int y, int w, int h, int r, DWORD c) {
    GraphicsPath p;
    int d = 2 * r;
    p.AddArc(x, y, d, d, 180, 90);
    p.AddArc(x + w - d, y, d, d, 270, 90);
    p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    p.AddArc(x, y + h - d, d, d, 90, 90);
    p.CloseFigure();
    SolidBrush b(c);
    g.FillPath(&b, &p);
  };
  auto label = [&](const wchar_t *t, int x, int y, int sz, DWORD c,
                   bool bold = false) {
    Font f(L"Segoe UI", float(sz), bold ? FontStyleBold : FontStyleRegular,
           UnitPixel);
    SolidBrush b(c);
    g.DrawString(t, -1, &f, PointF(float(x), float(y)), &b);
  };
  box(25, 21, 32, 32, 11, coral);
  box(32, 28, 18, 18, 9, 0xffffbf63);
  label(L"Solaris", 65, 19, 24, ink, true);
  label(L"−", 429, 17, 24, muted);
  label(L"×", 473, 17, 24, ink);
  box(24, 72, 472, 134, 19, 0xffffdfda);
  LinearGradientBrush sun(Point(0, 83), Point(0, 201), Color(0xffffb240),
                          Color(0xffff5060));
  g.FillEllipse(&sun, 327, 87, 108, 108);
  for (int i = 0; i < 5; i++)
    box(315, 142 + i * 10, 132, 2 + i, 1, 0xffffdfda);
  SolidBrush ridge(0xffff9174), hill(0xffef5361);
  Point a[] = {{230, 206}, {320, 165}, {372, 183}, {453, 144},
               {496, 164}, {496, 185}, {476, 206}};
  g.SetClip(Rect(24, 72, 472, 134));
  g.FillPolygon(&ridge, a, 7);
  Point b[] = {{262, 206}, {355, 188}, {432, 165},
               {496, 180}, {496, 187}, {477, 206}};
  g.FillPolygon(&hill, b, 6);
  g.ResetClip();
  wchar_t buf[100];
  label(L"PRIMARY DISPLAY", 43, 94, 12, 0xff963441, true);
  swprintf(buf, 100, L"%d × %d", W, H);
  label(buf, 41, 113, 30, ink, true);
  label(L"Detected automatically", 43, 159, 15, muted);
  label(L"4:3 resolution", 23, 224, 19, ink, true);
  box(24, 263, 472, 76, 15, selected || hover == 1 ? coral : 0xfff0cfcb);
  box(26, 265, 468, 72, 13, selected ? 0xffffefeb : white);
  box(44, 291, 20, 20, 10, selected ? coral : 0xffdfbdb9);
  box(47, 294, 14, 14, 7, white);
  if (selected)
    box(50, 297, 8, 8, 4, coral);
  if (C < W)
    swprintf(buf, 100, L"%d × %d", C, D);
  else
    wcscpy(buf, L"Widescreen required");
  label(buf, 75, 285, 22, ink, true);
  if (C < W) {
    box(369, 286, 109, 30, 14, 0xffffe8d1);
    label(L"Recommended", 375, 292, 12, 0xffa34610, true);
  }
  label(L"Protect HUD", 24, 351, 16, ink, true);
  label(L"Minimap, chat and status bars", 157, 352, 14, muted);
  box(446, 349, 48, 26, 13, hud ? coral : 0xffbd9090);
  box(hud ? 471 : 449, 352, 20, 20, 10, white);
  label(L"Toggle shortcut", 24, 402, 16, ink, true);
  box(215, 390, 281, 44, 12, editing || hover == 6 ? coral : 0xfff0cfcb);
  box(217, 392, 277, 40, 10, white);
  label(editing ? L"Press a key…" : bindingName().c_str(), 227, 401, 15, ink,
        true);
  label(editing ? L"Esc" : L"Edit", 447, 402, 14, coral, true);
  box(24, 448, 472, 60, 15,
      !selected    ? 0xfff5dcda
      : hover == 2 ? 0xffbb283d
                   : coral);
  label(enabled ? L"Disable stretch" : L"Enable stretch", 194, 465, 18,
        selected ? white : muted, true);
  box(27, 531, 10, 10, 5, enabled ? 0xffff8219 : 0xffbd9090);
  label(editing       ? L"Press a shortcut or Esc to cancel."
        : notice      ? notice
        : !registered ? L"Shortcut unavailable. Click Edit to choose another."
        : failed      ? L"Capture failed. Check Windowed Fullscreen mode."
        : enabled     ? L"Ready for VALORANT in Windowed Fullscreen."
        : selected    ? L"Stretch is off."
                      : L"Select a resolution to start.",
        44, 524, 15, ink);
  label(insertKey ? L"Menu: Insert" : L"Insert unavailable", 24, 557, 14,
        muted);
  label(keys ? L"Quit: Ctrl + Alt + F9" : L"Quit shortcut unavailable", 319,
        557, 14, muted);
}
int hit(int x, int y) {
  if (y < 65 && x >= 465)
    return 4;
  if (y < 65 && x >= 415)
    return 3;
  if (x >= 24 && x < 496) {
    if (y >= 263 && y < 339)
      return 1;
    if (y >= 341 && y < 385)
      return 5;
    if (x >= 215 && y >= 390 && y < 434)
      return 6;
    if (y >= 448 && y < 508)
      return 2;
  }
  return 0;
}
LRESULT CALLBACK ui(HWND w, UINT m, WPARAM k, LPARAM l) {
  int h = hit(GET_X_LPARAM(l), GET_Y_LPARAM(l));
  switch (m) {
  case WM_PAINT: {
    PAINTSTRUCT ps;
    auto dc = BeginPaint(w, &ps);
    Bitmap buffer(width, height);
    Graphics canvas(&buffer);
    draw(canvas);
    Graphics out(dc);
    out.DrawImage(&buffer, 0, 0);
    EndPaint(w, &ps);
    return 0;
  }
  case WM_DISPLAYCHANGE:
    enabled = selected = false;
    detect();
    InvalidateRect(w, NULL, FALSE);
    return 0;
  case WM_MOUSEMOVE:
    if (hover != h) {
      hover = h;
      InvalidateRect(w, NULL, FALSE);
    }
    SetCursor(LoadCursor(NULL, h ? IDC_HAND : IDC_ARROW));
    return 0;
  case WM_KILLFOCUS:
    editing = false;
    InvalidateRect(w, NULL, FALSE);
    break;
  case WM_SYSKEYDOWN:
  case WM_KEYDOWN:
    if (editing) {
      if (!(l & (1L << 30)))
        bindKey(UINT(k));
      InvalidateRect(w, NULL, FALSE);
      return 0;
    }
    break;
  case WM_LBUTTONDOWN:
    notice = nullptr;
    editing = h == 6 && !editing;
    if (h == 6) {
      SetFocus(w);
      InvalidateRect(w, NULL, FALSE);
      return 0;
    }
    editing = false;
    if (h == 4)
      closing = true;
    else if (h == 5)
      hud = !hud;
    else if (h == 3)
      ShowWindow(w, SW_MINIMIZE);
    else if (h == 1 && C < W) {
      selected = enabled = true;
      failed = false;
    } else if (h == 2 && selected) {
      enabled = !enabled;
      failed = false;
    } else if (GET_Y_LPARAM(l) < 65)
      SendMessage(w, WM_NCLBUTTONDOWN, HTCAPTION, 0);
    InvalidateRect(w, NULL, FALSE);
    return 0;
  case WM_HOTKEY:
    if (editing) {
      editing = false;
      notice = int(k) == toggleId ? nullptr
                                  : L"That shortcut is reserved by Solaris.";
      InvalidateRect(w, NULL, FALSE);
      return 0;
    }
    notice = nullptr;
    if (k == 3) {
      if (IsWindowVisible(w) && !IsIconic(w)) {
        ShowWindow(w, SW_HIDE);
        if (IsWindow(previous))
          SetForegroundWindow(previous);
      } else {
        previous = GetForegroundWindow();
        ShowWindow(w, SW_RESTORE);
        SetForegroundWindow(w);
      }
    } else if (k == 1)
      closing = true;
    else if (int(k) == toggleId && selected) {
      enabled = !enabled;
      failed = false;
    }
    InvalidateRect(w, NULL, FALSE);
    return 0;
  case WM_CLOSE:
    closing = true;
    return 0;
  }
  return DefWindowProcW(w, m, k, l);
}
int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR args, int) {
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  OK(RoInitialize(RO_INIT_MULTITHREADED));
  GdiplusStartupInput input;
  ULONG_PTR cookie;
  GdiplusStartup(&cookie, &input, NULL);
  detect();
  WNDCLASSW wc = {};
  wc.lpfnWndProc = ui;
  wc.hInstance = inst;
  wc.lpszClassName = L"SolarisPanel";
  wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  RegisterClassW(&wc);
  panel = CreateWindowW(
      wc.lpszClassName, L"Solaris", WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU,
      (W - width) / 2, (H - height) / 2, width, height, NULL, NULL, inst, NULL);
  if (!panel)
    return 1;
  SetWindowRgn(panel, CreateRoundRectRgn(0, 0, width + 1, height + 1, 36, 36),
               TRUE);
  keys = RegisterHotKey(panel, 1, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_F9);
  loadBinding();
  insertKey = RegisterHotKey(panel, 3, MOD_NOREPEAT, VK_INSERT);
  ShowWindow(panel, SW_SHOW);
  while (!closing) {
    MSG msg;
    while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
      TranslateMessage(&msg);
      DispatchMessage(&msg);
    }
    if (closing)
      break;
    if (enabled) {
      HWND game = FindWindowA(NULL, "VALORANT  ");
      if (!game)
        game = FindWindowA(NULL, "VALORANT");
      RECT r = {};
      if (game && GetForegroundWindow() == game && GetWindowRect(game, &r) &&
          abs(r.left) <= 4 && abs(r.top) <= 4 && abs(r.right - W) <= 4 &&
          abs(r.bottom - H) <= 4) {
        if (insertKey && IsWindowVisible(panel)) {
          previous = game;
          ShowWindow(panel, SW_HIDE);
        }
        timeBeginPeriod(1);
        int result = capture(game);
        timeEndPeriod(1);
        if (result) {
          enabled = false;
          failed = true;
          ShowWindow(panel, SW_RESTORE);
          InvalidateRect(panel, NULL, FALSE);
        }
      }
    }
    if (closing)
      break;
    MsgWaitForMultipleObjects(0, NULL, FALSE, enabled ? 100 : INFINITE,
                              QS_ALLINPUT);
  }
  DestroyWindow(panel);
  GdiplusShutdown(cookie);
  RoUninitialize();
  return 0;
}
