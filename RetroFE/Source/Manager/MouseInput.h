#pragma once
#include <cstdint>
#include <algorithm>

namespace Manager {
// The predicate queries the active RetroFE bindings.
template<class Bindings, class ButtonOf>
bool mouseButtonMapped(unsigned button, const Bindings& bindings, ButtonOf buttonOf) {
    return std::any_of(bindings.begin(), bindings.end(),
        [&](const auto& binding) { return buttonOf(binding) == button; });
}
class PointerClicks {
public:
    bool accepts(unsigned clicks, std::uint32_t now) const {
        return clicks <= 1 && (!guarded_ || now - at_ >= 300);
    }
    void guard(std::uint32_t now) { at_ = now; guarded_ = true; }
    void reset() { guarded_ = false; }
private:
    std::uint32_t at_ = 0;
    bool guarded_ = false;
};
}
