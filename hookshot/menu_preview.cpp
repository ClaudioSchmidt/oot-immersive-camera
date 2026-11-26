// Offline menu preview (sh build.sh menu-preview; no game needed): the built DLL draws the menu (src/menu.inc) for a
// few frames in an ImGui context of its own and paints it with the CPU painter (src/ui_paint.cpp), the one the Switch
// build uses. menu_preview_test.cpp loads the DLL, walks the tabs and writes one PNG per tab.
#include <windows.h>
#include <cstring>
#include "platform_hs.hpp"
#include "menu_host.hpp"
#include "ui_paint.hpp"
#include "imgui_internal.h"   // (HsfpMenuText: the log's buffer, the windows)

void FpBuildMenu();
void FpMenuPreviewState(const char* k);
bool g_hsPreviewNx;   // platform_hs.hpp: the menu shows the Switch build's rows (HOST_PC off, HOST_PANEL on)

namespace {
ImGuiContext* g_ctx;
unsigned long long g_last;
uipaint::Atlas g_atlas;

void PreviewInit(int nx) {
    g_hsPreviewNx = nx != 0;
    if (!g_ctx) {
        g_ctx = ImGui::CreateContext();
        ImGui::SetCurrentContext(g_ctx);
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
        io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
        unsigned char* px; int tw, th;
        io.Fonts->GetTexDataAsAlpha8(&px, &tw, &th);
        g_atlas = {px, tw, th, io.Fonts->TexUvWhitePixel.x, io.Fonts->TexUvWhitePixel.y};
    }
    ImGui::SetCurrentContext(g_ctx);
}
}  // namespace

// nx: 1 = the Switch build's menu (its rows, the window filling the w x h panel), 0 = the PC menu as a window.
// buttons: npad bits held during the first of `frames` frames (ZR = 0x200 goes to the next tab). rgba: w * h * 4 bytes.
// ms: the painter's time for the last frame; hash: the painter's hash of it; stats: quads, glyphs, other triangles.
// Returns the triangles ImGui emitted.
extern "C" __declspec(dllexport) int HsfpMenuPreview(int nx, int w, int h, float scale, unsigned long long buttons, int frames,
                                                     unsigned char* rgba, double* ms, unsigned long long* hash, int* stats) {
    PreviewInit(nx);
    ImGuiIO& io = ImGui::GetIO();
    FpMenuStyle(scale, true);
    // 1.12.154: a state to look at (env HSFP_PREVIEW): "groups" = every action group open, "recent" = the Recent chip
    // with a few rows (the Actions tab's PNG shows it)
    char pv[16] = {};
    GetEnvironmentVariableA("HSFP_PREVIEW", pv, sizeof pv);
    for (int f = 0; f < frames; f++) {
        if (pv[0]) FpMenuPreviewState(pv);
        io.DisplaySize = ImVec2(static_cast<float>(w), static_cast<float>(h));
        io.DeltaTime = 1.f / 60;
        FpMenuFeedPad(io, &g_last, f == 0 ? buttons : 0, 0, 0);
        ImGui::NewFrame();
        FpBuildMenu();
        ImGui::Render();
    }
    ImDrawData* dd = ImGui::GetDrawData();
    uipaint::Target t = {reinterpret_cast<uint32_t*>(rgba), w, h, w};
    uipaint::Stats st{};
    LARGE_INTEGER a, b, fr;
    QueryPerformanceFrequency(&fr); QueryPerformanceCounter(&a);
    uipaint::Paint(dd, t, g_atlas, 0xff000000u, &st);
    QueryPerformanceCounter(&b);
    if (ms) *ms = static_cast<double>(b.QuadPart - a.QuadPart) * 1000.0 / static_cast<double>(fr.QuadPart);
    if (hash) *hash = uipaint::Hash(dd);
    if (stats) { stats[0] = st.quads; stats[1] = st.glyphs; stats[2] = st.tris; }
    return dd->TotalIdxCount / 3;
}

// HSML 2.1 Phase 5c (the menu on HSML's kit): the menu as text, for a before / after inventory (menu_preview.exe ... text).
// Dear ImGui's own log (LogToBuffer) records every label and value it draws (a tick as [x] / [ ], a table's cells with
// "|") and opens every tree node down to 8 levels while it records. Every frame is recorded (an opened group's box
// gets its size a frame later); out gets the last frame's text. The window (nx 0 too) fills the w x h display, so h
// tall enough draws every row unclipped. buttons, frames: as HsfpMenuPreview. Returns the text's length (-1: cut at cap)
extern "C" __declspec(dllexport) int HsfpMenuText(int nx, int w, int h, float scale, unsigned long long buttons, int frames, char* out, int cap) {
    PreviewInit(nx);
    ImGuiIO& io = ImGui::GetIO();
    FpMenuStyle(scale, true);
    char pv[16] = {};
    GetEnvironmentVariableA("HSFP_PREVIEW", pv, sizeof pv);
    int len = 0;
    for (int f = 0; f < frames; f++) {
        if (pv[0]) FpMenuPreviewState(pv);
        io.DisplaySize = ImVec2(static_cast<float>(w), static_cast<float>(h));
        io.DeltaTime = 1.f / 60;
        FpMenuFeedPad(io, &g_last, f == 0 ? buttons : 0, 0, 0);
        ImGui::NewFrame();
        for (ImGuiWindow* win : GImGui->Windows)   // (the PC menu's own window: placed and sized as the display)
            if (!strncmp(win->Name, "Immersive Camera", 16)) { ImGui::SetWindowPos(win->Name, ImVec2(0, 0)); ImGui::SetWindowSize(win->Name, io.DisplaySize); }
        ImGui::LogToBuffer(8);
        FpBuildMenu();
        const ImGuiTextBuffer& b = GImGui->LogBuffer;
        len = b.size() < cap ? b.size() : -1;
        if (len >= 0) memcpy(out, b.c_str(), static_cast<size_t>(len) + 1);
        ImGui::LogFinish();
        ImGui::Render();
    }
    return len;
}
