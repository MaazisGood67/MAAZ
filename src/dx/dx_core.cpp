#include "falcon/dx/dx_core.hpp"

#include <cstdio>
#include <cstring>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>
#include <d3d10_1.h>
#include <dxgi.h>
#pragma comment(lib, "d3d10.lib")
#pragma comment(lib, "dxgi.lib")
#endif

namespace falcon::dx {

#if !defined(_WIN32)

bool createDeviceAndSwapChain(GLFWwindow*, bool, bool, DeviceHandles&, std::string& reason) {
    reason = "Direct3D 10 is only available on Windows";
    return false;
}
void destroyDeviceAndSwapChain(DeviceHandles&) {}
void resizeSwapChain(DeviceHandles&, int, int) {}
void clearAndPresent(DeviceHandles&, float, float, float, float) {}
std::string deviceDescription(const DeviceHandles&) { return {}; }

#else

namespace {

void releaseCom(IUnknown*& p) {
    if (p != nullptr) {
        p->Release();
        p = nullptr;
    }
}

}  // namespace

bool createDeviceAndSwapChain(GLFWwindow* window, bool presentable, bool vsync,
                              DeviceHandles& out, std::string& reason) {
    destroyDeviceAndSwapChain(out);
    if (window == nullptr) {
        reason = "no window";
        return false;
    }
    HWND hwnd = glfwGetWin32Window(window);
    if (hwnd == nullptr) {
        reason = "glfwGetWin32Window failed";
        return false;
    }
    int fbW = 0, fbH = 0;
    glfwGetFramebufferSize(window, &fbW, &fbH);
    if (fbW < 1) fbW = 1;
    if (fbH < 1) fbH = 1;

    DXGI_SWAP_CHAIN_DESC scd{};
    scd.BufferCount = 1;
    scd.BufferDesc.Width = static_cast<UINT>(fbW);
    scd.BufferDesc.Height = static_cast<UINT>(fbH);
    scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.BufferDesc.RefreshRate.Numerator = 60;
    scd.BufferDesc.RefreshRate.Denominator = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.OutputWindow = hwnd;
    scd.SampleDesc.Count = 1;
    scd.SampleDesc.Quality = 0;
    scd.Windowed = TRUE;
    scd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    ID3D10Device* device = nullptr;
    IDXGISwapChain* swap = nullptr;
    D3D10_DRIVER_TYPE driverTypes[] = {
        D3D10_DRIVER_TYPE_HARDWARE,
        D3D10_DRIVER_TYPE_WARP,
        D3D10_DRIVER_TYPE_REFERENCE,
    };
    HRESULT hr = E_FAIL;
    for (D3D10_DRIVER_TYPE dt : driverTypes) {
        UINT flags = 0;
#ifdef _DEBUG
        flags |= D3D10_CREATE_DEVICE_DEBUG;
#endif
        hr = D3D10CreateDeviceAndSwapChain(
            nullptr, dt, nullptr, flags, D3D10_SDK_VERSION,
            presentable ? &scd : nullptr,
            presentable ? &swap : nullptr,
            &device);
        if (SUCCEEDED(hr) && device != nullptr) break;
        device = nullptr;
        swap = nullptr;
    }
    if (FAILED(hr) || device == nullptr) {
        char buf[128];
        std::snprintf(buf, sizeof buf, "D3D10CreateDeviceAndSwapChain failed (hr=0x%08lX)",
                      static_cast<unsigned long>(hr));
        reason = buf;
        return false;
    }

    ID3D10RenderTargetView* rtv = nullptr;
    if (presentable && swap != nullptr) {
        ID3D10Texture2D* backBuffer = nullptr;
        hr = swap->GetBuffer(0, __uuidof(ID3D10Texture2D), reinterpret_cast<void**>(&backBuffer));
        if (FAILED(hr) || backBuffer == nullptr) {
            reason = "IDXGISwapChain::GetBuffer failed";
            if (swap) swap->Release();
            device->Release();
            return false;
        }
        hr = device->CreateRenderTargetView(backBuffer, nullptr, &rtv);
        backBuffer->Release();
        if (FAILED(hr) || rtv == nullptr) {
            reason = "CreateRenderTargetView failed";
            if (swap) swap->Release();
            device->Release();
            return false;
        }
        device->OMSetRenderTargets(1, &rtv, nullptr);
        D3D10_VIEWPORT vp{};
        vp.Width = static_cast<FLOAT>(fbW);
        vp.Height = static_cast<FLOAT>(fbH);
        vp.MinDepth = 0.0f;
        vp.MaxDepth = 1.0f;
        device->RSSetViewports(1, &vp);
    }

    out.device = device;
    out.swapChain = swap;
    out.renderTargetView = rtv;
    out.hwnd = hwnd;
    out.width = fbW;
    out.height = fbH;
    out.vsync = vsync;
    out.presentable = presentable;
    reason.clear();
    return true;
}

void destroyDeviceAndSwapChain(DeviceHandles& h) {
    auto* rtv = reinterpret_cast<ID3D10RenderTargetView*>(h.renderTargetView);
    auto* swap = reinterpret_cast<IDXGISwapChain*>(h.swapChain);
    auto* device = reinterpret_cast<ID3D10Device*>(h.device);
    if (device != nullptr) {
        device->OMSetRenderTargets(0, nullptr, nullptr);
        device->ClearState();
    }
    if (rtv) {
        rtv->Release();
        h.renderTargetView = nullptr;
    }
    if (swap) {
        swap->Release();
        h.swapChain = nullptr;
    }
    if (device) {
        device->Release();
        h.device = nullptr;
    }
    h.hwnd = nullptr;
    h.width = h.height = 0;
}

void resizeSwapChain(DeviceHandles& h, int width, int height) {
    if (h.device == nullptr || h.swapChain == nullptr || width < 1 || height < 1) return;
    auto* device = reinterpret_cast<ID3D10Device*>(h.device);
    auto* swap = reinterpret_cast<IDXGISwapChain*>(h.swapChain);
    auto* rtv = reinterpret_cast<ID3D10RenderTargetView*>(h.renderTargetView);

    device->OMSetRenderTargets(0, nullptr, nullptr);
    if (rtv) {
        rtv->Release();
        h.renderTargetView = nullptr;
        rtv = nullptr;
    }
    HRESULT hr = swap->ResizeBuffers(0, static_cast<UINT>(width), static_cast<UINT>(height),
                                     DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(hr)) return;

    ID3D10Texture2D* backBuffer = nullptr;
    hr = swap->GetBuffer(0, __uuidof(ID3D10Texture2D), reinterpret_cast<void**>(&backBuffer));
    if (FAILED(hr) || backBuffer == nullptr) return;
    hr = device->CreateRenderTargetView(backBuffer, nullptr, &rtv);
    backBuffer->Release();
    if (FAILED(hr) || rtv == nullptr) return;

    h.renderTargetView = rtv;
    h.width = width;
    h.height = height;
    device->OMSetRenderTargets(1, &rtv, nullptr);
    D3D10_VIEWPORT vp{};
    vp.Width = static_cast<FLOAT>(width);
    vp.Height = static_cast<FLOAT>(height);
    vp.MaxDepth = 1.0f;
    device->RSSetViewports(1, &vp);
}

void clearAndPresent(DeviceHandles& h, float r, float g, float b, float a) {
    if (h.device == nullptr) return;
    auto* device = reinterpret_cast<ID3D10Device*>(h.device);
    auto* rtv = reinterpret_cast<ID3D10RenderTargetView*>(h.renderTargetView);
    auto* swap = reinterpret_cast<IDXGISwapChain*>(h.swapChain);
    if (rtv != nullptr) {
        const float color[4] = {r, g, b, a};
        device->ClearRenderTargetView(rtv, color);
    }
    if (h.presentable && swap != nullptr) {
        swap->Present(h.vsync ? 1 : 0, 0);
    }
}

std::string deviceDescription(const DeviceHandles& h) {
    if (h.device == nullptr) return {};
    // D3D10 has no clean "adapter name" without DXGI factory walk; keep short.
    char buf[96];
    std::snprintf(buf, sizeof buf, "Direct3D 10 device %dx%d", h.width, h.height);
    return buf;
}

#endif

}  // namespace falcon::dx
