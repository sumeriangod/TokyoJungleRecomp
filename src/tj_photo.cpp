/* Photo mode, and the camera for a window that is not 16:9.
 * After tj_photo.cpp and tj_camera.cpp of kannibalk1w1's port (MIT, Copyright (c) 2026 kannibalk1w1; its terms are
 * the ones in LICENSE).
 *
 * Photo mode: the game still has its developers' free camera. State 14 of the play object
 * (0xA6ED20) draws the scene but does not run the simulation. Its own steering moves the players
 * along and starts animation tests, so post_lift.py replaces that function (func_000CF218) by
 * tj_photo_frame. The camera is at *0xBCBA44: +0x00 kind (1 = looks at a point), +0x10 position,
 * +0x20 the point. Play has its own at 0x3CC480, laid out the same: a photo starts there.
 *
 * All addresses here are .data/.bss, which both releases have in the same place (tj_region.h). */
#include "recomp_bridge.h"

#include <atomic>
#include <filesystem>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <thread>
#include <time.h>
#include <vector>
#define INITGUID
#include <windows.h>
#include <wincodec.h>
#include <shlobj.h>
#include <knownfolders.h>

/* ps3recomp: libs/input/cellPad.c and libs/video/rsx_d3d12_backend.c */
extern "C" void     cellPad_take(int on);
extern "C" uint32_t cellPad_taken(uint8_t axes[4]);
extern "C" void     cellPad_overlay_toggle(void);
extern "C" int      cellPad_overlay_register_option(const char* label, const char* help,
                        const char* const* values, int count, int (*get)(void), int (*set)(int));
extern "C" float    tj_wide_shape(void);
extern "C" void     tj_wide_hold(int on);
extern "C" void     tj_wide_hide_ui(int on);
extern "C" void     tj_photo_request(void (*done)(const void* rgba, unsigned pitch, unsigned w, unsigned h, float shape));
extern "C" void     tj_osd_note(const char* text);

namespace {
enum : uint32_t { WORLD = 0xA6ED20, CAMERA = 0xBCBA44, PLAYER = 0x3D0920, PLAY_CAMERA = 0x3CC480, SCREEN = 0xBB2164 };
enum { FREE = 14, PAUSE_SCREEN = 3, L2 = 1 << 8, R2 = 1 << 9, L1 = 1 << 10, R1 = 1 << 11, TRIANGLE = 1 << 12, CIRCLE = 1 << 13, SQUARE = 1 << 15 };
std::atomic<bool> s_want, s_on;
std::atomic<uint32_t> s_mode;
std::atomic<float> s_zoom{ 1 };
float s_place[3], s_yaw, s_pitch;
uint32_t s_before[16], s_held;

float get(uint32_t ea) { const uint32_t v = vm_read32(ea); float f; memcpy(&f, &v, 4); return f; }
void put(uint32_t ea, float f) { uint32_t v; memcpy(&v, &f, 4); vm_write32(ea, v); }
float axis(uint8_t v) { const float a = ((float)v - 128) / 127; return fabsf(a) < 0.12f ? 0 : a * fabsf(a); }

/* Writes RGB rows as a PNG, stretched to out_w x out_h. */
bool write_png(const std::filesystem::path& file, std::vector<BYTE>& bgr, UINT w, UINT h, UINT out_w, UINT out_h)
{
    IWICImagingFactory* wic = nullptr; IWICBitmap* picture = nullptr; IWICBitmapScaler* scaled = nullptr;
    IWICStream* out = nullptr; IWICBitmapEncoder* png = nullptr; IWICBitmapFrameEncode* frame = nullptr;
    WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
    const bool ok =
        SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (void**)&wic)) &&
        SUCCEEDED(wic->CreateBitmapFromMemory(w, h, format, w * 3, (UINT)bgr.size(), bgr.data(), &picture)) &&
        SUCCEEDED(wic->CreateBitmapScaler(&scaled)) &&
        SUCCEEDED(scaled->Initialize(picture, out_w, out_h, WICBitmapInterpolationModeCubic)) &&
        SUCCEEDED(wic->CreateStream(&out)) && SUCCEEDED(out->InitializeFromFilename(file.wstring().c_str(), GENERIC_WRITE)) &&
        SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &png)) &&
        SUCCEEDED(png->Initialize(out, WICBitmapEncoderNoCache)) && SUCCEEDED(png->CreateNewFrame(&frame, nullptr)) &&
        SUCCEEDED(frame->Initialize(nullptr)) && SUCCEEDED(frame->SetSize(out_w, out_h)) &&
        SUCCEEDED(frame->SetPixelFormat(&format)) && SUCCEEDED(frame->WriteSource(scaled, nullptr)) &&
        SUCCEEDED(frame->Commit()) && SUCCEEDED(png->Commit());
    IUnknown* const all[] = { frame, png, out, scaled, picture, wic };
    for (IUnknown* x : all) if (x) x->Release();
    return ok;
}

