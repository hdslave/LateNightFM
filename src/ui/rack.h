// The editor uses the host's CPU surface. No buffer or lock is shared with the audio thread.
#include "lettering.h"
using Color = uint32_t;
constexpr Color plate = 0xff303333, shadow = 0xff161919, rim = 0xff565956, silk = 0xffddddd2, label = 0xffbfc3bb;
constexpr Color glass = 0xff131f1b, grid = 0xff3b5146, traceInk = 0xffb4c9b1, dim = 0xff667f70;
constexpr Color amber = 0xffe5b373, lcd = 0xffabb58c, lcdInk = 0xff202a1b;
struct Canvas {
    Color *px;
    int w, h, stride, W, H;
    void box(int x, int y, int dx, int dy, Color c) const {
        int l = std::max(0, x), t = std::max(0, y), r = std::min(W, x + dx), b = std::min(H, y + dy);
        if (l >= r || t >= b)
            return;
        if (W != w) {
            l = l * w / W;
            r = r * w / W;
        }
        if (H != h) {
            t = t * h / H;
            b = b * h / H;
        }
        for (int j = t; j < b; ++j)
            std::fill(px + j * stride + l, px + j * stride + r, c);
    }
    void edge(int x, int y, int dx, int dy, Color c) const {
        box(x, y, dx, 1, c);
        box(x, y + dy - 1, dx, 1, c);
        box(x, y, 1, dy, c);
        box(x + dx - 1, y, 1, dy, c);
    }
    // Antialias thin diagonals with two pixels per step on the longer axis.
    void dot(int x, int y, Color c, unsigned a) const {
        if (!a || unsigned(x) >= unsigned(w) || unsigned(y) >= unsigned(h))
            return;
        auto &v = px[y * stride + x];
        const unsigned rb = 0xff00ff, g = 0x00ff00;
        v = 0xff000000 | ((((c & rb) * a + (v & rb) * (256 - a)) >> 8) & rb) |
            ((((c & g) * a + (v & g) * (256 - a)) >> 8) & g);
    }
    void stroke(int x, int y, int u, int v, Color c) const {
        if (W != w) {
            x = x * w / W;
            u = u * w / W;
        }
        if (H != h) {
            y = y * h / H;
            v = v * h / H;
        }
        bool vertical = std::abs(u - x) < std::abs(v - y);
        if (vertical) {
            std::swap(x, y);
            std::swap(u, v);
        }
        if (x > u) {
            std::swap(x, u);
            std::swap(y, v);
        }
        int step = (v - y) * 256 / std::max(1, u - x), p = y * 256;
        for (; x <= u; ++x, p += step) {
            int i = p >> 8;
            unsigned a = p & 255;
            dot(vertical ? i : x, vertical ? x : i, c, 256 - a);
            if (a)
                dot(vertical ? i + 1 : x, vertical ? x : i + 1, c, a);
        }
    }
    void text(int x, int y, const char *s, Color ink, int z = 1, bool center = false, int advance = 0) const {
        if (!advance)
            advance = 7 * z;
        if (center)
            x -= (int(std::strlen(s)) * advance - advance + 6 * z) / 2;
        while (*s) {
            unsigned ch = uint8_t(*s++);
            if (ch >= 'a' && ch <= 'z')
                ch -= 32;
            const auto &g = hdui::font::glyphs[(ch >= 32 && ch < 127 ? ch : 63) - 32];
            for (int j = 0; j < 12; ++j)
                for (int b = g[j], k = 0; b; ++k, b >>= 1)
                    if (b & 1)
                        box(x + k * z, y + j * z, z, z, ink);
            x += advance;
        }
    }
    // Faceplate lettering has proportional spacing. The LCD uses the fixed-pitch font.
    void engrave(int cx, int y, const char *title, Color ink, bool logo = false) const {
        auto glyph = [](char c) -> const Stamp & {
            if (c >= 'a' && c <= 'z')
                c -= 32;
            return stamps[c >= 'A' && c <= 'Z' ? c - 'A' + 1 : c >= '0' && c <= '9' ? c - '0' + 27 : 0];
        };
        int width = 0;
        for (auto s = title; *s; ++s)
            width += glyph(*s).width + 1;
        int zoom = logo ? 14 : 10;
        int x = cx - width * zoom / 20;
        for (int offset = 0; *title; ++title) {
            const auto &g = glyph(*title);
            int dx = (g.width * zoom + 9) / 10;
            for (int j = 0; j < (logo ? 16 : 12); ++j) {
                auto &row = g.rows[logo ? j * 3 / 4 : j];
                for (int i = 0; i < dx; ++i) {
                    int col = i * 10 / zoom;
                    unsigned a = (row[col / 2] >> (col % 2 ? 0 : 4)) & 15;
                    if (!a)
                        continue;
                    int u = x + (offset * zoom) / 10 + i + (logo ? (15 - j) / 4 : 0);
                    if (w == W && h == H) {
                        dot(u, y + j, ink, a * 17);
                        if (logo)
                            dot(u + 1, y + j, ink, a * 17);
                    } else if (a >= 6)
                        box(u, y + j, logo ? 2 : 1, 1, ink);
                }
            }
            offset += g.width + 1;
        }
    }
    void nameplate(int x, int y) const { engrave(x + 58, y, "LATE NIGHT", silk, true); }
    void recess(int x, int y, int dx, int dy, Color fill = glass) const {
        box(x, y, dx, dy, shadow);
        box(x, y + dy - 1, dx, 1, rim);
        box(x + 2, y + 2, dx - 4, dy - 5, fill);
    }
    void lamp(int x, int y, bool on) const {
        box(x - 1, y - 1, 10, 6, shadow);
        box(x, y, 8, 4, on ? amber : 0xff262c29);
        if (on)
            box(x, y, 8, 1, 0xfff6cf94);
    }
    void key(int x, int y, int dx, int dy, const char *title, bool active, bool indicator = true) const {
        box(x, y, dx, dy, shadow);
        box(x + 1, y + 1, dx - 2, dy - 4, active ? 0xff515555 : 0xff434748);
        box(x + 2, y + 1, dx - 4, 1, 0xff6a6e6b);
        box(x + 1, y + dy - 6, dx - 2, 3, 0xff393c3d);
        if (indicator)
            lamp(x + 10, y + dy / 2 - 3, active);
        if (indicator)
            engrave(x + dx / 2 + 6, y + dy / 2 - 7, title, active ? amber : silk);
        else
            text(x + dx / 2, y + dy / 2 - 9, title, silk, 2, true);
    }
    void screw(int x, int y) const {
        box(x - 5, y - 3, 11, 7, shadow);
        box(x - 3, y - 5, 7, 11, shadow);
        box(x - 3, y - 3, 7, 7, rim);
        stroke(x - 3, y - 2, x + 3, y + 2, shadow);
    }
    void dial(int x, int y, int i, int value, bool focus) const {
        // Printed scale and fixed body. Only the pointer rotates.
        static constexpr int8_t scale[][2] = {{-18, 17}, {-23, 10}, {-25, 0}, {-23, -10}, {-18, -18},
                                              {-9, -23}, {0, -25},  {9, -23}, {18, -18},  {23, -10},
                                              {25, 0},   {23, 10},  {18, 17}};
        int size = W == 320 ? 17 : 21;
        for (auto &d : scale)
            stroke(x + d[0] * size / 21, y + d[1] * size / 21, x + d[0] * size / 19, y + d[1] * size / 19, label);
        for (int j = -size; j <= size; ++j) {
            int r = int(std::sqrt(float(size * size - j * j)));
            box(x - r, y + j + 2, r * 2 + 1, 1, shadow);
            box(x - r, y + j, r * 2 + 1, 1, j < 0 ? 0xff747875 : 0xff232626);
        }
        for (int j = 2 - size; j <= size - 2; ++j) {
            int r = int(std::sqrt(float((size - 2) * (size - 2) - j * j)));
            box(x - r, y + j, r * 2 + 1, 1, 0xff363a3au + 0x10101u * unsigned((19 - j) / 3));
        }
        const auto &d = spec(i);
        double a = (double(value - d.lo) / (d.hi - d.lo) - .5) * 4.7;
        int u = int(std::round((size - 2) * std::sin(a))), v = -int(std::round((size - 2) * std::cos(a)));
        for (int j = 0; j < 3; ++j) {
            bool upright = std::abs(u) < std::abs(v);
            int dx = upright ? j - 1 : 0, dy = upright ? 0 : j - 1;
            stroke(x + u / 3 + dx, y + v / 3 + dy, x + u + dx, y + v + dy, focus ? amber : silk);
        }
    }
};
#if !defined(SP16)
// A small stack of operator cycles, scaled by output level and the shape of the first decay.
// This is a parameter diagram. It never samples the voice engine or polls for notes.
static void waveMesh(const Canvas &g, Instance &s, int n, int x, int y, int w, int h) {
    int k = op(n), wave = s.get(k + Wave), level = s.get(k + Level);
    bool on = s.get(k + Enabled);
    int dx = w / 5, dy = h / 3, range = w - dx;
    constexpr int samples = 48, rows = 6;
    int amplitude[samples + 1], last[samples + 1]{};
    for (int j = 0; j <= samples; j++) {
        // Mirror a quarter-cycle across the 48 mesh columns on the editor thread.
        static constexpr double quarter[] = {
            0,           .1305261922, .2588190451, .3826834324, .5, .6087614290, .7071067812, .7933533403,
            .8660254038, .9238795325, .9659258263, .9914448614, 1};
        int phase = (wave >= 5 ? 2 * j : j) % samples;
        double a = quarter[12 - std::abs(phase % 24 - 12)];
        if (phase >= 24)
            a = -a;
        if (wave % 2 == 0)
            a *= std::abs(a);
        if (wave >= 7)
            a = std::abs(a);
        if (wave >= 3 && j >= samples / 2)
            a = 0;
        amplitude[j] = int(std::round(a * h * level / 330.));
    }
    int decay = s.get(k + Decay), sustain = s.get(k + Sustain);
    for (int row = rows; row >= 0; --row) {
        int ox = x + row * dx / rows, oy = y + (h + dy) / 2 - row * dy / rows;
        int gain = on ? 100 - row * decay * (15 - sustain) * 65 / (rows * 31 * 15) : 0;
        int px = 0, py = 0;
        for (int j = 0; j <= samples; j++) {
            int xx = ox + range * j / samples, yy = oy - amplitude[j] * gain / 100;
            if (row < rows && j % 4 == 0)
                g.stroke(x + (row + 1) * dx / rows + range * j / samples, last[j], xx, yy, grid);
            if (j)
                g.stroke(px, py, xx, yy, !on ? grid : row ? dim : traceInk);
            last[j] = yy;
            px = xx;
            py = yy;
        }
    }
}
static void operatorScreen(const Canvas &g, Instance &s, int n, int x, int y, int w, int h) {
    int k = op(n);
    bool on = s.get(k + Enabled);
    bool carrier = carriers(s.get(Algorithm)) & (1 << (n - 1));
    g.recess(x, y, w, h);
    char id[] = {'O', 'P', char('0' + n), 0};
    g.text(x + 8, y + 6, id, !on ? dim : carrier ? amber : traceInk);
    char ratio[16];
    if (!on)
        std::snprintf(ratio, sizeof(ratio), "OFF");
    else if (s.get(k + Fixed))
        std::snprintf(ratio, sizeof(ratio), "%d HZ",
                      fixedHz(s.get(k + Ratio), s.get(k + Fine), s.get(k + Range)));
    else
        std::snprintf(ratio, sizeof(ratio), "%.2fx", multiplier(s.get(k + Ratio), s.get(k + Fine)));
    g.text(x + w - 7 - int(std::strlen(ratio)) * 7, y + 6, ratio, on ? traceInk : dim);
    waveMesh(g, s, n, x + 8, y + 17, w - 17, h - 29);
    g.box(x + 8, y + h - 8, w - 16, 2, grid);
    if (on)
        g.box(x + 8, y + h - 8, (w - 16) * s.get(k) / 99, 2, carrier ? amber : traceInk);
}
// Node positions in signal-flow order, indexed by operator number minus one.
// The input hit map uses the same layout. A mask names every downstream operator.
#endif
struct Routing {
    int x[4], y[4], dest[4];
};
static constexpr Routing routes[] = {
    {{203, 144, 85, 26}, {34, 34, 34, 34}, {0, 1, 2, 4}},  {{203, 128, 48, 48}, {34, 34, 51, 17}, {0, 1, 2, 2}},
    {{203, 113, 38, 113}, {34, 51, 51, 17}, {0, 1, 2, 1}}, {{203, 113, 113, 38}, {34, 51, 17, 17}, {0, 1, 1, 4}},
    {{175, 53, 175, 53}, {51, 51, 17, 17}, {0, 1, 0, 4}},  {{203, 143, 83, 26}, {53, 34, 15, 34}, {0, 0, 0, 7}},
    {{203, 143, 83, 26}, {34, 34, 34, 34}, {0, 0, 0, 4}},  {{203, 144, 85, 26}, {34, 34, 34, 34}, {0, 0, 0, 0}}};
