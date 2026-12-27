#pragma once
#include <atomic>
#include <cstdint>

// The renderer's own settings. The title has no options screen here, so these are the
// defaults a fresh install would use; they are read every frame by d3d/vulkan_linux.cpp.
namespace game {

struct Options {
    bool bloom = true;        // the glow added over bright parts of the frame
    bool fog = true;
    uint32_t msaa = 0;        // samples a pixel of the scene, 0 off
    bool smaa = false;        // over the finished frame
    bool hdr_output = false;  // HDR10 on a display that offers it
    bool fps_counter = true;     // the frame rate in the top left corner (Android)
    bool frame_skip = true;      // frames left undrawn while the drawing is behind, the game at its speed (Android)
    bool fast_effects = true;    // keep off-screen blur/effect targets at 1x native Xbox resolution (Android)
    uint32_t aspect = 1;         // the frame's shape on the screen: 0 the TV's, else widescreen: the camera sees as
                                 // wide as the screen and the 2D layer keeps its 16:9 shape in the middle (Android);
                                 // a file from before keeps 1 to 4, its other shapes, which all read as widescreen
    uint32_t controls_opacity = 100;  // the on-screen controls' opacity, 20 to 100% (Android)
    uint32_t camera_sensitivity = 300;  // the on-screen right stick, 50 to 300%: at 100 a full push is a tenth of the
                                        // screen's short side from where the finger went down (Android)
    uint32_t camera_mode = 0;  // camera control: 0 screen gesture/swipe (default); 1 floating stick;
                               // 2 fixed stick placed in the layout editor (Android)
    bool cheats[9] = {};              // the CHEATS tab's switches, in common/cheats.cpp's order (Android)
};

inline Options& Opt() {
    static Options options;
    return options;
}

inline std::atomic<bool> g_hdr_display{false};  // the window's display has HDR on, from the renderer

// ultrawide: the screen's width over 16:9's at the same height, 1 when off; the renderer sets it each frame and the
// camera hook (game/hooks.cpp) widens the projection by it
inline std::atomic<float> g_wide{1.0f};

// free-camera orbit deltas accumulated from touch screen swipes (native/touch.cpp) and consumed per frame by the
// battle camera hook (game/hooks.cpp), since Samurai Warriors 1 has no native right-stick battle camera rotation
inline std::atomic<float> g_cam_dx{0.0f};
inline std::atomic<float> g_cam_dy{0.0f};

inline void AddCameraDelta(float dx, float dy) {
    auto add = [](std::atomic<float>& dst, float v) {
        if (v == 0.0f) return;
        float cur = dst.load(std::memory_order_relaxed);
        while (!dst.compare_exchange_weak(cur, cur + v, std::memory_order_relaxed)) {}
    };
    add(g_cam_dx, dx);
    add(g_cam_dy, dy);
}

inline void ConsumeCameraDelta(float& dx, float& dy) {
    dx = g_cam_dx.exchange(0.0f, std::memory_order_relaxed);
    dy = g_cam_dy.exchange(0.0f, std::memory_order_relaxed);
}

}  // namespace game