/* "Tokyo Jungle" in the player's Pictures folder (wherever Windows keeps it), by date. */
bool save_photo(std::vector<BYTE>& bgr, UINT w, UINT h, float shape)
{
    namespace fs = std::filesystem;
    PWSTR pictures = nullptr;
    const bool found = SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Pictures, KF_FLAG_CREATE, nullptr, &pictures));
    const fs::path dir = found ? fs::path(pictures) / "Tokyo Jungle" : fs::path();
    CoTaskMemFree(pictures);
    if (!found) return false;
    std::error_code e;
    fs::create_directories(dir, e);
    char stamp[32]; const time_t t = time(nullptr); struct tm d;
    if (localtime_s(&d, &t) || !strftime(stamp, sizeof stamp, "%Y-%m-%d_%H-%M-%S", &d)) return false;
    fs::path file = dir / (std::string("TokyoJungle_") + stamp + ".png");
    for (int i = 2; fs::exists(file, e) && i < 100; i++) file = dir / (std::string("TokyoJungle_") + stamp + "-" + std::to_string(i) + ".png");
    const UINT out_w = shape > 1 ? (UINT)(w * shape + 0.5f) : w, out_h = shape < 1 ? (UINT)(h / shape + 0.5f) : h;
    const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    const bool ok = write_png(file, bgr, w, h, out_w, out_h);
    if (com) CoUninitialize();
    if (!ok) fs::remove(file, e);
    fprintf(stderr, "[TJ-PHOTO] %s %s (%ux%u)\n", ok ? "saved" : "could not save", file.filename().string().c_str(), out_w, out_h);
    return ok;
}

/* Renderer thread: copy the picture, then write it without holding the game. */
std::atomic<bool> s_saving;
void photo_done(const void* rgba, unsigned pitch, unsigned w, unsigned h, float shape)
{
    try {
        if (!rgba) throw 0;
        std::vector<BYTE> bgr((size_t)w * h * 3);
        for (unsigned y = 0; y < h; y++) {
            const BYTE* in = (const BYTE*)rgba + (size_t)y * pitch; BYTE* out = &bgr[(size_t)y * w * 3];
            for (unsigned x = 0; x < w; x++, in += 4, out += 3) { out[0] = in[2]; out[1] = in[1]; out[2] = in[0]; }
        }
        std::thread([w, h, shape, bgr = std::move(bgr)]() mutable {
            bool ok = false;
            try { ok = save_photo(bgr, w, h, shape); } catch (...) {}
            tj_osd_note(ok ? "Photo saved" : "Photo failed");
            s_saving = false;
        }).detach();
    } catch (...) { tj_osd_note("Photo failed"); s_saving = false; }
}

/* Only from plain play: not while the area changes, in a pause screen or with nobody alive. */
bool possible()
{
    return s_mode == 2 && !vm_read32(WORLD) && vm_read32(CAMERA) && vm_read32(PLAYER) &&
           !vm_read32(WORLD + 0x34) && vm_read32(SCREEN) != PAUSE_SCREEN;
}

void update()
{
    const uint32_t state = vm_read32(WORLD), camera = vm_read32(CAMERA);
    if (s_on && (state != FREE || !s_want)) {
        if (state == FREE) {
            for (uint32_t i = 0; i < 16; i++) vm_write32(camera + 4 * i, s_before[i]);
            vm_write32(WORLD, 0);
        }
        s_on = false; s_want = false;
        cellPad_take(0);
        tj_wide_hide_ui(0);
        return;
    }
    if (s_on || !s_want) return;
    if (!possible()) { s_want = false; return; }
    for (uint32_t i = 0; i < 16; i++) s_before[i] = vm_read32(camera + 4 * i);
    float off = 0;
    for (uint32_t i = 0; i < 3; i++) { const float d = get(PLAY_CAMERA + 0x10 + 4 * i) - get(vm_read32(PLAYER) + 0x2F0 + 4 * i); off += d * d; }
    const uint32_t from = off < 3000.f * 3000.f ? (uint32_t)PLAY_CAMERA : camera;
    float d[3];
    for (uint32_t i = 0; i < 3; i++) { s_place[i] = get(from + 0x10 + 4 * i); d[i] = get(from + 0x20 + 4 * i) - s_place[i]; }
    s_yaw = atan2f(d[0], d[2]); s_pitch = atan2f(d[1], sqrtf(d[0] * d[0] + d[2] * d[2]));
    s_zoom = 1; s_held = ~0u;
    vm_write32(WORLD, FREE);
    s_on = true;
    cellPad_take(1);
    tj_wide_hide_ui(1);
}

