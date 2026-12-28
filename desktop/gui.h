#ifdef __APPLE__
constexpr auto windowAPI = CLAP_WINDOW_API_COCOA;
#else
constexpr auto windowAPI = CLAP_WINDOW_API_WIN32;
#endif
bool Desktop::paintNow(bool force) {
    return paint(self(plugin), pixels, w, h, w, force);
}
void Desktop::pointer(int phase, int x, int y) {
    touch(plugin, phase, x, y);
}
static bool supports(Plugin, const char *api, bool floating) {
    return !floating && api && !std::strcmp(api, windowAPI);
}
static void destroyEditor(Plugin p) {
    auto &s = of(p);
    if (!s.window)
        return;
    finishDrag(s);
    s.window->remove();
    delete s.window;
    s.window = nullptr;
}
static const clap_plugin_gui_t gui = {
    supports,
    [](Plugin, const char **api, bool *floating) {
        *api = windowAPI;
        *floating = false;
        return true;
    },
    [](Plugin p, const char *api, bool floating) {
        auto &s = of(p);
        if (s.window || !supports(p, api, floating))
            return false;
        s.window = new (std::nothrow) Desktop;
        if (!s.window)
            return false;
        s.window->plugin = p;
        s.window->paintNow(true);
        return true;
    },
    destroyEditor,
    [](Plugin, double) { return false; },
    [](Plugin, uint32_t *w, uint32_t *h) {
        *w = Desktop::w;
        *h = Desktop::h;
        return true;
    },
    [](Plugin) { return false; },
    [](Plugin, clap_gui_resize_hints_t *) { return false; },
    [](Plugin, uint32_t *w, uint32_t *h) {
        *w = Desktop::w;
        *h = Desktop::h;
        return true;
    },
    [](Plugin, uint32_t w, uint32_t h) { return w == Desktop::w && h == Desktop::h; },
    [](Plugin p, const clap_window_t *win) {
        auto *d = of(p).window;
        if (!d || !win || !supports(p, win->api, false))
            return false;
#ifdef __APPLE__
        return d->attach(win->cocoa);
#else
        return d->attach(win->win32);
#endif
    },
    [](Plugin, const clap_window_t *) { return false; },
    [](Plugin, const char *) {},
    [](Plugin p) {
        auto *d = of(p).window;
        return d && d->show(true);
    },
    [](Plugin p) {
        auto *d = of(p).window;
        return d && d->show(false);
    }};
