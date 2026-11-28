#include "falcon/gfx/graphics_api.hpp"

#ifdef FALCON_HAS_VULKAN
#include "falcon/vulkan/vulkan_backend.hpp"
#endif
#include "falcon/dx/dx_backend.hpp"

namespace falcon {

std::string_view graphicsApiId(GraphicsApi api) {
    switch (api) {
        case GraphicsApi::OpenGL: return "opengl";
        case GraphicsApi::Vulkan: return "vulkan";
        case GraphicsApi::Direct3D10: return "direct3d10";
    }
    return "opengl";
}

GraphicsApi parseGraphicsApi(std::string_view id, GraphicsApi fallback) {
    if (id == "opengl") return GraphicsApi::OpenGL;
    if (id == "vulkan") return GraphicsApi::Vulkan;
    if (id == "direct3d10" || id == "d3d10" || id == "dx10") return GraphicsApi::Direct3D10;
    return fallback;
}

std::string_view graphicsApiTranslationKey(GraphicsApi api) {
    switch (api) {
        case GraphicsApi::OpenGL: return "options.graphicsApi.opengl";
        case GraphicsApi::Vulkan: return "options.graphicsApi.vulkan";
        case GraphicsApi::Direct3D10: return "options.graphicsApi.direct3d10";
    }
    return "options.graphicsApi.opengl";
}

bool graphicsApiRenders(GraphicsApi api) {
    switch (api) {
        case GraphicsApi::OpenGL: return true;
        case GraphicsApi::Vulkan:
#ifdef FALCON_HAS_VULKAN
            return vulkan::compiledIn();
#else
            return false;
#endif
        case GraphicsApi::Direct3D10:
            // Device create works on Windows (see src/dx/). Full gl:: emulator not linked yet, so
            // graphicsApiRenders stays false and the window uses OpenGL for real frames.
            return falcon::dx::compiledIn() && false;
    }
    return false;
}

GraphicsApi effectiveGraphicsApi(GraphicsApi requested, std::string* note) {
    if (graphicsApiRenders(requested)) {
        if (note != nullptr) note->clear();
        return requested;
    }
    if (note != nullptr) {
        *note = "this build has no " + std::string(graphicsApiId(requested)) + " renderer: drawing with opengl";
    }
    return GraphicsApi::OpenGL;
}

std::string graphicsApiTooltip(GraphicsApi api) {
    std::string text = "Which graphics API to use for rendering. Takes effect the next time the game starts.";
    switch (api) {
        case GraphicsApi::OpenGL: break;
        case GraphicsApi::Vulkan:
            if (graphicsApiRenders(api)) {
                text += "\n\nNeeds a graphics card and driver with Vulkan 1.3. When this PC has none, or Vulkan does not start, the game draws with OpenGL instead "
                        "(the log says why).";
            } else {
                text += "\n\nThis build has no Vulkan renderer, so the game draws with OpenGL (your choice is remembered).";
            }
            break;
        case GraphicsApi::Direct3D10:
            text += "\n\nDirect3D 10, feature level 10.0, shader model 4.0. "
                    "This tree can create an ID3D10Device on Windows (src/dx/). "
                    "The full draw path is not linked yet, so frames still use OpenGL; your choice is saved.";
            break;
    }
    return text;
}

}  // namespace falcon
