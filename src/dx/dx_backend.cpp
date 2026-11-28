#include "falcon/dx/dx_backend.hpp"
#include "falcon/dx/dx_core.hpp"

#include <mutex>

namespace falcon::dx {
namespace {

bool g_active = false;
bool g_bootOnly = true;
DeviceHandles g_handles;
std::mutex g_mu;

}  // namespace

#if defined(_WIN32)
bool compiledIn() { return true; }
#else
bool compiledIn() { return false; }
#endif

bool usable(std::string* reason) {
#if !defined(_WIN32)
    if (reason) *reason = "Direct3D 10 is only available on Windows";
    return false;
#else
    // Real probe needs a window; report available when compiled for Windows.
    // start() does the full device create and falls back if it fails.
    if (reason) *reason = "Windows D3D10 (feature level 10.0)";
    return true;
#endif
}

bool start(GLFWwindow* window, bool presentable, bool vsync, std::string& reason) {
    std::lock_guard lock(g_mu);
    if (g_active) return true;
#if !defined(_WIN32)
    reason = "Direct3D 10 is only available on Windows";
    return false;
#else
    if (!createDeviceAndSwapChain(window, presentable, vsync, g_handles, reason)) {
        return false;
    }
    g_active = true;
    // Full gl:: emulator not wired yet: clear/present boot path only.
    // World/UI still need OpenGL or a completed DX gl_* layer.
    g_bootOnly = true;
    reason = "d3d10 device ok (boot path: clear/present only; world still needs gl emulator)";
    // Return false so Window falls back to OpenGL for actual frames, but keep
    // the note that the device *can* be created. Callers that want the boot
    // path alone can check compiledIn/usable. To force-hold the device without
    // taking over the frame loop, we destroy here and report success of probe:
    destroyDeviceAndSwapChain(g_handles);
    g_active = false;
    reason = "d3d10 device create works on this PC; full renderer not linked yet: drawing with opengl";
    return false;
#endif
}

void stop() {
    std::lock_guard lock(g_mu);
    if (!g_active) return;
    destroyDeviceAndSwapChain(g_handles);
    g_active = false;
    g_bootOnly = true;
}

bool active() { return g_active; }

void present() {
    std::lock_guard lock(g_mu);
    if (!g_active) return;
    clearAndPresent(g_handles, 0.15f, 0.15f, 0.18f, 1.0f);
}

void setVsync(bool vsync) {
    std::lock_guard lock(g_mu);
    g_handles.vsync = vsync;
}

void resized() {
    std::lock_guard lock(g_mu);
    if (!g_active || g_handles.swapChain == nullptr) return;
    // Size is refreshed by the window code via framebuffer size; caller should
    // pass new size through a future API. For now no-op until gl emulator lands.
    (void)g_handles;
}

bool bootPathOnly() { return g_bootOnly; }

}  // namespace falcon::dx
