#pragma once

#include <string>

struct GLFWwindow;

// Direct3D 10 backend (Windows only, feature level 10.0 / SM 4.0).
//
// Same idea as the Vulkan path: the game draws through falcon/gfx/gl.hpp function pointers.
// When this backend is active those pointers target a D3D10 implementation of the subset of
// OpenGL 3.3 the renderers use. Until that emulator is complete, start() may succeed with a
// device + swap chain that only clears and presents (boot path), and the rest of the frame
// still needs the GL-emulator layer (src/dx/gl_*.cpp) filled in.
//
// Non-Windows builds compile stubs that always report unusable.

namespace falcon::dx {

[[nodiscard]] bool compiledIn();

// Loader + device probe. Needs glfwInit(). reason may be null.
[[nodiscard]] bool usable(std::string* reason = nullptr);

// Create D3D10 device + swap chain for a GLFW_NO_API window. On failure leaves nothing behind.
[[nodiscard]] bool start(GLFWwindow* window, bool presentable, bool vsync, std::string& reason);

void stop();

[[nodiscard]] bool active();

void present();

void setVsync(bool vsync);

void resized();

// True when only the clear/present boot path is running (no full gl:: emulator yet).
[[nodiscard]] bool bootPathOnly();

}  // namespace falcon::dx
