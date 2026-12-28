#pragma once
#include <cstdint>
namespace latenightfm {
struct Desktop {
    static constexpr int w = 780, h = 285;
    uint32_t pixels[w * h]{};
    const void *plugin = nullptr;
    void *native = nullptr;
    bool paintNow(bool force = false);
    void pointer(int phase, int x, int y);
    bool attach(void *parent);
    void remove();
    bool show(bool visible);
};
} // namespace latenightfm
