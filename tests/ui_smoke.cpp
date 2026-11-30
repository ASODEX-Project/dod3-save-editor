/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 * ui_smoke.cpp -- runs the editor panel headless (no window, no GPU) through
 * every tab, both languages and the empty state, failing on any ImGui assert.
 * Built by `make test-ui`.
 */
#include "imgui.h"
#include "ui_editor.h"
#include "ui_theme.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>

int g_asserts = 0;
static ImVec2 g_size(1280, 800);
void smoke_assert(const char* expr, const char* file, int line)
{
    g_asserts++;
    std::printf("  IMGUI ASSERT %s:%d: %s\n", file, line, expr);
}

static void frame(dod3ui::SaveEditor& ed, ImVec2 mouse = ImVec2(-1, -1), bool click = false)
{
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = g_size;
    io.DeltaTime = 1.0f / 60.0f;
    io.AddMousePosEvent(mouse.x, mouse.y);
    io.AddMouseButtonEvent(0, click);
    ImGui::NewFrame();
    ed.draw_window();
    ImGui::Render();
}

int main(int argc, char** argv)   /* argv[1]: a real PAYLOAD (optional) */
{
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;   /* pretend: glyphs are baked on demand */
    dod3ui::theme::load_fonts();
    dod3ui::EditorHost host;   /* no dialogs */
    {
        /* a refused file before anything was open: the empty state with its error */
        dod3ui::SaveEditor fresh(host);
        /* an "encrypted" PAYLOAD: random bytes of the right size */
        const auto enc = std::filesystem::temp_directory_path() / "dod3-save-editor-smoke.PAYLOAD";
        {
            std::mt19937 rng(7);
            std::ofstream f(enc, std::ios::binary);
            for (int i = 0; i < 0xC000; i++) f.put((char)rng());
        }
        fresh.open(enc);
        for (int i = 0; i < 3; i++) frame(fresh);
        /* the drop zone lights up on hover and, fully, while a file is dragged over it */
        for (int i = 0; i < 40; i++) frame(fresh, ImVec2(g_size.x * 0.5f, g_size.y * 0.6f));
        std::printf("  drop zone glow, hovered: %.2f\n", fresh.drop_glow());
        if (fresh.drop_glow() < 0.5f) smoke_assert("drop zone lights up on hover", __FILE__, __LINE__);
        fresh.set_drag_over(true);
        for (int i = 0; i < 40; i++) frame(fresh);
        std::printf("  drop zone glow, drag-over: %.2f\n", fresh.drop_glow());
        if (fresh.drop_glow() < 0.9f) smoke_assert("drop zone lights up on drag-over", __FILE__, __LINE__);
        fresh.set_drag_over(false);
        for (int i = 0; i < 60; i++) frame(fresh);
        if (fresh.drop_glow() > 0.1f) smoke_assert("drop zone dims again", __FILE__, __LINE__);
        for (float y = 20; y < 800; y += 60)
            for (float x = 20; x < 1280; x += 120) frame(fresh, ImVec2(x, y));
    }
    dod3ui::SaveEditor ed(host);
    const ImVec2 sizes[] = { ImVec2(1280, 800), ImVec2(1112, 766), ImVec2(820, 560), ImVec2(1920, 1080) };
    for (float dpi : { 1.0f, 1.25f, 1.5f, 2.0f })
    for (ImVec2 size : sizes)
    for (auto lang : { dod3ui::Lang::Ru, dod3ui::Lang::En }) {
        dod3ui::theme::apply_style(dpi);
        g_size = ImVec2(size.x * dpi, size.y * dpi);
        ed.set_lang(lang);
        for (int i = 0; i < 3; i++) frame(ed);   /* empty state */
        if (argc > 1) {
            ed.open(argv[1]);
            /* the tabs sit at the top: click across the tab row a few times */
            for (int i = 0; i < 4; i++) frame(ed);
            for (float x = 60; x < 600; x += 40) {
                frame(ed, ImVec2(x, 190), true);
                frame(ed, ImVec2(x, 190), false);
                for (int i = 0; i < 2; i++) frame(ed);
            }
        }
        ed.open("/nonexistent/PAYLOAD");
        for (int i = 0; i < 3; i++) frame(ed);
    }
    ImGui::DestroyContext();
    std::printf("ui smoke: %d ImGui asserts\n", g_asserts);
    return g_asserts ? 1 : 0;
}
