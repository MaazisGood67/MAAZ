#pragma once

#include <cstdint>
#include <string>

struct GLFWwindow;

namespace falcon::dx {

// Opaque handles so non-Windows translation units never include d3d10.h.
struct DeviceHandles {
    void* device = nullptr;           // ID3D10Device*
    void* swapChain = nullptr;        // IDXGISwapChain*
    void* renderTargetView = nullptr; // ID3D10RenderTargetView*
    void* hwnd = nullptr;             // HWND
    int width = 0;
    int height = 0;
    bool vsync = true;
    bool presentable = true;
};

[[nodiscard]] bool createDeviceAndSwapChain(GLFWwindow* window, bool presentable, bool vsync,
                                            DeviceHandles& out, std::string& reason);

void destroyDeviceAndSwapChain(DeviceHandles& h);

void resizeSwapChain(DeviceHandles& h, int width, int height);

void clearAndPresent(DeviceHandles& h, float r, float g, float b, float a);

[[nodiscard]] std::string deviceDescription(const DeviceHandles& h);

}  // namespace falcon::dx
