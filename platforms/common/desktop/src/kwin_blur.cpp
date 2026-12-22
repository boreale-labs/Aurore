// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/platforms/desktop/kwin_blur.hpp>

#ifdef AURORE_KWIN_BLUR

#include <aurore/core/logger.hpp>

#include <dlfcn.h>

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace aurore
{

namespace kwin_blur
{
    template <typename Function>
    bool find(void* library, const char* name, Function& function)
    {
        function = reinterpret_cast<Function>(dlsym(library, name));
        return function != nullptr;
    }

    // What is used of Xlib, without its headers (their macros, and nothing to install)
    struct X11
    {
        unsigned long (*rootWindow)(void*)                                                                             = nullptr;
        unsigned long (*internAtom)(void*, const char*, int)                                                           = nullptr;
        unsigned long* (*listProperties)(void*, unsigned long, int*)                                                   = nullptr;
        int (*changeProperty)(void*, unsigned long, unsigned long, unsigned long, int, int, const unsigned char*, int) = nullptr;
        int (*deleteProperty)(void*, unsigned long, unsigned long)                                                     = nullptr;
        int (*freeData)(void*)                                                                                         = nullptr;
        int (*flush)(void*)                                                                                            = nullptr;
        bool usable                                                                                                    = false;

        X11()
        {
            void* library = dlopen("libX11.so.6", RTLD_LAZY | RTLD_LOCAL);
            usable        = library && find(library, "XDefaultRootWindow", rootWindow) && find(library, "XInternAtom", internAtom)
                && find(library, "XListProperties", listProperties) && find(library, "XChangeProperty", changeProperty)
                && find(library, "XDeleteProperty", deleteProperty) && find(library, "XFree", freeData)
                && find(library, "XFlush", flush);
        }
    };

    bool setX11(void* display, unsigned long window, bool wanted)
    {
        static const X11 x11;
        if (!x11.usable)
            return false;
        constexpr unsigned long CARDINAL = 6; // XA_CARDINAL
        // An atom nobody made yet: no KWin here
        const unsigned long blurRegion = x11.internAtom(display, "_KDE_NET_WM_BLUR_BEHIND_REGION", true);
        if (!blurRegion)
            return false;
        if (!wanted)
        {
            x11.deleteProperty(display, window, blurRegion);
            x11.flush(display);
            return true;
        }
        // KWin keeps a property of that name on the root window while its effect runs
        int count                 = 0;
        unsigned long* properties = x11.listProperties(display, x11.rootWindow(display), &count);
        const bool announced      = properties && std::find(properties, properties + count, blurRegion) != properties + count;
        if (properties)
            x11.freeData(properties);
        if (!announced)
            return false;
        // No rectangle: the whole window, whatever its size becomes
        x11.changeProperty(display, window, blurRegion, CARDINAL, 32, 0, nullptr, 0);
        x11.flush(display);
        return true;
    }

    // What is used of libwayland-client, without its headers: these two
    // structures are its stable ABI
    struct Interface;
    struct Message
    {
        const char* name;
        const char* signature;
        const Interface** types;
    };
    struct Interface
    {
        const char* name;
        int version;
        int methodCount;
        const Message* methods;
        int eventCount;
        const Message* events;
    };

    struct Client
    {
        void* (*createQueue)(void*)                       = nullptr;
        void (*destroyQueue)(void*)                       = nullptr;
        int (*roundtrip)(void*, void*)                    = nullptr;
        void* (*createWrapper)(void*)                     = nullptr;
        void (*destroyWrapper)(void*)                     = nullptr;
        void (*setQueue)(void*, void*)                    = nullptr;
        int (*addListener)(void*, void (**)(void), void*) = nullptr;
        uint32_t (*getVersion)(void*)                     = nullptr;
        void (*destroy)(void*)                            = nullptr;
        // The calls themselves (libwayland 1.20 and later)
        void* (*marshal)(void*, uint32_t, const Interface*, uint32_t, uint32_t, ...) = nullptr;
        const Interface* registry                                                    = nullptr;
        const Interface* compositor                                                  = nullptr;
        const Interface* region                                                      = nullptr;
        const Interface* surface                                                     = nullptr;
        bool usable                                                                  = false;

        Client()
        {
            void* library = dlopen("libwayland-client.so.0", RTLD_LAZY | RTLD_LOCAL);
            usable        = library && find(library, "wl_display_create_queue", createQueue) && find(library, "wl_event_queue_destroy", destroyQueue)
                && find(library, "wl_display_roundtrip_queue", roundtrip) && find(library, "wl_proxy_create_wrapper", createWrapper)
                && find(library, "wl_proxy_wrapper_destroy", destroyWrapper) && find(library, "wl_proxy_set_queue", setQueue)
                && find(library, "wl_proxy_add_listener", addListener) && find(library, "wl_proxy_get_version", getVersion)
                && find(library, "wl_proxy_destroy", destroy) && find(library, "wl_proxy_marshal_flags", marshal)
                && find(library, "wl_registry_interface", registry) && find(library, "wl_compositor_interface", compositor)
                && find(library, "wl_region_interface", region) && find(library, "wl_surface_interface", surface);
        }
    };

    const Client& client()
    {
        static const Client client;
        return client;
    }

    constexpr uint32_t DESTROY = 1; // WL_MARSHAL_FLAG_DESTROY

    // The two protocols, as wayland-scanner writes them from their XML
    // (wayland-protocols, plasma-wayland-protocols)
    struct Protocols
    {
        const Interface* effectSurfaceTypes[1];
        Message effectSurfaceMethods[2];
        Interface effectSurface;
        const Interface* effectManagerTypes[2];
        Message effectManagerMethods[2];
        Message effectManagerEvents[1];
        Interface effectManager;

        const Interface* blurTypes[1];
        Message blurMethods[3];
        Interface blur;
        const Interface* blurManagerTypes[2];
        Message blurManagerMethods[2];
        Interface blurManager;

        explicit Protocols(const Client& wl)
            : effectSurfaceTypes { wl.region }
            , effectSurfaceMethods { { "destroy", "", nullptr }, { "set_blur_region", "?o", effectSurfaceTypes } }
            , effectSurface { "ext_background_effect_surface_v1", 1, 2, effectSurfaceMethods, 0, nullptr }
            , effectManagerTypes { &effectSurface, wl.surface }
            , effectManagerMethods { { "destroy", "", nullptr }, { "get_background_effect", "no", effectManagerTypes } }
            , effectManagerEvents { { "capabilities", "u", noTypes } }
            , effectManager { "ext_background_effect_manager_v1", 1, 2, effectManagerMethods, 1, effectManagerEvents }
            , blurTypes { wl.region }
            , blurMethods { { "commit", "", nullptr }, { "set_region", "?o", blurTypes }, { "release", "", nullptr } }
            , blur { "org_kde_kwin_blur", 1, 3, blurMethods, 0, nullptr }
            , blurManagerTypes { &blur, wl.surface }
            , blurManagerMethods { { "create", "no", blurManagerTypes }, { "unset", "o", blurManagerTypes + 1 } }
            , blurManager { "org_kde_kwin_blur_manager", 1, 2, blurManagerMethods, 0, nullptr }
        {
        }
        Protocols(const Protocols&) = delete;

        static inline const Interface* noTypes[1] = { nullptr };
    };

    const Protocols& protocols()
    {
        static const Protocols protocols(client());
        return protocols;
    }
}

/// Its own queue on the window library's connection: its events are never
/// handed to the library, nor the library's to it.
struct KwinBlur::Wayland
{
    using Client = kwin_blur::Client;

    const Client& wl;
    void* display;
    void* queue         = nullptr;
    void* registry      = nullptr;
    void* compositor    = nullptr;
    void* effectManager = nullptr; // ext_background_effect_manager_v1
    void* blurManager   = nullptr; // org_kde_kwin_blur_manager
    uint32_t effects    = 0; // the first one's capabilities
    void* effect        = nullptr; // the window's, of the manager in use

    Wayland(const Client& client, void* display)
        : wl(client)
        , display(display)
    {
        queue         = wl.createQueue(display);
        void* wrapper = queue ? wl.createWrapper(display) : nullptr;
        if (!wrapper)
            return;
        wl.setQueue(wrapper, queue);
        registry = wl.marshal(wrapper, 1, wl.registry, wl.getVersion(wrapper), 0, nullptr); // wl_display.get_registry
        wl.destroyWrapper(wrapper);
        if (!registry)
            return;
        static void (*listener[])(void) = { reinterpret_cast<void (*)(void)>(&Wayland::onGlobal), reinterpret_cast<void (*)(void)>(&Wayland::onGlobalRemoved) };
        wl.addListener(registry, listener, this);
        wl.roundtrip(display, queue); // the globals
    }

    ~Wayland()
    {
        dropEffect();
        if (effectManager)
            wl.marshal(effectManager, 0, nullptr, wl.getVersion(effectManager), kwin_blur::DESTROY); // destroy
        for (void* proxy : { blurManager, compositor, registry })
            if (proxy)
                wl.destroy(proxy);
        if (queue)
            wl.destroyQueue(queue);
    }

    void* bind(uint32_t name, const kwin_blur::Interface* interface)
    {
        const uint32_t version = 1;
        return wl.marshal(registry, 0, interface, version, 0, name, interface->name, version, nullptr); // wl_registry.bind
    }

    static void onGlobal(void* data, void*, uint32_t name, const char* interface, uint32_t)
    {
        auto* self        = static_cast<Wayland*>(data);
        const auto& known = kwin_blur::protocols();
        if (!self->compositor && !std::strcmp(interface, self->wl.compositor->name))
            self->compositor = self->bind(name, self->wl.compositor);
        else if (!self->blurManager && !std::strcmp(interface, known.blurManager.name))
            self->blurManager = self->bind(name, &known.blurManager);
        else if (!self->effectManager && !std::strcmp(interface, known.effectManager.name))
        {
            self->effectManager             = self->bind(name, &known.effectManager);
            static void (*listener[])(void) = { reinterpret_cast<void (*)(void)>(&Wayland::onCapabilities) };
            if (self->effectManager)
                self->wl.addListener(self->effectManager, listener, self);
        }
    }

    static void onGlobalRemoved(void*, void*, uint32_t) { }

    static void onCapabilities(void* data, void*, uint32_t flags) { static_cast<Wayland*>(data)->effects = flags; }

    void dropEffect()
    {
        if (!effect)
            return;
        // destroy of the one, release of the other
        wl.marshal(effect, effectManager ? 0 : 2, nullptr, wl.getVersion(effect), kwin_blur::DESTROY);
        effect = nullptr;
    }

    bool set(void* surface, bool wanted)
    {
        if (!registry || !compositor || (!effectManager && !blurManager))
            return false;
        wl.roundtrip(display, queue); // what the compositor can do now
        if (!wanted)
        {
            dropEffect();
            if (!effectManager)
                wl.marshal(blurManager, 1, nullptr, wl.getVersion(blurManager), 0, surface); // unset
            return true;
        }
        if (effectManager && !(effects & 1)) // blur
            return false;
        if (effect)
            return true;

        const auto& known = kwin_blur::protocols();
        if (!effectManager)
        {
            effect = wl.marshal(blurManager, 0, &known.blur, wl.getVersion(blurManager), 0, nullptr, surface); // create
            if (!effect)
                return false;
            // No region set: the whole surface
            wl.marshal(effect, 0, nullptr, wl.getVersion(effect), 0); // commit
            return true;
        }
        effect = wl.marshal(effectManager, 1, &known.effectSurface, wl.getVersion(effectManager), 0, nullptr, surface); // get_background_effect
        if (!effect)
            return false;
        // Larger than any window: the compositor cuts it to the surface
        void* region = wl.marshal(compositor, 1, wl.region, wl.getVersion(compositor), 0, nullptr); // create_region
        if (!region)
        {
            dropEffect();
            return false;
        }
        wl.marshal(region, 1, nullptr, wl.getVersion(region), 0, 0, 0, INT32_MAX, INT32_MAX); // add
        wl.marshal(effect, 1, nullptr, wl.getVersion(effect), 0, region); // set_blur_region
        wl.marshal(region, 0, nullptr, wl.getVersion(region), kwin_blur::DESTROY); // destroy
        return true;
    }
};

KwinBlur::KwinBlur()  = default;
KwinBlur::~KwinBlur() = default;

bool KwinBlur::set(const LinuxWindow& window, bool wanted)
{
    if (window.waylandDisplay && window.waylandSurface)
    {
        const kwin_blur::Client& client = kwin_blur::client();
        if (!client.usable)
        {
            Logger::debug("Window material: libwayland-client is missing or older than 1.20");
            return false;
        }
        if (!this->wayland)
        {
            this->wayland = std::make_unique<Wayland>(client, window.waylandDisplay);
            Logger::debug("Window material: Wayland, {}",
                this->wayland->effectManager     ? "ext-background-effect-v1"
                    : this->wayland->blurManager ? "org_kde_kwin_blur"
                                                 : "no protocol for a blur");
        }
        return this->wayland->set(window.waylandSurface, wanted);
    }
    return window.x11Display && window.x11Window && kwin_blur::setX11(window.x11Display, window.x11Window, wanted);
}

} // namespace aurore

#endif
