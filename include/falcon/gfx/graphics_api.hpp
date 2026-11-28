#pragma once

#include <string>
#include <string_view>

namespace falcon {

// The graphics APIs the game can be told to draw with (Video Settings -> Graphics API). There is no "Default": the player picks one.
// Direct3D 10 is the Windows feature-level 10.0 / shader model 4.0 backend. It is a saved choice even in a build that still draws with OpenGL.
enum class GraphicsApi : unsigned char { OpenGL, Vulkan, Direct3D10 };
inline constexpr int kGraphicsApiCount = 3;

// "opengl", "vulkan", "direct3d10": how the choice is kept in the options file.
[[nodiscard]] std::string_view graphicsApiId(GraphicsApi api);
// The reverse; `fallback` for anything that is not an id.
[[nodiscard]] GraphicsApi parseGraphicsApi(std::string_view id, GraphicsApi fallback = GraphicsApi::OpenGL);
// The game's translation key of its name ("options.graphicsApi.opengl"), as the setting button shows it.
[[nodiscard]] std::string_view graphicsApiTranslationKey(GraphicsApi api);

// Whether this build can actually draw the game with the API. OpenGL can. Vulkan cannot yet: its renderer is the next piece of work
// (see docs/RENDERING.md), so choosing it is remembered but the game still draws with OpenGL.
[[nodiscard]] bool graphicsApiRenders(GraphicsApi api);
// What the game really draws with for a choice: the API itself when it can render, otherwise OpenGL. `note` (may be null) is set to a
// one-line explanation when the two differ, empty otherwise.
[[nodiscard]] GraphicsApi effectiveGraphicsApi(GraphicsApi requested, std::string* note = nullptr);
// The wording of the setting's tooltip for an API, including (for one that cannot render yet) that OpenGL is used instead.
[[nodiscard]] std::string graphicsApiTooltip(GraphicsApi api);

}  // namespace falcon