#if !defined(SP16)
static void routing(const Canvas &g, Instance &s, int left, int top, int w, int h) {
    int algorithm = s.get(Algorithm);
    const auto &r = routes[algorithm - 1];
    g.recess(left, top, w, h);
    int x[4], y[4];
    for (int i = 0; i < 4; ++i) {
        x[i] = left + r.x[i] * w / 240;
        y[i] = top + r.y[i] * h / 76;
    }
    // Use a separate output bus, so parallel carriers never look like a serial connection.
    int bus = left + w - 10;
    int halfW = w >= 200 ? 13 : 9, halfH = h >= 70 ? 10 : 7;
    int minY = top + h, maxY = top;
    for (int i = 0; i < 4; ++i) {
        if (r.dest[i]) {
            for (int j = 0; j < i; ++j)
                if (r.dest[i] & (1 << j)) {
                    if (algorithm == 6) {
                        g.stroke(x[i], y[i], x[i] + halfW + 9, y[j], dim);
                        g.stroke(x[i] + halfW + 9, y[j], x[j], y[j], dim);
                    } else
                        g.stroke(x[i], y[i], x[j], y[j], traceInk);
                }
        } else if (algorithm >= 7) {
            g.stroke(x[i], y[i], x[i], top + h - 9, amber);
            g.stroke(x[i], top + h - 9, bus, top + h - 9, amber);
        } else {
            g.stroke(x[i], y[i], bus, y[i], amber);
            minY = std::min(minY, y[i]);
            maxY = std::max(maxY, y[i]);
        }
    }
    if (algorithm < 7)
        g.stroke(bus, minY, bus, maxY, amber);
    int outY = algorithm >= 7 ? top + h - 9 : (minY + maxY) / 2;
    g.box(bus - 2, outY - 2, 5, 5, amber);
    for (int i = 0; i < 4; ++i) {
        bool enabled = s.get(op(i + 1, Enabled));
        bool carrier = !r.dest[i];
        Color ink = !enabled ? dim : carrier ? amber : traceInk;
        g.box(x[i] - halfW, y[i] - halfH, 2 * halfW + 1, 2 * halfH + 1, carrier && enabled ? ink : glass);
        g.edge(x[i] - halfW, y[i] - halfH, 2 * halfW + 1, 2 * halfH + 1, ink);
        char id[] = {char('1' + i), 0};
        g.text(x[i], y[i] - (halfH == 10 ? 8 : 4), id, carrier && enabled ? glass : ink, halfH == 10 ? 2 : 1,
               true);
    }
}
#endif
