// The host owns the preset strip and the six value readouts. These are the
// boundaries between their centres on the 780-pixel instrument surface.
namespace face {
constexpr int edges[] = {0, 116, 253, 390, 527, 664, 780};
constexpr int middle(int col) {
    return (edges[col] + edges[col + 1]) / 2;
}
constexpr int column(int x) {
    int c = 0;
    while (c < 5 && x >= edges[c + 1])
        ++c;
    return c;
}
constexpr int browse[] = {PlayPage, 0, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 15, 1, 16, 17, 18, 19, 20};
static_assert(sizeof(browse) / sizeof(*browse) == Pages);
constexpr int section(int page) {
    return page == PlayPage ? 1 : page == 0 ? 2 : page >= 2 && page < PlayPage ? 3 : page == 15 ? 4 : 5;
}
constexpr Color mint = 0xffb7d6b4, gold = 0xffe5b77d, cool = 0xffa0bbc8, faint = 0xff475955;
constexpr Color paper = 0xffd7dfd6, rock = 0xff1e282a, border = 0xff3c494b, dark = 0xff101816;
static Color shade(Color a, Color b, int t) {
    constexpr unsigned rb = 0xff00ff, g = 0xff00;
    return 0xff000000 | ((((a & rb) * (256 - t) + (b & rb) * t) >> 8) & rb) |
           ((((a & g) * (256 - t) + (b & g) * t) >> 8) & g);
}
struct Pane {
    const Canvas &g;
    int x, y, w, h;
    Color ink;
    int X(float u) const { return x + 8 + int((w - 16) * u + .5f); }
    int Y(float v) const { return y + h - 12 - int((h - 24) * v + .5f); }
    void point(int a, int b) const {
        g.box(a - 4, b - 3, 9, 7, dark);
        g.box(a - 3, b - 4, 7, 9, dark);
        g.box(a - 3, b - 2, 7, 5, ink);
        g.box(a - 2, b - 3, 5, 7, ink);
        g.box(a - 1, b - 1, 3, 3, paper);
    }
    void line(int a, int b, int c, int d, Color color, bool bold = false) const {
        g.stroke(a, b, c, d, color);
        if (bold)
            g.stroke(a, b + 1, c, d + 1, color);
    }
    void ground() const {
        g.box(x + 2, y, w - 4, h, border);
        g.box(x, y + 2, w, h - 4, border);
        for (int j = 1; j < h - 1; j++) {
            int margin = (j == 1 || j == h - 2) ? 2 : 1;
            g.box(x + margin, y + j, w - 2 * margin, 1, shade(0xff192325, 0xff0c1214, 256 * j / h));
        }
        for (int i = 1; i < 8; ++i)
            g.box(x + 3, y + i * h / 8, w - 6, 1, 0xff202b2c);
        for (int a = x + w / 2 % 32; a < x + w - 3; a += 32)
            if (a > x + 2)
                g.box(a, y + 3, 1, h - 6, 0xff202b2c);
    }
    void fader(float v, bool bipolar = false) const {
        int a = x + w / 2, top = Y(.9f), bottom = Y(.1f), pos = Y(.1f + .8f * v);
        int base = bipolar ? Y(.5f) : bottom;
        const int r = std::min(w / 5, 25);
        for (int j = 0; j <= 16; j++) {
            int b = top + j * (bottom - top) / 16;
            int l = j % 4 ? 4 : 10;
            g.box(a - r - 6 - l, b, l, 1, faint);
            g.box(a + r + 6, b, l, 1, faint);
        }
        g.box(a - r, top, 2 * r, bottom - top, 0xff0d1516);
        for (int j = std::min(base, pos); j < std::max(base, pos); ++j)
            g.box(a - r, j, 2 * r, 1, shade(ink, dark, 88 + std::abs(j - pos) * 135 / (bottom - top)));
        g.box(a - r - 3, pos - 3, r * 2 + 6, 7, dark);
        g.box(a - r - 2, pos - 2, r * 2 + 4, 4, ink);
        g.box(a - r, pos - 2, r * 2, 1, paper);
    }
};
// One cycle, linearly interpolated. Editor-only diagrams, independent of audio.
static float sine(float u) {
    constexpr float q[] = {0, .19509f, .38268f, .55557f, .70711f, .83147f, .92388f, .98079f, 1.f};
    float z = (u - std::floor(u)) * 32;
    int j = int(z);
    float a = q[8 - std::abs(j % 16 - 8)], b = q[8 - std::abs((j + 1) % 16 - 8)];
    return (j >= 16 ? -1 : 1) * (a + (b - a) * (z - j));
}
static float wave(float u, int shape) {
    float phase = u - std::floor(u);
    float v = sine(phase * (shape >= 5 ? 2.f : 1.f));
    if (shape >= 3 && phase >= .5f)
        return 0;
    if (!(shape & 1))
        v *= std::abs(v);
    return shape >= 7 ? std::abs(v) : v;
}
// A receding wireframe shows a family of shapes. The front edge is the setting.
template <class Trace> static void mesh(const Pane &p, Trace trace, bool links = false) {
    int back[97]{};
    int steps = p.w > 170 ? 96 : 48;
    for (int row = 8; row >= 0; --row) {
        float z = row * .125f;
        int dx = row * (p.w / 8) / 8;
        int last = 0, px = 0;
        Color c = row ? shade(p.ink, 0xff121e1d, 85 + row * 17) : p.ink;
        for (int j = 0; j <= steps; ++j) {
            float t = float(j) / steps;
            int a = p.X(.875f * t) + dx;
            int b = p.Y(.025f + .32f * z + .62f * std::clamp(trace(t, z), 0.f, 1.f));
            if (row < 8 && links && j % (steps / 12) == 0)
                p.g.stroke(a, b, p.X(.875f * t) + (row + 1) * (p.w / 8) / 8, back[j], 0xff384a45);
            if (j)
                p.line(px, last, a, b, c, !row);
            last = back[j] = b;
            px = a;
        }
    }
}
static void velocity(const Pane &p, float v) {
    for (int j = 0; j < 12; j++) {
        float t = (j + 1) / 12.f;
        float level = t + (.5f - v) * 1.8f * t * (1 - t);
        int x = p.X(j / 12.f), b = p.Y(.08f + .82f * level);
        int w = std::max(2, p.X(t) - x - 3);
        p.g.box(x, b, w, p.Y(.08f) - b, shade(dark, p.ink, 49 + j * 6));
        p.g.box(x, b, w, 3, p.ink);
    }
}
static void glide(const Pane &p, float v) {
    int x = p.X(.23f), x2 = p.X(.26f + .54f * v), lo = p.Y(.24f), hi = p.Y(.76f);
    p.g.box(x, hi, 1, lo - hi, faint);
    p.line(p.X(0), lo, x, lo, p.ink, true);
    p.line(x, lo, x2, hi, p.ink, true);
    p.line(x2, hi, p.X(1), hi, p.ink, true);
    p.point(x, lo);
    p.point(x2, hi);
}
static void play(const Pane &p, int j, float v, const int *a) {
    switch (j) {
    case 0:
        mesh(
            p,
            [&](float t, float z) {
                float amp = std::clamp(a[op(1)] + a[Body], 0, 99) / 99.f;
                return .5f + .42f * amp * wave(1.15f * t + .15f * z, a[op(1, Wave)]) * (1.f - .4f * z);
            },
            true);
        break;
    case 1:
        mesh(p, [&](float t, float z) {
            return .5f + .4f * sine(t + (v + .14f) * (.54f - .36f * z) * sine(t * 2));
        });
        break;
    case 2:
        mesh(
            p,
            [&](float t, float z) {
                float r = t * (1.1f - v) * 4.f;
                return .06f + .86f / (1.f + r + r * r + z * t * 3);
            },
            true);
        break;
    case 3:
        velocity(p, v);
        break;
    case 4: {
        // Pressure response. A flat line means that pressure is disabled.
        int x = p.X(0), y = p.Y(.5f), r = p.X(1);
        for (int i = -4; i <= 4; i++)
            p.g.stroke(x, y, r, p.Y(.5f + i * .1f), i ? 0xff374341 : faint);
        int end = p.Y(.1f + .8f * v);
        p.line(x, y, r, end, p.ink, true);
        p.point(x, y);
        p.point(r, end);
        break;
    }
    case 5:
        glide(p, v);
        break;
    }
}
static void envelope(const Pane &p, const int *a, int page) {
    bool variation = page >= BPage;
    int offset = variation ? 1 : 0;
    int k = page * 6 + offset;
    int ax[7], ay[7];
    ax[0] = p.x + 6;
    ay[0] = p.Y(.05f);
    float sustain = .05f + .88f * a[k + 2] / 15.f;
    float tail = .05f + (sustain - .05f) * (1 - a[k + 3] / 31.f);
    float value[] = {.93f, sustain, sustain, tail, .05f};
    for (int i = 0; i < 5; i++) {
        int j = i + offset;
        int x = edges[j], w = edges[j + 1] - x;
        float amount = i == 2 ? .5f : 1 - a[k + i] / float(i == 4 ? 15 : 31);
        ax[i + 1] = x + 12 + int((w - 24) * amount);
        ay[i + 1] = p.Y(value[i]);
        if (i)
            p.g.box(x, p.y + 1, 1, p.h - 2, 0xff374442);
    }
    ax[6] = p.x + p.w - 6;
    ay[6] = ay[5];
    for (int j = 0; j < 6; ++j) {
        int l = ax[j], r = ax[j + 1], u = ay[j], v = ay[j + 1];
        Color ink = j == 4 ? gold : p.ink;
        for (int x = l; x < r; ++x) {
            int y = u + (x - l) * (v - u) / (r - l);
            p.g.box(x, y, 1, ay[0] - y, shade(dark, ink, 30 + (ay[0] - y) * 45 / p.h));
        }
        p.line(l, u, r, v, ink, true);
    }
    for (int i = 1; i < 6; i++)
        p.point(ax[i], ay[i]);
}
static void diagram(const Pane &p, const int *a) {
    const auto &r = routes[a[Algorithm] - 1];
    int x[4], y[4];
    for (int i = 0; i < 4; i++) {
        x[i] = p.X(.045f + .94f * r.x[i] / 240.f);
        y[i] = p.Y(.9f - r.y[i] / 90.f);
    }
    for (int i = 0; i < 4; i++) {
        for (int b = 0; b < i; b++)
            if (r.dest[i] & (1 << b))
                p.line(x[i], y[i], x[b], y[b], mint, true);
        if (!r.dest[i]) {
            p.g.box(x[i], y[i], 1, p.Y(.04f) - y[i], gold);
            p.g.box(x[i], p.Y(.04f), p.X(1) - x[i], 2, gold);
        }
    }
    int h = std::min(y[3] - p.y - 6, p.h * (8 + a[Feedback] * 2) / 100);
    p.g.edge(x[3] - 18, y[3] - h, 36, h, amber);
    for (int i = 0; i < 4; i++) {
        Color ink = !a[op(i + 1, Enabled)] ? dim : r.dest[i] ? mint : gold;
        p.g.box(x[i] - 15, y[i] - 14, 31, 29, dark);
        p.g.edge(x[i] - 15, y[i] - 14, 31, 29, ink);
        char id[] = {char('1' + i), 0};
        p.g.text(x[i], y[i] - 9, id, ink, 2, true);
    }
}
static bool choice(int id) {
    int f = field(id);
    return id == Algorithm || id == Shape || id == Mode || id == Retrigger || id == Sync || id == LfoReset ||
           id == ExpressionRoute || id == LfoRoute || id == MorphTo || f == Wave || f == Enabled || f == Am ||
           f == Fixed;
}
static void options(const Pane &p, int id, int value) {
    auto d = spec(id);
    int n = d.hi - d.lo + 1, h = std::min(38, (p.h - 10) / n);
    int y = p.y + (p.h - h * n) / 2;
    for (int j = 0; j < n; ++j) {
        bool active = j + d.lo == value;
        int mid = y + j * h + h / 2;
        if (active)
            p.g.box(p.x + 6, y + j * h + 1, p.w - 12, h - 2, p.ink);
        char text[32];
        format(id, j + d.lo, text, sizeof(text));
        if (h >= 23 && std::strlen(text) < 9 && !std::strchr(text, '+'))
            p.g.engrave(p.x + p.w / 2, mid - 6, text, active ? dark : paper);
        else if (std::strchr(text, '+'))
            p.g.text(p.x + p.w / 2, mid - 9, text, active ? dark : paper, 2, true);
        else
            p.g.text(p.x + p.w / 2, mid - 5, text, active ? dark : paper, 1, true);
    }
}
static void signal(const Pane &p, int id, const int *a, float v) {
    if (id == Shape || id == Speed || id == Delay || id == Depth || id == Wheel || id == Tremolo) {
        mesh(p, [&](float t, float z) {
            float u = t * (id == Speed ? 1 + v * 3 : 1) + .1f * z;
            u -= std::floor(u);
            int kind = a[Shape];
            constexpr float steps[] = {.35f, -.52f, .78f, .2f, -.85f, .5f, .13f, -.15f};
            float waveValue = kind == 0   ? 1 - 2 * u
                              : kind == 1 ? (u < .5f ? 1.f : -1.f)
                              : kind == 2 ? 1 - 4 * std::abs(u - .5f)
                                          : steps[int(8 * u) & 7];
            float gain = id == Delay ? std::min(1.f, t / (v + .01f)) : id >= Depth ? .14f + .86f * v : 1.f;
            return .5f + .41f * waveValue * gain;
        });
    } else if (id == Tune || field(id) == Detune || field(id) == Fine) {
        for (int k = 0; k < 2; ++k) {
            int x = 0, y = 0;
            for (int j = 0; j <= 50; j++) {
                float t = j / 50.f;
                int u = p.X(t), b = p.Y(.5f + .3f * sine(t * (1.45f + k * (v - .5f)) + .025f * k));
                if (j)
                    p.line(x, y, u, b, k ? p.ink : faint, k);
                x = u;
                y = b;
            }
        }
    } else if (id == Bend || id == Transpose || id == PitchEnv || id == PitchTime) {
        int l = p.X(.04f), r = p.X(.96f), mid = p.Y(.5f);
        p.g.box(l, mid, r - l, 1, faint);
        int a1 = id == PitchTime ? p.Y(.85f) : p.Y(.12f + .76f * v);
        int a2 = id == Bend ? p.Y(.12f + .76f * (1 - v)) : mid;
        int end = id == PitchTime ? p.X(.2f + .7f * v) : p.X(.76f);
        p.line(l, a1, end, a2, p.ink, true);
        p.line(end, a2, r, a2, p.ink, true);
        p.point(l, a1);
        p.point(end, a2);
    } else if (field(id) == Velocity || field(id) == Scaling || field(id) == RateScale)
        velocity(p, v);
    else if (choice(id))
        options(p, id, a[id]);
    else
        p.fader(v, spec(id).lo < 0);
}
static void tab(const Canvas &g, int x, int y, int w, const char *name, bool selected, bool main = false) {
    Color bg = main ? (selected ? mint : 0xff1d2529) : 0xff11191c;
    g.box(x + 1, y, w - 2, 31, bg);
    g.box(x, y + 1, w, 29, bg);
    if (main) {
        g.box(x + 2, y, w - 4, 1, selected ? paper : border);
        g.box(x + 2, y + 30, w - 4, 1, selected ? dim : border);
        g.box(x, y + 2, 1, 27, selected ? mint : border);
        g.box(x + w - 1, y + 2, 1, 27, selected ? mint : border);
    } else if (selected)
        g.box(x + 5, y + 28, w - 10, 2, gold);
    g.engrave(x + w / 2, y + 9, name, selected ? (main ? dark : gold) : paper);
}
static void header(const Canvas &g, int page) {
    g.box(0, 0, 780, 285, 0);
    // Keep the wordmark inside the first encoder column at native glyph size.
    g.engrave(56, 6, "LATE NIGHT FM", paper, false, 0);
    g.box(3, 23, 82, 2, mint);
    g.box(87, 23, 22, 2, gold);
    const char *names[] = {"PLAY", "TONE", "OPERATOR", "VOICE", "MOTION"};
    for (int j = 1; j <= 5; j++)
        tab(g, edges[j] + 3, 0, edges[j + 1] - edges[j] - (j == 5 ? 3 : 6), names[j - 1], j == section(page),
            true);
    if (section(page) == 3) {
        const char *ops[] = {"OP 1", "OP 2", "OP 3", "OP 4", "PITCH", "ENV", "TOUCH"};
        for (int j = 0; j < 7; ++j)
            tab(g, 780 * j / 7, 36,
                780 * (j + 1) / 7 - 780 * j / 7 -
                    (j == 6   ? 0
                     : j == 3 ? 12
                              : 5),
                ops[j], j < 4 ? j == (page - 2) / 3 : j - 4 == (page - 2) % 3);
    } else if (section(page) == 5) {
        const char *names[] = {"LFO", "SYNC", "B1", "B2", "B3", "B4"};
        for (int j = 0; j < 6; ++j)
            tab(g, edges[j] + (j ? 3 : 0), 36, edges[j + 1] - edges[j] - (j == 0 || j == 5 ? 3 : 6), names[j],
                page == (j ? j + 15 : 1));
    }
}
static bool draw(const Canvas &g, Instance &s, bool full, sixteen_screen_rect_t *area) {
    int page = s.page;
    if (full)
        header(g, page);
    int y = section(page) == 3 || section(page) == 5 ? 72 : 36;
    Patch a;
    for (int i = 0; i < Count; i++)
        a[i] = s.get(i);
    // A changed parameter usually affects just the drawing over its knob.
    // Some controls also change a different column or an entire shared trace.
    unsigned mask = full ? 63 : 0;
    for (int i = 0; i < 6; i++) {
        int id = 6 * page + i;
        if (a[id] != s.shown[id] || (s.drag != s.shownDrag && (s.drag == id || s.shownDrag == id)))
            mask |= 1u << i;
    }
    auto changed = [&](int i) { return s.shown[i] != a[i]; };
    if (page == PlayPage && (changed(op(1)) || changed(op(1, Wave))))
        mask |= 1;
    if (page == 0)
        for (int i = 1; i <= 4; ++i)
            if (changed(op(i, Enabled)))
                mask |= 3;
    if (page == 1 && changed(Shape))
        mask = 63;
    if (page >= BPage && changed(MorphTo))
        mask |= 62;
    bool opPage = section(page) == 3;
    if (opPage && changed(page * 6 + 4) && (page - 2) % 3 == 0)
        mask |= 7;
    s.shownPage = page;
    s.shownDrag = s.drag;
    s.shown = a;
    if (!mask)
        return false;
    int l = 780, r = 0;
    int part = (page - 2) % 3;
    for (int j = 0; j < 6;) {
        int id = page * 6 + j;
        int span = page == 0 && j == 0                                            ? 2
                   : opPage && part == 0 && j == 0                                ? 3
                   : (opPage && part == 1 && j == 0) || (page >= BPage && j == 1) ? 5
                                                                                  : 1;
        if (!(((1u << span) - 1) << j & mask)) {
            j += span;
            continue;
        }
        l = std::min(l, edges[j]);
        r = std::max(r, edges[j + span]);
        int left = edges[j] + (j ? 3 : 0);
        int right = edges[j + span] - (j + span == 6 ? 0 : 3);
        Color ink = (j == 1 || j == 4) ? gold : j == 3 ? cool : mint;
        Pane p{g, left, y, right - left, 285 - y, ink};
        if (!full)
            g.box(left, y, right - left, p.h, 0);
        p.ground();
        auto d = spec(id);
        float v = float(a[id] - d.lo) / (d.hi - d.lo);
        if (page == PlayPage)
            play(p, j, v, a.data());
        else if (!page && !j)
            diagram(p, a.data());
        else if (span == 5)
            envelope(p, a.data(), page);
        else if (span == 3) {
            int n = 1 + (page - 2) / 3;
            float cycles = std::clamp(float(multiplier(a[id + Ratio], a[id + Fine])), .5f, 8.f);
            mesh(
                p,
                [&](float t, float z) {
                    return .5f + .44f * v * wave(t * cycles + z * .15f, a[id + Wave]) * (1 - z * .52f);
                },
                true);
            for (int k = 1; k <= 2; k++)
                g.box(edges[k], y + 3, 1, p.h - 6, 0xff374442);
            char tag[] = {'O', 'P', char('0' + n), 0};
            g.text(left + 10, y + 9, tag, dim);
        } else
            signal(p, id, a.data(), v);
        if (page >= BPage && span == 5 && a[MorphTo])
            g.text(right - 95, y + 8, "CUSTOM B OFF", gold);
        if (s.drag >= id && s.drag < id + span) {
            g.edge(left + 1, y + 1, p.w - 2, p.h - 2, ink);
            g.box(middle(s.drag % 6) - 24, 281, 48, 3, ink);
        }
        j += span;
    }
    if (area) {
        int start = full ? 0 : y;
        *area = {int16_t(l), int16_t(start), uint16_t(r - l), uint16_t(285 - start)};
        if (g.w != 780 || g.h != 285)
            *area = {0, 0, uint16_t(g.w), uint16_t(g.h)};
    }
    return true;
}
} // namespace face
static bool paint(Instance &s, Color *px, int w, int h, int stride, bool force,
                  sixteen_screen_rect_t *area = nullptr) {
    if (!px || w <= 0 || h <= 0 || stride < w)
        return false;
    unsigned serial = s.revision.load();
    if (!force && s.painted == serial && w == s.width && h == s.height)
        return false;
    bool full = force || s.shownPage != s.page || s.width != w || s.height != h || w != 780 || h != 285;
    s.width = w;
    s.height = h;
    s.painted = serial;
    return face::draw({px, w, h, stride, 780, 285}, s, full, area);
}
static void finishDrag(Instance &s) {
    if (s.drag >= 0) {
        if (s.axis)
            s.edit(s.drag, s.get(s.drag), End);
        s.drag = -1;
        s.redraw();
    }
}
static void jump(Instance &s, int page) {
    finishDrag(s);
    if (page != PlayPage)
        s.priorPage = page;
    if (face::section(page) == 3)
        s.operatorPage = page;
    if (face::section(page) == 5)
        s.motionPage = page;
    choosePage(s, page);
}
static void opened(const void *p, uint16_t w, uint16_t h) {
    auto &s = self(p);
    s.width = std::max(1, int(w));
    s.height = std::max(1, int(h));
    s.shownPage = -1;
    jump(s, s.page);
}
static void closePanel(const void *p) {
    finishDrag(self(p));
}
static bool turn(const void *p, int32_t delta) {
    auto &s = self(p);
    int pos = 0;
    while (pos < Pages - 1 && face::browse[pos] != s.page)
        ++pos;
    jump(s, face::browse[(pos + Pages + delta % Pages) % Pages]);
    return true;
}
static bool push(const void *p) {
    auto &s = self(p);
    jump(s, s.page == PlayPage ? s.priorPage : PlayPage);
    return true;
}
static bool touch(const void *p, int32_t phase, int32_t x, int32_t y) {
    auto &s = self(p);
    x = std::clamp(x, 0, s.width - 1) * 780 / s.width;
    y = std::clamp(y, 0, s.height - 1) * 285 / s.height;
    if (phase == 0) {
        finishDrag(s);
        int col = face::column(x);
        if (y < 34) {
            int pages[] = {PlayPage, PlayPage, 0, s.operatorPage, 15, s.motionPage};
            jump(s, pages[col]);
        } else if (y < 70 && face::section(s.page) == 3) {
            int j = 7 * x / 780;
            jump(s, j < 4 ? 2 + j * 3 + (s.page - 2) % 3 : 2 + 3 * ((s.page - 2) / 3) + j - 4);
        } else if (y < 70 && face::section(s.page) == 5) {
            jump(s, col ? 15 + col : 1);
        } else {
            s.drag = s.page * 6 + col;
            s.axis = 0;
            s.origin = s.get(s.drag);
            s.downX = x;
            s.down = y;
            s.redraw();
        }
    } else if (s.drag >= 0) {
        int i = s.drag, dx = x - s.downX, dy = s.down - y;
        const auto &d = spec(i);
        if (phase == 2) {
            if (!s.axis && (face::choice(i) || i == Feedback)) {
                int value = s.origin == d.hi ? d.lo : s.origin + 1;
                if (i == Algorithm || i == Feedback) {
                    const auto &r = routes[s.get(Algorithm) - 1];
                    for (int j = 0; j < 4; ++j) {
                        int u = 8 + int(234 * (.045f + .94f * r.x[j] / 240.f) + .5f);
                        int v = 273 - int(225 * (.9f - r.y[j] / 90.f) + .5f);
                        if (std::abs(s.downX - u) <= 20 && std::abs(s.down - v) <= 20) {
                            jump(s, 2 + 3 * j);
                            return true;
                        }
                    }
                }
                if (i != Algorithm && i != Feedback && i != Shape && field(i) != Wave) {
                    int y0 = face::section(s.page) == 3 || face::section(s.page) == 5 ? 72 : 36;
                    int n = d.hi - d.lo + 1, h = std::min(38, (285 - y0 - 10) / n);
                    int offset = s.down - y0 - (285 - y0 - h * n) / 2;
                    if (offset >= 0 && offset < h * n)
                        value = d.lo + offset / h;
                }
                if (i != Feedback && value != s.origin)
                    s.edit(i, value, Begin | Pending | End);
            }
            finishDrag(s);
        } else {
            if (!s.axis) {
                if (std::max(std::abs(dx), std::abs(dy)) < 4)
                    return true;
                s.axis = std::abs(dx) > std::abs(dy) ? 1 : 2;
                s.edit(i, s.origin, Begin);
            }
            int delta = s.axis == 1 ? dx : dy;
            int v = s.origin + int(std::round(delta * std::max(.05, (d.hi - d.lo) / 160.)));
            s.edit(i, v, Pending);
        }
    }
    return true;
}
