#include "../previews.hpp"
#include <wayland-client.h>
#include <wayland-cursor.h>
#include <sys/mman.h>
#include <linux/input-event-codes.h>
#include <clocale>
#include <cstdio>
#include "xdg-shell.h"
#include "xdg-activation-v1.h"
#include "fractional-scale-v1.h"
#include "viewporter.h"
#include "xdg-toplevel-icon-v1.h"
#include "input.hpp"

static void paintFrame(App &app, cairo_surface_t *image, float width, float height, float density) {
    app.zoom = min({1.f, width / 1130, height / 720});
    app.W = width / app.zoom;
    app.H = height / app.zoom;
    auto cr = cairo_create(image);
    app.begin(cr, density * app.zoom);
    app.render();
    cairo_destroy(cr);
    app.ctx = nullptr;
    cairo_surface_flush(image);
    app.dirty = false;
}
void App::preview(const wchar_t *filename, int width, int height) {
    if (storage.blocked || !storage.file.empty())
        throw profile::Invalid{};
    capture = true;
    auto image = surface(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height));
    paintFrame(*this, image.get(), width, height, 1);
    if (cairo_surface_write_to_png(image.get(), utf8(filename).c_str()) != CAIRO_STATUS_SUCCESS)
        throw std::runtime_error("Could not write offline preview.");
}

// Each slot owns its mapping until the compositor releases the corresponding buffer.
struct Buffer {
    wl_buffer *object = nullptr;
    Image image;
    int w = 0, h = 0;
    void *data = MAP_FAILED;
    bool busy = false;
    void reset() {
        image.reset();
        if (object)
            wl_buffer_destroy(object);
        if (data != MAP_FAILED)
            munmap(data, size_t(w) * h * 4);
        data = MAP_FAILED;
        object = nullptr;
    }
    ~Buffer() { reset(); }
    void allocate(wl_shm *shm, int width, int height) {
        if (w == width && h == height && object)
            return;
        reset();
        if (width <= 0 || height <= 0 || width > 16384 || height > 16384 ||
            int64_t(width) * height > 64000000)
            throw std::runtime_error("Unsupported Wayland surface size.");
        w = width;
        h = height;
        int bytes = w * h * 4;
        int fd = memfd_create("cosmos", MFD_CLOEXEC);
        if (fd < 0)
            throw std::runtime_error("Cannot create a shared buffer.");
        if (!ftruncate(fd, bytes))
            data = mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (data == MAP_FAILED) {
            close(fd);
            throw std::runtime_error("Cannot map a shared buffer.");
        }
        auto pool = wl_shm_create_pool(shm, fd, bytes);
        close(fd);
        object = wl_shm_pool_create_buffer(pool, 0, w, h, w * 4, WL_SHM_FORMAT_ARGB8888);
        wl_shm_pool_destroy(pool);
        static const wl_buffer_listener listener{
            [](void *p, wl_buffer *) { static_cast<Buffer *>(p)->busy = false; }};
        wl_buffer_add_listener(object, &listener, this);
        image = surface(cairo_image_surface_create_for_data(static_cast<unsigned char *>(data),
                                                            CAIRO_FORMAT_ARGB32, w, h, w * 4));
    }
};

