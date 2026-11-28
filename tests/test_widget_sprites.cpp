#include "falcon/ui/widgets.hpp"

#include <cstdio>
#include <string_view>

int main() {
    int failures = 0;
    const auto check = [&](bool condition, std::string_view name) {
        if (!condition) {
            std::fprintf(stderr, "CHECK failed: %.*s\n", static_cast<int>(name.size()), name.data());
            ++failures;
        }
    };

    check(falcon::buttonSprite(true, false) == std::string_view("widget/button"), "idle button");
    check(falcon::buttonSprite(true, true) == std::string_view("widget/button_highlighted"), "highlighted button");
    check(falcon::buttonSprite(false, false) == std::string_view("widget/button_disabled"), "disabled button");
    check(falcon::buttonSprite(false, true) == std::string_view("widget/button_disabled"), "disabled button stays disabled");

    check(falcon::checkboxSprite(false, false) == std::string_view("widget/checkbox"), "idle checkbox");
    check(falcon::checkboxSprite(false, true) == std::string_view("widget/checkbox_highlighted"), "focused checkbox");
    check(falcon::checkboxSprite(true, false) == std::string_view("widget/checkbox_selected"), "selected checkbox");
    check(falcon::checkboxSprite(true, true) == std::string_view("widget/checkbox_selected_highlighted"), "focused selected checkbox");

    if (failures != 0) return 1;
    std::puts("Widget sprite tests passed");
    return 0;
}
