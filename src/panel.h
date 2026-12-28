// Included in namespace latenightfm. Only the editor thread paints or routes gestures.
#include "ui/rack.h"
static void choosePage(Instance &s, int page) {
    s.page = std::clamp(page, 0, Pages - 1);
    s.focus = 0;
    s.editing = false;
#if defined(SP16)
    if (s.remote && s.remote->suggest_page)
        s.remote->suggest_page(s.host, s.page);
#endif
    s.redraw();
}
#if defined(SP16)
#include "ui/sp16.h"
static const sixteen_plugin_screen_t screen2 = {
    sizeof(screen2),
    2,
    [](const void *, uint16_t *w, uint16_t *h) {
        *w = 780;
        *h = 285;
        return true;
    },
    opened,
    closePanel,
    [](const void *p, const sixteen_screen_surface_t *f, bool force, sixteen_screen_rect_t *d,
       uint32_t max) -> uint32_t {
        if (!f || f->struct_size < sizeof(*f) || f->version < 2 || !d || !max)
            return 0;
        if (!paint(self(p), f->pixels, f->width, f->height, f->stride, force, d))
            return 0;
        return 1;
    },
    touch,
    turn,
    push};
static const sixteen_plugin_screen_v1_t screen1 = {
    [](const void *p) { opened(p, 780, 285); },
    closePanel,
    [](const void *p, const sixteen_screen_surface_v1_t *f, bool force) {
        return paint(self(p), f->pixels, f->width, f->height, f->stride, force);
    },
    touch,
    turn,
    push,
    [](const void *p, uint32_t *ids, char *name) {
        auto &s = self(p);
        for (int i = 0; i < 6; ++i)
            ids[i] = 6 * s.page + i;
        std::strcpy(name, pages[s.page]);
        return true;
    }};