struct Window {
    App &app;
    Keys keys;
    wl_display *display = nullptr;
    wl_registry *registry = nullptr;
    wl_compositor *compositor = nullptr;
    wl_shm *shm = nullptr;
    wl_seat *seat = nullptr;
    wl_pointer *pointer = nullptr;
    wl_keyboard *keyboard = nullptr;
    wl_cursor_theme *theme = nullptr;
    wl_surface *cursor = nullptr, *view = nullptr;
    std::optional<uint32_t> enterSerial, cursorEdge;
    float pointerX = -1, pointerY = -1;
    xdg_wm_base *shell = nullptr;
    xdg_activation_v1 *activation = nullptr;
    xdg_surface *xdg = nullptr;
    xdg_toplevel *top = nullptr;
    wp_fractional_scale_manager_v1 *scales = nullptr;
    wp_fractional_scale_v1 *fractional = nullptr;
    wp_viewporter *porter = nullptr;
    wp_viewport *viewport = nullptr;
    xdg_toplevel_icon_manager_v1 *icons = nullptr;
    wl_data_device_manager *manager = nullptr;
    wl_data_device *device = nullptr;
    wl_data_offer *selection = nullptr;
    wl_data_source *codeSource = nullptr;
    uint32_t inputSerial = 0;
    std::string copiedCode;
    struct Offer {
        std::string mime;
        void add(const char *name) {
            // Echo the exact MIME spelling the clipboard source advertised.
            if (!g_ascii_strcasecmp(name, "text/plain;charset=utf-8") ||
                (mime.empty() && (!strcmp(name, "text/plain") || !strcmp(name, "UTF8_STRING"))))
                mime = name;
        }
    };
    std::map<wl_data_offer *, Offer> offers;
    int pasteFd = -1, pasteTarget = -1;
    std::string pasted;
    Buffer frames[2], icon;
    int width = 1280, height = 800, boundW = 0, boundH = 0;
    bool resizing = false, fullscreen = false;
    float density = 1;
    bool configured = false, quit = false, smoke = false, presented = false;
    wl_callback *frame = nullptr;
    explicit Window(App &a) : app(a), keys{a} {}
    static Window &self(void *p) { return *static_cast<Window *>(p); }
    void destroyView() {
        leavePointer();
        if (frame)
            wl_callback_destroy(frame);
        if (viewport)
            wp_viewport_destroy(viewport);
        if (fractional)
            wp_fractional_scale_v1_destroy(fractional);
        if (top)
            xdg_toplevel_destroy(top);
        if (xdg)
            xdg_surface_destroy(xdg);
        if (view)
            wl_surface_destroy(view);
        frame = nullptr;
        viewport = nullptr;
        fractional = nullptr;
        top = nullptr;
        xdg = nullptr;
        view = nullptr;
        configured = false;
        keys.repeat = 0;
        app.maximized = false;
        app.editing = -1;
    }
    ~Window() {
        destroyView();
        app.copyInvitation = {};
        if (codeSource)
            wl_data_source_destroy(codeSource);
        if (pasteFd >= 0)
            close(pasteFd);
        for (auto &[offer, _] : offers)
            wl_data_offer_destroy(offer);
        if (device)
            wl_data_device_release(device);
        if (manager)
            wl_data_device_manager_destroy(manager);
        if (cursor)
            wl_surface_destroy(cursor);
        if (theme)
            wl_cursor_theme_destroy(theme);
        if (pointer)
            wl_pointer_release(pointer);
        if (keyboard)
            wl_keyboard_release(keyboard);
        if (seat)
            wl_seat_destroy(seat);
        if (icons)
            xdg_toplevel_icon_manager_v1_destroy(icons);
        if (porter)
            wp_viewporter_destroy(porter);
        if (scales)
            wp_fractional_scale_manager_v1_destroy(scales);
        if (activation)
            xdg_activation_v1_destroy(activation);
        if (shell)
            xdg_wm_base_destroy(shell);
        for (auto &slot : frames)
            slot.reset();
        icon.reset();
        if (shm)
            wl_shm_destroy(shm);
        if (compositor)
            wl_compositor_destroy(compositor);
        if (registry)
            wl_registry_destroy(registry);
        if (display)
            wl_display_disconnect(display);
    }
    void configure(int w, int h, const wl_array &states) {
        bool maximized = false, tiled = false, activeResize = false;
        fullscreen = false;
        auto values = static_cast<const uint32_t *>(states.data);
        for (size_t i = 0; i < states.size / sizeof(uint32_t); ++i) {
            auto state = values[i];
            maximized |= state == XDG_TOPLEVEL_STATE_MAXIMIZED;
            activeResize |= state == XDG_TOPLEVEL_STATE_RESIZING;
            fullscreen |= state == XDG_TOPLEVEL_STATE_FULLSCREEN;
            tiled |= state >= XDG_TOPLEVEL_STATE_TILED_LEFT && state <= XDG_TOPLEVEL_STATE_TILED_BOTTOM;
        }
        // KWin may report the final drag size as it clears the resizing flag.
        if (!maximized && !fullscreen && !tiled && (activeResize || resizing) && w > 0 && h > 0)
            app.rememberSize(w, h);
        resizing = activeResize;
        app.maximized = maximized;
        auto &saved = app.windowState;
        width = w > 0 ? w : saved.width ? saved.width : 1280;
        height = h > 0 ? h : saved.height ? saved.height : 800;
        if (w <= 0 && boundW > 0)
            width = min(width, boundW);
        if (h <= 0 && boundH > 0)
            height = min(height, boundH);
        updateCursor();
    }
    void hide() {
        app.rememberHidden(true);
        destroyView();
    }
    bool needsWindow() const {
        if (view || quit)
            return false;
        auto &tray = app.tray;
        return !app.windowState.hidden || (!tray.installed && (!tray.bus || now() >= tray.registerUntil));
    }
    void activate() {
        auto &token = app.tray.activationToken;
        if (activation && view && !token.empty())
            xdg_activation_v1_activate(activation, token.c_str(), view);
        token.clear();
    }
    void show() {
        if (view) {
            activate();
            return;
        }
        app.rememberHidden(false);
        boundW = boundH = 0;
        resizing = false;
        configure(0, 0, {});
        density = 1;
        view = wl_compositor_create_surface(compositor);
        if (scales && porter) {
            viewport = wp_viewporter_get_viewport(porter, view);
            fractional = wp_fractional_scale_manager_v1_get_fractional_scale(scales, view);
            static const wp_fractional_scale_v1_listener scaleListener{[](void *p, auto *, uint32_t scale) {
                self(p).density = std::clamp(scale / 120.f, 1.f, 4.f);
                self(p).app.repaint();
            }};
            wp_fractional_scale_v1_add_listener(fractional, &scaleListener, this);
        }
        xdg = xdg_wm_base_get_xdg_surface(shell, view);
        static const xdg_surface_listener configure{[](void *p, xdg_surface *s, uint32_t serial) {
            xdg_surface_ack_configure(s, serial);
            self(p).configured = true;
            self(p).app.repaint();
        }};
        xdg_surface_add_listener(xdg, &configure, this);
        top = xdg_surface_get_toplevel(xdg);
        static const xdg_toplevel_listener callbacks{
            [](void *p, auto *, int w, int h, wl_array *states) { self(p).configure(w, h, *states); },
            [](void *p, auto *) { self(p).control(2); },
            [](void *p, auto *, int w, int h) {
                self(p).boundW = w;
                self(p).boundH = h;
            }};
        xdg_toplevel_add_listener(top, &callbacks, this);
        xdg_toplevel_set_title(top, "COSMOS");
        xdg_toplevel_set_app_id(top, desktop::appId);
        xdg_toplevel_set_min_size(top, 940, 600);
        if (icons) {
            icon.allocate(shm, 64, 64);
            auto image = trayIcon(0, 64);
            memcpy(icon.data, cairo_image_surface_get_data(image.get()), 64 * 64 * 4);
            auto mark = xdg_toplevel_icon_manager_v1_create_icon(icons);
            xdg_toplevel_icon_v1_add_buffer(mark, icon.object, 1);
            xdg_toplevel_icon_manager_v1_set_icon(icons, top, mark);
            xdg_toplevel_icon_v1_destroy(mark);
        }
        wl_surface_commit(view);
    }
    void control(int button) {
        if (!top)
            return;
        if (button == 1) {
            if (app.maximized)
                xdg_toplevel_unset_maximized(top);
            else
                xdg_toplevel_set_maximized(top);
        } else if (app.tray.installed)
            hide();
        else if (button == 0)
            xdg_toplevel_set_minimized(top);
        else
            quit = true;
    }
    void draw() {
        if (!view || !configured || !app.dirty)
            return;
        for (auto &slot : frames)
            if (!slot.busy) {
                slot.allocate(shm, int(ceilf(width * density)), int(ceilf(height * density)));
                if (viewport)
                    wp_viewport_set_destination(viewport, width, height);
                paintFrame(app, slot.image.get(), width, height, density);
                wl_surface_attach(view, slot.object, 0, 0);
                wl_surface_damage(view, 0, 0, width, height);
                if (smoke && !frame) {
                    frame = wl_surface_frame(view);
                    static const wl_callback_listener cb{[](void *p, wl_callback *callback, uint32_t) {
                        wl_callback_destroy(callback);
                        self(p).frame = nullptr;
                        self(p).presented = true;
                    }};
                    wl_callback_add_listener(frame, &cb, this);
                }
                slot.busy = true;
                wl_surface_commit(view);
                if (!app.tray.activationToken.empty())
                    activate();
                break;
            }
    }