int photo_get(void) { return s_on || s_want; }
int photo_set(int on)
{
    if (on && !possible()) return -1;
    s_want = on != 0;
    if (on) cellPad_overlay_toggle();                   /* close the Options screen */
    return 1;
}
}

/* Before the window opens: first on the Options page (F1). */
void tj_photo_register()
{
    static const char* const values[] = { "Off", "On" };
    cellPad_overlay_register_option("Photo mode", "{triangle}: save photo. {circle}: leave. {lstick}: move. {rstick}: look. {l2}/{r2}: height. {l1}/{r1}: zoom. {square}: faster.",
                                    values, 2, photo_get, photo_set);
}

/* Guest main thread, once a frame, in every state (tj_survival_scene_state_trace). */
void tj_photo_guest_frame(uint32_t mode)
{
    s_mode = mode;
    update();
    /* Screens that lay 3D out to fit flat pictures stay 16:9: the animal choice and the titles
     * (mode 0) and the pause screens (map, Dress Up). */
    tj_wide_hold(mode == 0 || vm_read32(SCREEN) == PAUSE_SCREEN);
}

/* post_lift.py: in place of the developers' steering, in state 14 only. */
void tj_photo_frame()
{
    if (!s_on) return;
    uint8_t stick[4];
    const uint32_t held = cellPad_taken(stick), camera = vm_read32(CAMERA), pc = vm_read32(PLAYER);
    if (held & CIRCLE) { s_want = false; return; }
    if (held & ~s_held & TRIANGLE && !s_saving.exchange(true)) tj_photo_request(photo_done);
    s_held = held;
    const float side = axis(stick[0]), ahead = -axis(stick[1]), turn = axis(stick[2]), tilt = -axis(stick[3]);
    float zoom = s_zoom * (held & R1 ? 1.015f : 1) / (held & L1 ? 1.015f : 1);
    s_zoom = zoom = zoom < 0.6f ? 0.6f : zoom > 5 ? 5 : zoom;
    s_yaw -= turn * 0.028f / zoom; s_pitch += tilt * 0.02f / zoom;
    s_pitch = s_pitch > 1.45f ? 1.45f : s_pitch < -1.45f ? -1.45f : s_pitch;
    const float look[3] = { sinf(s_yaw) * cosf(s_pitch), sinf(s_pitch), cosf(s_yaw) * cosf(s_pitch) };
    const float speed = held & SQUARE ? 40.f : 12.f, up = (held & R2 ? 1.f : 0.f) - (held & L2 ? 1.f : 0.f);
    const float to[3] = { s_place[0] + speed * (look[0] * ahead - cosf(s_yaw) * side), s_place[1] + speed * (look[1] * ahead + up),
                          s_place[2] + speed * (look[2] * ahead + sinf(s_yaw) * side) };
    /* Further away the city is not loaded, or is taken away. */
    float away = 0;
    for (uint32_t i = 0; i < 3; i++) { const float d = to[i] - get(pc + 0x2F0 + 4 * i); away += d * d; }
    if (away < 3000.f * 3000.f && to[1] > get(pc + 0x2F4) + 15) memcpy(s_place, to, sizeof to);
    vm_write32(camera, 1);
    for (uint32_t i = 0; i < 3; i++) { put(camera + 0x10 + 4 * i, s_place[i]); put(camera + 0x20 + 4 * i, s_place[i] + 1000 * look[i]); }
}

/* post_lift.py, in func_001F51D0: a camera's scale across and up. The picture is stretched over the
 * window, so a wider one must show more to the sides and a taller one more above and below.
 * Only cameras that draw the whole frame: not those that draw into a picture. */
void tj_camera_shape(uint32_t camera, double* across, double* up)
{
    if (vm_read32(camera + 0x8) != 1280 || vm_read32(camera + 0xC) != 720) return;
    const double shape = tj_wide_shape(), zoom = s_on ? s_zoom.load() : 1.0;
    if (zoom != 1.0) { *across = (float)(*across * zoom); *up = (float)(*up * zoom); }
    if (shape > 1.0) *across = (float)(*across / shape);
    else if (shape < 1.0) *up = (float)(*up * shape);
}