#else
static bool modified(Instance &s) {
    const auto &p = presetTable[s.preset].data;
    for (int i = 0; i < Count; ++i)
        if (s.get(i) != p[i])
            return true;
    return false;
}
static void patch(Instance &s, int delta) {
    const auto &next = presetTable[(s.preset.load() + Presets + delta % Presets) % Presets];
    selectPreset(&s.plugin, CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN, nullptr, next.key);
}
// A stored B endpoint has six fields per operator. Its envelope uses the same
// geometry as A, even when a factory target is temporarily selected.
static void envelope(const Canvas &g, Instance &s, int k, int x, int y, int w, int h) {
    g.recess(x, y, w, h);
    auto eg = [&](Field f) { return s.get(k + (k >= Variation ? int(f) - Attack + 1 : int(f))); };
    int l = x + 9, b = y + h - 10, r = x + w - 10, t = y + 10;
    for (int i = 1; i < 8; i++)
        g.box(l + (r - l) * i / 8, t, 1, b - t, grid);
    for (int i = 0; i <= 4; i++)
        g.box(l, t + (b - t) * i / 4, r - l, 1, grid);
    int peak = l + 4 + (r - l) * (31 - eg(Attack)) / 130;
    int knee = peak + 10 + (r - l) * (31 - eg(Decay)) / 110;
    int mid = b - (b - t) * eg(Sustain) / 15;
    int release = l + (r - l) * 3 / 4, end = release + 4 + (r - release - 4) * (15 - eg(Release)) / 14;
    int tail = mid + (b - mid) * eg(Tail) / 31;
    g.stroke(l, b, peak, t, traceInk);
    g.stroke(peak, t, knee, mid, traceInk);
    g.stroke(knee, mid, release, tail, traceInk);
    g.stroke(release, tail, end, b, amber);
    g.box(peak - 2, t - 2, 5, 5, traceInk);
    g.box(knee - 2, mid - 2, 5, 5, traceInk);
    g.box(release - 2, tail - 2, 5, 5, amber);
}
#if defined(MPC)
template <class Frame> static bool drawSmall(const void *p, const Frame *f) {
    if (!f || !f->pixels || !f->width || !f->height || f->stride < f->width)
        return false;
    auto &s = self(p);
    unsigned serial = s.revision.load();
    // Pickup positions belong to the host. They can move without a parameter event.
    int pickup[3];
    bool changed = false;
    for (int j = 0; j < 3; ++j) {
        pickup[j] = f->pots_live[j] ? -1 : std::clamp(int(f->pots[j]), -1, 127);
        if (s.pickup[j] != pickup[j])
            changed = true;
        s.pickup[j] = pickup[j];
    }
    int w = int(f->width), h = int(f->height);
    if (!f->redraw_all && !changed && s.painted == serial && s.width == w && s.height == h)
        return false;
    s.painted = serial;
    s.width = w;
    s.height = h;
    Canvas g{f->pixels, w, h, int(f->stride), 320, 218};
    g.box(0, 0, 320, 218, plate);
    g.box(0, 0, 320, 1, rim);
    g.nameplate(9, 6);
    if (s.page >= BPage)
        g.text(10, 25, s.get(MorphTo) ? "CUSTOM B OFF" : "CUSTOM B", amber);
    else
        g.text(10, 25, "FM TONE GENERATOR", label);
    g.recess(138, 4, 177, 32, lcd);
    g.text(145, 11, presetTable[s.preset].name, lcdInk, 2, false, 13);
    if (modified(s))
        g.text(303, 10, "*", lcdInk);
    if (s.page >= PlayPage) {
        operatorScreen(g, s, s.page >= BPage ? s.page - BPage + 1 : 2, 5, 39, 133, 57);
        if (s.page >= BPage)
            envelope(g, s, bField(s.page - BPage + 1), 142, 39, 173, 57);
        else {
            g.recess(142, 39, 173, 57);
            g.text(152, 47, modes[s.get(Mode)], traceInk);
            g.text(230, 47, divisions[s.get(Sync)], traceInk);
            g.text(152, 65, "B", label);
            g.text(174, 65, variationName(s.get(MorphTo)), amber);
            g.box(152, 83, 151, 3, grid);
            g.box(152, 83, 1 + s.get(Morph) * 3 / 2, 3, traceInk);
        }
    } else if (s.page < 2) {
        routing(g, s, 5, 39, 150, 57);
        operatorScreen(g, s, s.page == 0 && s.focus == 1 ? 4 : 1, 159, 39, 156, 57);
    } else {
        int n = 1 + (s.page - 2) / 3;
        operatorScreen(g, s, n, 5, 39, 133, 57);
        envelope(g, s, op(n), 142, 39, 173, 57);
    }
    int bank = s.focus / 3;
    g.text(8, 101, pages[s.page], silk);
    g.box(82, 105, 32, 1, rim);
    g.text(126, 101, bank ? "BANK 2/2" : "BANK 1/2", label);
    g.lamp(221, 103, s.editing);
    g.text(239, 101, s.editing ? "PUSH DONE" : "PUSH EDIT", s.editing ? amber : label);
    for (int j = 0; j < 3; ++j) {
        int c = 55 + j * 105, k = bank * 3 + j, i = 6 * s.page + k, v = s.get(i);
        bool hit = s.focus == k;
        if (j)
            g.box(c - 53, 118, 1, 78, rim);
        g.engrave(c, 114, spec(i).name, hit ? amber : silk);
        g.dial(c, 152, i, v, hit);
        char str[24];
        format(i, v, str, sizeof(str));
        g.text(c, 179, str, hit ? amber : silk, std::strlen(str) > 8 ? 1 : 2, true,
               std::strlen(str) > 8 ? 7 : 12);
        if (pickup[j] >= 0) {
            g.box(c - 45, 198, 91, 1, rim);
            g.box(c - 46 + pickup[j] * 89 / 127, 197, 4, 3, amber);
        }
    }
    g.box(0, 203, 320, 15, shadow);
    g.text(12, 207, "-/+ PAGE", label);
    g.text(196, 207, "SOUNDS  PRESETS", label);
    return true;
}
template <class Event> static bool smallInput(const void *p, const Event *e) {
    auto &s = self(p);
    int i = s.page * 6 + s.focus;
    int delta = std::clamp(e->value, -1000, 1000);
    if (e->kind == 0) {
        if (s.editing)
            s.edit(i, s.get(i) + delta, Begin | Pending | End);
        else
            s.focus = (s.focus + 6 + delta % 6) % 6;
    } else if (e->kind == 1)
        s.editing = !s.editing;
    else if (e->kind == 2) {
        if (e->shift)
            patch(s, delta);
        else
            choosePage(s, (s.page + Pages + delta % Pages) % Pages);
    } else
        return false;
    s.redraw();
    return true;
}
static void controls(const void *p, uint32_t ids[3]) {
    auto &s = self(p);
    for (int j = 0; j < 3; ++j)
        ids[j] = s.page * 6 + (s.focus / 3) * 3 + j;
}
static const sample_screen_t sampleScreen{drawSmall, smallInput, controls};
static const melodee_screen_t melodeeScreen{drawSmall, smallInput, controls};
#else
static void header(const Canvas &g, Instance &s) {
    g.screw(12, 21);
    g.screw(766, 21);
    g.nameplate(27, 8);
    g.text(28, 26, "FM TONE GENERATOR", label);
    g.key(177, 5, 110, 34, "PLAY", s.page >= PlayPage);
    g.key(297, 5, 43, 34, "<", false, false);
    g.recess(345, 4, 212, 36, lcd);
    int preset = s.preset;
    char id[] = {'0', char('1' + preset), 0};
    g.text(352, 14, id, lcdInk, 2);
    g.box(382, 9, 1, 24, 0xff707e59);
    g.text(388, 14, presetTable[preset].name, lcdInk, 2, false, 13);
    if (modified(s))
        g.text(543, 10, "*", lcdInk);
    g.key(562, 5, 43, 34, ">", false, false);
    g.text(621, 9, pages[s.page], silk);
    char page[32];
    std::snprintf(page, sizeof(page), "PAGE %02d / %02d", s.page + 1, Pages);
    g.text(621, 24, page, label);
    g.text(744, 13, ">", label, 2, true);
}
static bool paint(Instance &s, Color *px, int w, int h, int stride, bool force) {
    if (!px || w <= 0 || h <= 0 || stride < w)
        return false;
    unsigned serial = s.revision.load();
    if (!force && s.painted == serial && s.width == w && s.height == h)
        return false;
    s.painted = serial;
    s.width = w;
    s.height = h;
    Canvas g{px, w, h, stride, 780, 285};
    g.box(0, 0, 780, 285, plate);
    g.box(0, 0, 780, 1, rim);
    g.box(0, 284, 780, 1, shadow);
    header(g, s);
    if (s.page >= PlayPage) {
        if (s.page >= BPage)
            envelope(g, s, bField(s.page - BPage + 1), 6, 45, 204, 78);
        else
            operatorScreen(g, s, 2, 6, 45, 204, 78);
        const char *labels[] = {"PLAY", "VOICE", "MOTION", "B1", "B2", "B3", "B4"};
        if (s.page >= BPage)
            g.text(221, 51, s.get(MorphTo) ? "CUSTOM OFF" : "CUSTOM", amber);
        else
            g.text(221, 51, modes[s.get(Mode)], traceInk);
        g.text(307, 51, "LFO", label);
        g.text(340, 51, divisions[s.get(Sync)], traceInk);
        g.text(435, 51, "B", label);
        g.text(452, 51, variationName(s.get(MorphTo)), amber);
        g.box(564, 54, 201, 4, shadow);
        g.box(564, 54, 1 + 2 * s.get(Morph), 4, amber);
        for (int j = 0; j < 7; j++) {
            const int x = 216 + j * 80;
            const bool active = s.page == PlayPage + j;
            g.key(x, 70, 77, 49, "", active, false);
            g.engrave(x + 39, 82, labels[j], active ? amber : silk);
            g.lamp(x + 35, 102, active);
        }
    } else if (s.page < 2) {
        routing(g, s, 6, 45, 235, 78);
        for (int j = 0; j < 4; ++j)
            operatorScreen(g, s, j + 1, 247 + j * 132, 45, 130, 78);
    } else {
        int n = 1 + (s.page - 2) / 3;
        operatorScreen(g, s, n, 6, 45, 149, 78);
        envelope(g, s, op(n), 160, 45, 262, 78);
        g.text(434, 52, "OPERATOR", label);
        char id[] = {char('0' + n), 0};
        g.text(502, 52, id, amber);
        g.box(520, 56, 249, 1, rim);
        const char *modes[] = {"PITCH", "ENV", "TOUCH"};
        for (int j = 0; j < 3; ++j)
            g.key(430 + 114 * j, 69, 110, 49, modes[j], j == (s.page - 2) % 3);
    }
    const char *tabs[] = {"TONE", "LFO", "OP 1", "OP 2", "OP 3", "OP 4"};
    int tab = s.page < 2 ? s.page : 2 + (s.page - 2) / 3;
    for (int j = 0; j < 6; ++j) {
        int x = j * 130, c = x + 65, i = s.page * 6 + j, v = s.get(i);
        bool focus = s.focus == j;
        if (j)
            g.box(x, 133, 1, 101, 0xff484d4b);
        g.engrave(c, 130, spec(i).name, focus ? amber : silk);
        g.dial(c, 178, i, v, focus);
        char str[24];
        format(i, v, str, sizeof(str));
        g.text(c, 212, str, focus ? amber : silk, std::strlen(str) > 9 ? 1 : 2, true);
        g.key(x + 4, 243, 122, 36, tabs[j], tab == j);
    }
    return true;
}
static void finishDrag(Instance &s) {
    if (s.drag >= 0) {
        s.edit(s.drag, s.get(s.drag), End);
        s.drag = -1;
    }
}
static bool touch(const void *p, int32_t phase, int32_t x, int32_t y) {
    auto &s = self(p);
    x = std::clamp(x, 0, s.width - 1) * 780 / s.width;
    y = std::clamp(y, 0, s.height - 1) * 285 / s.height;
    if (phase == 0) {
        finishDrag(s);
        int col = x / 130;
        if (y < 41) {
            if (x >= 168 && x < 293)
                choosePage(s, PlayPage);
            else if (x >= 293 && x < 610)
                patch(s, x < 350 ? -1 : 1);
            else
                choosePage(s, (s.page + 1) % Pages);
        } else if (y >= 244) {
            choosePage(
                s, col < 2 ? col : 2 + (col - 2) * 3 + (s.page < 2 || s.page >= PlayPage ? 0 : (s.page - 2) % 3));
        } else if (y >= 126) {
            s.focus = col;
            s.drag = s.page * 6 + col;
            s.origin = s.get(s.drag);
            s.down = y;
            s.edit(s.drag, s.origin, Begin);
        } else if (s.page >= PlayPage) {
            if (x >= 216 && y >= 66)
                choosePage(s, PlayPage + std::min(6, (x - 216) / 80));
        } else if (s.page >= 2 && x >= 430) {
            choosePage(s, s.page - (s.page - 2) % 3 + std::min(2, (x - 430) / 114));
        } else if (s.page < 2) {
            if (x >= 246)
                choosePage(s, 2 + 3 * std::min(3, (x - 246) / 132));
            else {
                const auto &r = routes[s.get(Algorithm) - 1];
                int best = 0, distance = 1000000;
                for (int j = 0; j < 4; ++j) {
                    int dx = x - 6 - r.x[j] * 235 / 240, dy = y - 45 - r.y[j] * 78 / 76;
                    if (dx * dx + dy * dy < distance) {
                        distance = dx * dx + dy * dy;
                        best = j;
                    }
                }
                choosePage(s, 2 + 3 * best);
            }
        } else
            choosePage(s, 0);
    } else if (s.drag >= 0) {
        int i = s.drag;
        if (phase == 2)
            finishDrag(s);
        else {
            auto &d = spec(i);
            int v = s.origin + int(std::round((s.down - y) * std::max(.12, (d.hi - d.lo) / 100.)));
            s.edit(i, v, Pending);
        }
    }
    return true;
}
#if defined(DESKTOP)
#include "gui.h"
#endif
#endif
#endif