    void clipboard() {
        if (!manager || !seat)
            return;
        device = wl_data_device_manager_get_data_device(manager, seat);
        app.copyInvitation = [this](const wstring &value) {
            if (!device || !inputSerial)
                return false;
            static const wl_data_source_listener events{
                [](void *, wl_data_source *, const char *) {},
                [](void *p, wl_data_source *, const char *, int32_t fd) {
                    const auto &w = self(p);
                    if (!w.app.invitation.empty() && now() < w.app.expires &&
                        w.copiedCode == utf8(w.app.listener.fingerprint().substr(0,32) + w.app.invitation)) {
                        // Keep a closed clipboard reader from raising SIGPIPE on the UI thread.
                        std::thread([fd, code=w.copiedCode] {
                            sigset_t set;
                            sigemptyset(&set);
                            sigaddset(&set,SIGPIPE);
                            pthread_sigmask(SIG_BLOCK,&set,nullptr);
                            auto written = write(fd,code.data(),code.size());
                            (void)written;
                            close(fd);
                        }).detach();
                    } else
                        close(fd);
                },
                [](void *p, wl_data_source *source) {
                    auto &w = self(p);
                    if (source == w.codeSource) {
                        w.codeSource = nullptr;
                        w.copiedCode.clear();
                    }
                    wl_data_source_destroy(source);
                }};
            auto *source = wl_data_device_manager_create_data_source(manager);
            if (!source)
                return false;
            wl_data_source_add_listener(source,&events,this);
            wl_data_source_offer(source,"text/plain;charset=utf-8");
            wl_data_source_offer(source,"text/plain");
            if (codeSource)
                wl_data_source_destroy(codeSource);
            codeSource = source;
            copiedCode = utf8(value);
            wl_data_device_set_selection(device,source,inputSerial);
            return true;
        };
        static const wl_data_device_listener data{
            [](void *p, auto *, wl_data_offer *offer) {
                self(p).offers[offer] = {};
                static const wl_data_offer_listener formats{
                    [](void *p, wl_data_offer *offer, const char *name) {
                        self(p).offers[offer].add(name);
                    }};
                wl_data_offer_add_listener(offer, &formats, p);
            },
            [](void *p, auto *, uint32_t, wl_surface *, wl_fixed_t, wl_fixed_t, wl_data_offer *offer) {
                if (offer) {
                    self(p).offers.erase(offer);
                    wl_data_offer_destroy(offer);
                }
            },
            [](void *, auto *) {},
            [](void *, auto *, uint32_t, wl_fixed_t, wl_fixed_t) {},
            [](void *, auto *) {},
            [](void *p, auto *, wl_data_offer *offer) {
                auto &s = self(p);
                if (s.selection) {
                    s.offers.erase(s.selection);
                    wl_data_offer_destroy(s.selection);
                }
                s.selection = offer;
            }};
        wl_data_device_add_listener(device, &data, this);
    }
    void paste() {
        if (app.editing < 0 || !selection || pasteFd >= 0)
            return;
        const auto &f = offers[selection];
        int pipe[2];
        if (f.mime.empty() || pipe2(pipe, O_CLOEXEC))
            return;
        if (fcntl(pipe[0], F_SETFL, O_NONBLOCK) < 0) {
            close(pipe[0]);
            close(pipe[1]);
            return;
        }
        pasteFd = pipe[0];
        pasteTarget = app.editing;
        pasted.clear();
        wl_data_offer_receive(selection, f.mime.c_str(), pipe[1]);
        close(pipe[1]);
    }
    void receive() {
        if (pasteFd < 0)
            return;
        char buf[4096];
        auto n = read(pasteFd, buf, sizeof buf);
        if (n < 0 && (errno == EINTR || errno == EAGAIN))
            return;
        if (n > 0 && pasted.size() + size_t(n) <= 8192) {
            pasted.append(buf, n);
            return;
        }
        if (!n && app.editing == pasteTarget && app.editing >= 0)
            app.key(0, false, false, wide(pasted));
        pasted.clear();
        close(pasteFd);
        pasteFd = -1;
    }
    struct Grip {
        uint32_t edge = XDG_TOPLEVEL_RESIZE_EDGE_NONE;
        const char *name = "left_ptr", *alternate = "default";
    };
    Grip resizeGrip() const {
        // Pointer positions and toplevel sizes are both in logical surface units.
        // Keep grips independent of the content zoom and fractional buffer scale.
        constexpr int border = 8, corner = 18;
        float x = pointerX, y = pointerY;
        if (app.maximized || fullscreen || x < 0 || y < 0 || x >= width || y >= height ||
            (x >= border && y >= border && x < width - border && y < height - border))
            return {};
        if (y < corner) {
            if (x < corner)
                return {XDG_TOPLEVEL_RESIZE_EDGE_TOP_LEFT, "nw-resize", "top_left_corner"};
            if (x >= width - corner)
                return {XDG_TOPLEVEL_RESIZE_EDGE_TOP_RIGHT, "ne-resize", "top_right_corner"};
            return {XDG_TOPLEVEL_RESIZE_EDGE_TOP, "n-resize", "top_side"};
        }
        if (y >= height - corner) {
            if (x < corner)
                return {XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM_LEFT, "sw-resize", "bottom_left_corner"};
            if (x >= width - corner)
                return {XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM_RIGHT, "se-resize", "bottom_right_corner"};
            return {XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM, "s-resize", "bottom_side"};
        }
        if (x < border)
            return {XDG_TOPLEVEL_RESIZE_EDGE_LEFT, "w-resize", "left_side"};
        return {XDG_TOPLEVEL_RESIZE_EDGE_RIGHT, "e-resize", "right_side"};
    }
    void updateCursor() {
        if (!enterSerial || !pointer || !cursor || !theme)
            return;
        auto grip = resizeGrip();
        if (cursorEdge == grip.edge)
            return;
        for (auto name : {grip.name, grip.alternate, "left_ptr"}) {
            auto shape = wl_cursor_theme_get_cursor(theme, name);
            if (!shape || !shape->image_count)
                continue;
            auto image = shape->images[0];
            auto buffer = wl_cursor_image_get_buffer(image);
            if (!buffer)
                continue;
            // set_cursor needs the most recent enter serial, resize needs the button serial.
            wl_pointer_set_cursor(pointer, *enterSerial, cursor, image->hotspot_x, image->hotspot_y);
            wl_surface_attach(cursor, buffer, 0, 0);
            wl_surface_damage(cursor, 0, 0, image->width, image->height);
            wl_surface_commit(cursor);
            cursorEdge = grip.edge;
            return;
        }
    }
    void leavePointer() {
        enterSerial.reset();
        cursorEdge.reset();
        pointerX = pointerY = -1;
        app.px = app.py = -10;
        app.pressed = -1;
        app.repaint();
    }
    void button(uint32_t serial, uint32_t state) {
        inputSerial = serial;
        float x = app.px, y = app.py;
        if (state == WL_POINTER_BUTTON_STATE_PRESSED) {
            app.keyboard = false;
            app.focus = app.pressed = -1;
            if (auto edge = resizeGrip().edge) {
                xdg_toplevel_resize(top, seat, serial, edge);
                return;
            }
            if (y < 36 && x < app.W - 138 && app.overlay == Closed) {
                xdg_toplevel_move(top, seat, serial);
                return;
            }
            app.pressed = app.locate(x, y);
            if (app.pressed < 0 || app.hits[app.pressed].edit != app.editing)
                app.editing = -1;
        } else {
            int n = app.locate(x, y);
            bool open = app.menu;
            if (n >= 0 && n == app.pressed)
                app.invoke(n);
            if (open)
                app.menu = false;
            app.pressed = -1;
        }
        app.repaint();
    }
    void motion(wl_fixed_t x, wl_fixed_t y) {
        pointerX = float(wl_fixed_to_double(x));
        pointerY = float(wl_fixed_to_double(y));
        app.px = pointerX / app.zoom;
        app.py = pointerY / app.zoom;
        updateCursor();
        app.repaint();
    }
    void devices(uint32_t caps) {
        if ((caps & WL_SEAT_CAPABILITY_POINTER) && !pointer) {
            pointer = wl_seat_get_pointer(seat);
            static const wl_pointer_listener mouse{
                [](void *p, wl_pointer *, uint32_t serial, wl_surface *, wl_fixed_t x, wl_fixed_t y) {
                    auto &s = self(p);
                    s.enterSerial = serial;
                    s.cursorEdge.reset();
                    s.motion(x, y);
                },
                [](void *p, auto *, uint32_t, wl_surface *) { self(p).leavePointer(); },
                [](void *p, auto *, uint32_t, wl_fixed_t x, wl_fixed_t y) { self(p).motion(x, y); },
                [](void *p, auto *, uint32_t serial, uint32_t, uint32_t button, uint32_t state) {
                    if (self(p).top && self(p).enterSerial && button == BTN_LEFT)
                        self(p).button(serial, state);
                },
                [](void *p, auto *, uint32_t, uint32_t axis, wl_fixed_t delta) {
                    if (axis || !delta)
                        return;
                    auto &a = self(p).app;
                    if (a.detailScrolling())
                        a.detailScroll += delta > 0 ? 2 : -2;
                    if (a.overlay == Closed)
                        a.scroll += delta > 0 ? 2 : -2;
                    a.repaint();
                }};
            wl_pointer_add_listener(pointer, &mouse, this);
        } else if (!(caps & WL_SEAT_CAPABILITY_POINTER) && pointer) {
            leavePointer();
            wl_pointer_release(pointer);
            pointer = nullptr;
        }
        if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) && !keyboard) {
            keyboard = wl_seat_get_keyboard(seat);
            static const wl_keyboard_listener input{
                [](void *p, auto *, uint32_t format, int fd, uint32_t size) {
                    self(p).keys.load(format, fd, size);
                },
                [](void *, auto *, uint32_t, wl_surface *, wl_array *) {},
                [](void *p, auto *, uint32_t, wl_surface *) { self(p).keys.repeat = 0; },
                [](void *p, auto *, uint32_t serial, uint32_t, uint32_t key, uint32_t state) {
                    self(p).inputSerial = serial;
                    auto &k = self(p).keys;
                    auto code = key + 8;
                    if (!state) {
                        if (k.repeat == code)
                            k.repeat = 0;
                        return;
                    }
                    if (!k.state)
                        return;
                    auto symbol = xkb_state_key_get_one_sym(k.state, code);
                    if (k.ctrl() && symbol == XKB_KEY_v) {
                        self(p).paste();
                        return;
                    }
                    k.press(code);
                    bool repeatable = !k.ctrl() || symbol == XKB_KEY_Left || symbol == XKB_KEY_Right;
                    k.repeat = repeatable && k.map && k.interval && xkb_keymap_key_repeats(k.map, code)
                                   ? code
                                   : 0;
                    k.next = now() + k.delay;
                },
                [](void *p, auto *, uint32_t, uint32_t down, uint32_t latched, uint32_t locked,
                   uint32_t group) {
                    if (auto s = self(p).keys.state)
                        xkb_state_update_mask(s, down, latched, locked, 0, 0, group);
                },
                [](void *p, auto *, int rate, int delay) {
                    self(p).keys.interval = rate > 0 ? max(10, 1000 / rate) : 0;
                    self(p).keys.delay = max(0, delay);
                }};
            wl_keyboard_add_listener(keyboard, &input, this);
        } else if (!(caps & WL_SEAT_CAPABILITY_KEYBOARD) && keyboard) {
            wl_keyboard_release(keyboard);
            keyboard = nullptr;
            keys.repeat = 0;
        }
    }
    static void global(void *p, wl_registry *r, uint32_t id, const char *name, uint32_t v) {
        auto &s = self(p);
        auto bind = [&](auto &obj, const wl_interface &iface, uint32_t version = 1) {
            if (!obj && !strcmp(name, iface.name) && v >= version)
                obj = static_cast<std::remove_reference_t<decltype(obj)>>(
                    wl_registry_bind(r, id, &iface, version));
        };
        bind(s.compositor, wl_compositor_interface, 4);
        bind(s.shm, wl_shm_interface);
        bind(s.shell, xdg_wm_base_interface, min(v, 4u));
        bind(s.seat, wl_seat_interface, 4);
        bind(s.manager, wl_data_device_manager_interface, 2);
        bind(s.scales, wp_fractional_scale_manager_v1_interface);
        bind(s.porter, wp_viewporter_interface);
        bind(s.icons, xdg_toplevel_icon_manager_v1_interface);
        bind(s.activation, xdg_activation_v1_interface);
    }

    int run(bool probe, bool gnomeSmoke) {
        smoke = probe || gnomeSmoke;
        display = wl_display_connect(nullptr);
        if (!display)
            throw std::runtime_error("Open COSMOS from a Wayland session.");
        registry = wl_display_get_registry(display);
        static const wl_registry_listener protocols{global, [](void *, auto *, uint32_t) {}};
        wl_registry_add_listener(registry, &protocols, this);
        if (wl_display_roundtrip(display) < 0 || !shell || !shm || !compositor)
            throw std::runtime_error("Wayland requires xdg-shell and shared-memory surfaces.");
        static const xdg_wm_base_listener pings{
            [](void *, xdg_wm_base *base, uint32_t serial) { xdg_wm_base_pong(base, serial); }};
        xdg_wm_base_add_listener(shell, &pings, this);
        if (icons) {
            static const xdg_toplevel_icon_manager_v1_listener sizes{[](void *, auto *, int32_t) {},
                                                                     [](void *, auto *) {}};
            xdg_toplevel_icon_manager_v1_add_listener(icons, &sizes, this);
        }
        if (seat) {
            static const wl_seat_listener cap{
                [](void *p, auto *, uint32_t flags) { self(p).devices(flags); },
                [](void *, auto *, const char *) {}};
            wl_seat_add_listener(seat, &cap, this);
            cursor = wl_compositor_create_surface(compositor);
            theme = wl_cursor_theme_load(nullptr, 24, shm);
            clipboard();
        }
        app.windowAction = [this](int i) { control(i); };
        app.tray.toggle = [this] {
            if (view && app.tray.installed)
                hide();
            else
                show();
        };
        app.tray.action = [this](int id) {
            switch (id) {
            case 1:
                show();
                break;
            case 2:
                if (!app.verifying && app.fleet().canRefresh())
                    app.refresh();
                break;
            case 3:
                app.toggleAlerts();
                break;
            case 4:
                app.tray.test();
                break;
            case 5:
                quit = true;
                break;
            }
        };
        if (gnomeSmoke)
            app.windowState.hidden = true;
        if (!smoke) {
            auto token = getenv("XDG_ACTIVATION_TOKEN");
            std::string startup = token ? token : "";
            unsetenv("XDG_ACTIVATION_TOKEN");
            if (!app.tray.connect(startup))
                return 0;
            if (!app.openProfile(profile::directory()) && app.storage.inUse)
                throw std::runtime_error("The local COSMOS profile is already open.");
            app.tray.sync(app.traySummary(), true);
            app.tray.syncMenu(app.fleet().canRefresh(), true);
        }
        if (needsWindow())
            show();
        auto deadline = now() + 10000;
        bool reopened = false;
        Tick nextCheck = 0;
        while (!quit) {
            if (wl_display_dispatch_pending(display) < 0)
                return 2;
            if (gnomeSmoke && presented) {
                if (!view || app.tray.installed || app.windowState.hidden)
                    return 3;
                if (reopened) {
                    control(0);
                    if (wl_display_roundtrip(display) < 0 || quit || !view || app.windowState.hidden)
                        return 3;
                    control(2);
                    if (!quit)
                        return 3;
                    break;
                }
                app.go(Preferences);
                app.setOverlay(TrayOptions);
                app.repaint();
                presented = false;
                reopened = true;
            } else if (smoke && presented) {
                if (reopened)
                    break;
                // Exercise both directions on a real compositor without a desktop tray.
                app.tray.installed = true;
                app.tray.toggle();
                if (view)
                    return 3;
                app.tray.toggle();
                reopened = true;
                presented = false;
            }
            if (smoke && now() > deadline)
                break;
            if (!smoke) {
                app.tray.syncMenu(!app.verifying && app.fleet().canRefresh());
                bool installed = app.tray.installed;
                if (app.tray.process()) {
                    app.trayImages = {};
                    app.repaint();
                }
                if (installed != app.tray.installed)
                    app.repaint();
                if (needsWindow())
                    show();
                if (now() >= nextCheck) {
                    app.update();
                    nextCheck = now() + 100;
                }
            }
            keys.tick();
            receive();
            draw();
            int flushed = wl_display_flush(display);
            if (flushed < 0 && errno != EAGAIN)
                return 2;
            pollfd fds[] = {{wl_display_get_fd(display), short(POLLIN | (flushed < 0 ? POLLOUT : 0)), 0},
                            {app.tray.bus ? sd_bus_get_fd(app.tray.bus) : -1,
                             short(app.tray.bus ? sd_bus_get_events(app.tray.bus) : 0), 0},
                            {pasteFd, POLLIN, 0}};
            if (poll(fds, 3, keys.repeat ? 12 : 100) < 0 && errno != EINTR)
                return 2;
            if (fds[0].revents & (POLLERR | POLLHUP))
                return 2;
            if ((fds[0].revents & POLLIN) && wl_display_dispatch(display) < 0)
                return 2;
        }
        if (smoke && (!reopened || !presented))
            return 3;
        if (gnomeSmoke)
            puts("GNOME Wayland frame delivery, tray fallback and window controls passed.");
        else if (smoke)
            puts("Wayland frame delivery, hide to tray and restored frame passed.");
        return 0;
    }
};

#ifndef COSMOS_TEST
int main(int argc, char **argv) {
    std::setlocale(LC_CTYPE, "C.UTF-8");
    try {
        App app;
        app.init();
        std::string argument = argc == 2 ? argv[1] : "";
        if (argument == "--install-desktop" || argument == "--remove-desktop") {
            if (auto error = desktop::configure(argument == "--remove-desktop")) {
                fprintf(stderr, "COSMOS: %s\n", error);
                return 1;
            }
            return 0;
        }
        if (argc > 2 ||
            (argc == 2 && argument != "--preview" && argument != "--smoke" &&
             argument != "--smoke-gnome" && argument != "--version"))
            return 1;
        if (argument == "--version") {
            puts("COSMOS " COSMOS_VERSION);
            return 0;
        }
        if (argument == "--preview") {
            previews(app);
            return 0;
        }
        Window window(app);
        return window.run(argument == "--smoke", argument == "--smoke-gnome");
    } catch (const std::exception &e) {
        fprintf(stderr, "COSMOS: %s\n", e.what());
        return 1;
    }
}
#endif
