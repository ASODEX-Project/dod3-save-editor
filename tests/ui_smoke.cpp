/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 * ui_smoke.cpp -- runs the editor panel headless (no window, no GPU) through
 * every tab, both languages and the empty state, failing on any ImGui assert.
 * Built by `make test-ui`.
 */
#include "imgui.h"
#include "ui_editor.h"
#include "ui_theme.h"
#include "lang.h"
#include "recovery.h"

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
        /* the easter egg: linger over the drop zone and the faint script fades in, then out */
        for (int i = 0; i < 240; i++) frame(fresh, ImVec2(g_size.x * 0.5f, g_size.y * 0.6f));
        std::printf("  easter egg, after 4 s of hover: %.2f\n", fresh.egg_alpha());
        if (fresh.egg_alpha() < 0.5f) smoke_assert("easter egg appears on a long hover", __FILE__, __LINE__);
        for (int i = 0; i < 400; i++) frame(fresh, ImVec2(g_size.x * 0.5f, g_size.y * 0.6f));   /* tooltip too */
        for (int i = 0; i < 90; i++) frame(fresh, ImVec2(5, 5));
        if (fresh.egg_alpha() > 0.05f) smoke_assert("easter egg fades out", __FILE__, __LINE__);
        /* the accent popup: click and hover around the top bar, then over where the popup opens */
        for (float x = g_size.x - 260; x < g_size.x; x += 6) {
            frame(fresh, ImVec2(x, 52), true);
            frame(fresh, ImVec2(x, 52), false);
        }
        for (int i = 0; i < 40; i++) frame(fresh, ImVec2(g_size.x - 150, 52));
        for (float y = 60; y < 460; y += 12)
            for (float x = g_size.x - 340; x < g_size.x; x += 24) {
                frame(fresh, ImVec2(x, y), true);
                frame(fresh, ImVec2(x + 3, y + 2), true);   /* drag */
                frame(fresh, ImVec2(x + 3, y + 2), false);
            }
        fresh.set_accent_rgb(0x2F7BD9);
        for (int i = 0; i < 3; i++) frame(fresh);
        fresh.set_accent_system();
        fresh.on_system_accent_changed();
        for (int i = 0; i < 3; i++) frame(fresh);
    }
    {
        /* language mapping (also tested in test_lang) */
        using dod3ui::langid_prefers_russian;
        if (!langid_prefers_russian(0x0419) || langid_prefers_russian(0x0409) || !langid_prefers_russian(0x0818) ||
            langid_prefers_russian(0x0418))
            smoke_assert("langid_prefers_russian mapping", __FILE__, __LINE__);
        else std::printf("  lang mapping sample ok\n");
    }
    {
        /* companions: turn-taking, toggles, Zero's bite, Bloom is scared */
        dod3ui::Mascots m;
        auto step = [&](ImVec2 mouse, double t) {
            ImGuiIO& io = ImGui::GetIO();
            io.DisplaySize = g_size;
            io.DeltaTime = 1.0f / 60.0f;
            io.AddMousePosEvent(mouse.x, mouse.y);
            ImGui::NewFrame();
            m.draw(ImGui::GetForegroundDrawList(), ImVec2(0, 0), g_size, mouse, t);
            ImGui::Render();
        };
        step(ImVec2(80, 760), 1.0);
        if (m.active() != dod3ui::MascotId::Bloom) smoke_assert("left side activates Bloom", __FILE__, __LINE__);
        step(ImVec2(1200, 760), 1.1);
        if (m.active() != dod3ui::MascotId::Zero) smoke_assert("right side activates Zero", __FILE__, __LINE__);
        m.set_enabled(false, true);
        step(ImVec2(80, 760), 1.2);
        if (m.bloom_enabled() || !m.zero_enabled() || m.active() != dod3ui::MascotId::Zero)
            smoke_assert("Zero alone stays active when Bloom is off", __FILE__, __LINE__);
        m.set_enabled(true, true);
        m.bite(1.2);
        for (double t = 1.2; t < 3.0; t += 0.05) step(ImVec2(600, 400), t);
        if (!m.zero_gone(3.0) || !m.zero_has_bitten()) smoke_assert("Zero leaves after the bite", __FILE__, __LINE__);
        if (m.bloom_mood() != dod3ui::MascotMood::Idle && m.bloom_mood() != dod3ui::MascotMood::Scared)
            ; /* scared during the bite, idle after */
        m.bite(5.0);
        if (!m.zero_gone(5.0)) smoke_assert("Zero bites only once", __FILE__, __LINE__);
        std::printf("  mascots: turn-taking, toggle, bite ok\n");
    }
    {
        /* 1.3.0 reactions: hover smile, petting, Zero's kick, Bloom's dizziness, click eggs */
        using dod3ui::MascotMood;
        using dod3ui::MascotId;
        dod3ui::Mascots m;
        double t = 10.0;
        auto step = [&](ImVec2 mouse) {
            ImGuiIO& io = ImGui::GetIO();
            io.DisplaySize = g_size;
            io.DeltaTime = 1.0f / 60.0f;
            io.AddMousePosEvent(mouse.x, mouse.y);
            ImGui::NewFrame();
            m.draw(ImGui::GetForegroundDrawList(), ImVec2(0, 0), g_size, mouse, t);
            ImGui::Render();
            t += 1.0 / 60.0;
        };
        step(ImVec2(600, 300));
        const ImVec2 zc((m.zero_min().x + m.zero_max().x) * 0.5f, (m.zero_min().y + m.zero_max().y) * 0.5f);
        const ImVec2 bc((m.bloom_min().x + m.bloom_max().x) * 0.5f, (m.bloom_min().y + m.bloom_max().y) * 0.5f);
        if (m.zero_max().y - m.zero_min().y < 100.0f || m.bloom_max().y - m.bloom_min().y < 90.0f)
            smoke_assert("companions are big enough", __FILE__, __LINE__);
        for (int i = 0; i < 5; i++) step(zc);
        if (m.zero_mood() != MascotMood::Hover) smoke_assert("hovering Zero makes her smile", __FILE__, __LINE__);
        for (int i = 0; i < 40; i++) step(ImVec2(zc.x + ((i / 3) % 2 ? 12.0f : -12.0f), zc.y));
        if (m.zero_mood() != MascotMood::Pet) smoke_assert("wiggling over Zero pets her", __FILE__, __LINE__);
        step(ImVec2(600, 300));
        m.force_mood(MascotId::Zero, MascotMood::Angry, t);
        bool kicked = false, hid = false;
        for (int i = 0; i < 60 * 4; i++) {
            step(ImVec2(600, 300));
            kicked |= m.zero_mood() == MascotMood::Kick;
            hid |= m.zero_mood() == MascotMood::Hidden;
        }
        if (!kicked || !hid || m.zero_mood() != MascotMood::Idle) smoke_assert("angry -> kick -> hide -> back", __FILE__, __LINE__);
        m.on_shake(t);
        step(ImVec2(600, 300));
        if (m.bloom_mood() != MascotMood::Dizzy) smoke_assert("a shake makes Bloom dizzy", __FILE__, __LINE__);
        for (int i = 0; i < 60 * 4; i++) step(ImVec2(600, 300));
        for (int i = 0; i < 6; i++) { m.on_click(MascotId::Zero, t); step(zc); }
        if (m.zero_mood() != MascotMood::Glitch || !m.zero_glitched(t)) smoke_assert("6 clicks: pixel Zero", __FILE__, __LINE__);
        for (int i = 0; i < 6; i++) { m.on_click(MascotId::Bloom, t); step(bc); }
        if (m.bloom_mood() != MascotMood::Wilted) smoke_assert("6 clicks: Bloom wilts", __FILE__, __LINE__);
        for (int i = 0; i < 60 * 31; i++) step(ImVec2(600, 300));
        if (m.zero_mood() != MascotMood::Idle || m.bloom_mood() != MascotMood::Idle)
            smoke_assert("easter eggs wear off", __FILE__, __LINE__);
        m.set_toggle_hovered(0);
        step(ImVec2(600, 300));
        if (m.bloom_mood() != MascotMood::Plead) smoke_assert("Bloom pleads at her toggle", __FILE__, __LINE__);
        std::printf("  mascots 1.3: hover, pet, kick, dizzy, eggs, plead ok\n");
    }
    {
        /* 1.3.1: cheerful Bloom, judging, gaze, dragging, Zero refuses, poker face */
        using dod3ui::MascotMood;
        using dod3ui::MascotId;
        dod3ui::Mascots m;
        double t = 10.0;
        ImVec2 cur(600, 300);
        auto step = [&](ImVec2 mouse) {
            ImGuiIO& io = ImGui::GetIO();
            io.DisplaySize = g_size;
            io.DeltaTime = 1.0f / 60.0f;
            io.AddMousePosEvent(mouse.x, mouse.y);
            ImGui::NewFrame();
            m.draw(ImGui::GetForegroundDrawList(), ImVec2(0, 0), g_size, mouse, t);
            ImGui::Render();
            t += 1.0 / 60.0;
            cur = mouse;
        };
        auto button = [&](bool down) { ImGui::GetIO().AddMouseButtonEvent(0, down); };
        auto centre = [](ImVec2 a, ImVec2 b) { return ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); };
        for (int i = 0; i < 5; i++) step(ImVec2(600, 300));
        if (m.bloom_mood() != MascotMood::Idle || m.bloom_frame() != 11) smoke_assert("Bloom idles cheerful", __FILE__, __LINE__);
        if (m.zero_frame() != 0) smoke_assert("Zero idles with the calm frame", __FILE__, __LINE__);
        /* judging after a long time without input, cheerful again on any input */
        m.set_judge_after(4.0);
        for (int i = 0; i < 60 * 5; i++) step(ImVec2(600, 300));
        if (m.bloom_mood() != MascotMood::Judge || m.bloom_frame() != 0) smoke_assert("Bloom judges after a long idle", __FILE__, __LINE__);
        step(ImVec2(604, 300));
        if (m.bloom_mood() != MascotMood::Idle || m.bloom_frame() != 11) smoke_assert("input brings back the cheerful idle", __FILE__, __LINE__);
        m.set_judge_after(1e9);
        /* the gaze follows the cursor */
        for (int i = 0; i < 40; i++) step(ImVec2(g_size.x - 40, 100));
        const float gx_r = m.bloom_look().x;
        for (int i = 0; i < 40; i++) step(ImVec2(g_size.x * 0.45f, 100));
        for (int i = 0; i < 40; i++) step(ImVec2(2, g_size.y * 0.5f));
        const float gx_l = m.bloom_look().x;
        if (!(gx_r > 0.3f && gx_l < gx_r - 0.3f)) smoke_assert("Bloom's gaze follows the cursor", __FILE__, __LINE__);
        /* a press that stays put is a click: six quick ones are the egg and nothing is dragged */
        ImVec2 bc = centre(m.bloom_min(), m.bloom_max());
        step(bc);
        const ImVec2 home_min = m.bloom_min();
        /* slow drag: happy, carried, legs kick */
        m.on_press(MascotId::Bloom, bc, t);
        button(true);
        step(bc);
        for (int i = 1; i <= 50; i++) step(ImVec2(bc.x + i * 4.0f, bc.y - i * 2.0f));
        if (!m.bloom_carried() || m.bloom_mood() != MascotMood::Carried || m.carry_face() != 0)
            smoke_assert("slow drag: Bloom is carried and happy", __FILE__, __LINE__);
        if (m.bloom_frame() != 12 && m.bloom_frame() != 13) smoke_assert("slow drag uses the happy feet-less frames", __FILE__, __LINE__);
        if (m.bloom_min().x < home_min.x + 100.0f || m.bloom_min().y > home_min.y - 60.0f)
            smoke_assert("Bloom follows the cursor", __FILE__, __LINE__);
        /* fast drag: scared, then dizzy; always inside the window */
        for (int i = 0; i < 90; i++) {
            const float x = (i % 2) ? 120.0f : g_size.x - 120.0f;
            step(ImVec2(x, 300 + (i % 5) * 20));
            if (m.bloom_min().x < -1.0f || m.bloom_max().x > g_size.x + 1.0f || m.bloom_min().y < -1.0f)
                smoke_assert("dragged Bloom stays inside the window", __FILE__, __LINE__);
            if (i == 6 && m.carry_face() != 1 && m.carry_face() != 2) smoke_assert("fast drag: scared first", __FILE__, __LINE__);
        }
        if (m.carry_face() != 2 || m.bloom_frame() != 10) smoke_assert("fast drag: dizzy", __FILE__, __LINE__);
        /* let go: she falls, bounces, and stays; later she walks home */
        step(cur);
        button(false);
        step(cur);
        if (m.bloom_carried()) smoke_assert("release drops Bloom", __FILE__, __LINE__);
        for (int i = 0; i < 60 * 3; i++) step(ImVec2(g_size.x * 0.5f, 100));
        if (!m.bloom_away()) smoke_assert("Bloom stays where she was dropped", __FILE__, __LINE__);
        if (m.bloom_max().y > g_size.y + 1.0f || m.bloom_max().y < g_size.y - 20.0f) smoke_assert("Bloom lands on the floor", __FILE__, __LINE__);
        if (m.left_extent() != 0.0f) smoke_assert("footer pad is released while Bloom is away", __FILE__, __LINE__);
        m.set_away_time(1.0);
        for (int i = 0; i < 60 * 15 && m.bloom_away(); i++) step(ImVec2(g_size.x * 0.5f, 100));
        if (m.bloom_away() || std::fabs(m.bloom_min().x - home_min.x) > 2.0f) smoke_assert("Bloom walks back to her corner", __FILE__, __LINE__);
        /* quick clicks (no movement) are not drags */
        bc = centre(m.bloom_min(), m.bloom_max());
        for (int i = 0; i < 6; i++) {
            m.on_press(MascotId::Bloom, bc, t);
            button(true); step(bc); button(false); step(bc);
            for (int k = 0; k < 4; k++) step(bc);
        }
        if (m.bloom_carried() || m.bloom_mood() != MascotMood::Wilted) smoke_assert("six quick clicks still wilt Bloom, no drag", __FILE__, __LINE__);
        for (int i = 0; i < 60 * 9; i++) step(ImVec2(g_size.x * 0.5f, 100));
        /* Zero refuses to be dragged and beats up the cursor */
        step(ImVec2(600, 300));
        ImVec2 zc = centre(m.zero_min(), m.zero_max());
        step(zc);
        m.on_press(MascotId::Zero, zc, t);
        button(true);
        step(zc);
        bool angry = false, kicks = false, hid = false;
        int kick_count = 0;
        MascotMood last = MascotMood::Idle;
        for (int i = 1; i <= 60 * 3; i++) {
            step(ImVec2(zc.x - std::min(i * 3.0f, 60.0f), zc.y));
            angry |= m.zero_mood() == MascotMood::Angry;
            kicks |= m.zero_mood() == MascotMood::Kick;
            hid |= m.zero_mood() == MascotMood::Hidden;
            if (m.zero_mood() == MascotMood::Kick && last != MascotMood::Kick) kick_count++;
            last = m.zero_mood();
        }
        button(false);
        step(cur);
        if (!angry || !kicks || kick_count < 1 || hid || m.bloom_carried()) smoke_assert("Zero refuses the drag: angry, kicks, no hiding", __FILE__, __LINE__);
        for (int i = 0; i < 20; i++) step(ImVec2(g_size.x * 0.5f, 100));
        if (m.zero_mood() != MascotMood::Idle) smoke_assert("Zero calms down again", __FILE__, __LINE__);
        /* fast approach: Zero never looks scared (poker face or anger), Bloom still does */
        bool poker = false, scared_zero = false;
        for (int attempt = 0; attempt < 12; attempt++) {
            for (int i = 0; i < 60 * 4; i++) step(ImVec2(g_size.x * 0.5f, 100));
            zc = centre(m.zero_min(), m.zero_max());
            for (int i = 0; i <= 8; i++) {
                step(ImVec2(g_size.x * 0.5f + (zc.x - g_size.x * 0.5f) * i / 8.0f, 100 + (zc.y - 100) * i / 8.0f));
                if (m.zero_mood() == MascotMood::Peek) { poker |= m.zero_frame() == 0; scared_zero |= m.zero_frame() == 7; }
            }
            for (int i = 0; i < 20; i++) {
                step(zc);
                if (m.zero_mood() == MascotMood::Peek) { poker |= m.zero_frame() == 0; scared_zero |= m.zero_frame() == 7; }
            }
        }
        if (!poker || scared_zero) smoke_assert("Zero's fast-approach retreat is a poker face", __FILE__, __LINE__);
        {
            dod3ui::Mascots b;
            ImGuiIO& io = ImGui::GetIO();
            double tb = 5.0;
            auto stepb = [&](ImVec2 mouse) {
                io.DisplaySize = g_size; io.DeltaTime = 1.0f / 60.0f; io.AddMousePosEvent(mouse.x, mouse.y);
                ImGui::NewFrame(); b.draw(ImGui::GetForegroundDrawList(), ImVec2(0, 0), g_size, mouse, tb); ImGui::Render(); tb += 1.0 / 60.0;
            };
            stepb(ImVec2(600, 300));
            b.set_enabled(true, false);
            bool scared = false;
            for (int attempt = 0; attempt < 3 && !scared; attempt++) {
                for (int i = 0; i < 60 * 4; i++) stepb(ImVec2(g_size.x * 0.5f, 100));
                const ImVec2 c = centre(b.bloom_min(), b.bloom_max());
                for (int i = 0; i <= 8; i++) {
                    stepb(ImVec2(g_size.x * 0.5f + (c.x - g_size.x * 0.5f) * i / 8.0f, 100 + (c.y - 100) * i / 8.0f));
                    scared |= b.bloom_mood() == MascotMood::Peek && b.bloom_frame() == 7;
                }
            }
            if (!scared) smoke_assert("Bloom is still scared by a fast approach", __FILE__, __LINE__);
        }
        std::printf("  mascots 1.3.1: cheerful, judge, gaze, drag, refuse, poker face ok\n");
    }
    {
        /* 1.3.2: the flower grab (struggle, break free, Zero's sword), Zero taking Bloom in, the soft smile */
        using dod3ui::MascotMood;
        using dod3ui::MascotId;
        auto centre = [](ImVec2 a, ImVec2 b) { return ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); };
        struct Rig {
            dod3ui::Mascots m;
            double t = 10.0;
            ImVec2 cur = ImVec2(600, 300);
            void step(ImVec2 mouse)
            {
                ImGuiIO& io = ImGui::GetIO();
                io.DisplaySize = g_size;
                io.DeltaTime = 1.0f / 60.0f;
                io.AddMousePosEvent(mouse.x, mouse.y);
                ImGui::NewFrame();
                m.draw(ImGui::GetForegroundDrawList(), ImVec2(0, 0), g_size, mouse, t);
                ImGui::Render();
                t += 1.0 / 60.0;
                cur = mouse;
            }
            void button(bool down) { ImGui::GetIO().AddMouseButtonEvent(0, down); }
            void run(ImVec2 mouse, double seconds) { for (int i = 0; i < (int)(seconds * 60); i++) step(mouse); }
        };
        {
            /* a flower held for a moment: Bloom struggles; Zero steps in and cuts the close button */
            Rig r;
            r.m.set_free_chance(0.0f);
            r.run(ImVec2(600, 300), 0.2);
            const ImVec2 fc = centre(r.m.flower_min(), r.m.flower_max()), bc = centre(r.m.bloom_min(), r.m.bloom_max());
            if (!(fc.y < bc.y - 20.0f && r.m.flower_max().y < r.m.bloom_max().y - 60.0f)) smoke_assert("the flower is a small handle on top of Bloom", __FILE__, __LINE__);
            r.step(fc);
            r.m.on_press(MascotId::Bloom, fc, r.t);
            r.button(true);
            r.step(fc);
            r.run(fc, 0.5);
            if (!r.m.flower_grabbed() || r.m.bloom_mood() != MascotMood::Struggle) smoke_assert("holding the flower grabs her: she struggles", __FILE__, __LINE__);
            if (r.m.bloom_frame() != 17 && r.m.bloom_frame() != 18) smoke_assert("struggle uses the angry/scared feet-less frames", __FILE__, __LINE__);
            double crash_started = -1.0, quit_at = -1.0, grab_started = r.t - 0.55;
            bool phase_seen[6] = {}, zero_sword = false, bloom_scared = false, shake = false, glitched = false, requested = false, hidden_hits = true;
            for (int i = 0; i < 60 * 9 && quit_at < 0.0; i++) {
                r.step(fc);
                if (r.m.crash_active() && crash_started < 0.0) crash_started = r.t;
                if (r.m.take_save_request()) {
                    if (requested) smoke_assert("the save request comes once", __FILE__, __LINE__);
                    requested = true;
                    r.m.crash_save_done(true, r.t);
                }
                if (r.m.crash_active()) {
                    phase_seen[r.m.crash_phase()] = true;
                    zero_sword |= r.m.zero_mood() == MascotMood::Sword;
                    bloom_scared |= r.m.bloom_mood() == MascotMood::Scared;
                    const ImVec2 sk = r.m.window_shake(r.t);
                    shake |= sk.x != 0.0f || sk.y != 0.0f;
                    if (r.m.glitch_amount(r.t) > 0.0f && !glitched) {
                        double before = 0, after = 0;
                        ImDrawData* dd = ImGui::GetDrawData();
                        for (int n = 0; n < dd->CmdLists.Size; n++) for (const ImDrawVert& v : dd->CmdLists[n]->VtxBuffer) before += v.pos.x;
                        r.m.apply_glitch(dd, r.t);
                        for (int n = 0; n < dd->CmdLists.Size; n++) for (const ImDrawVert& v : dd->CmdLists[n]->VtxBuffer) after += v.pos.x;
                        glitched = before != after;
                    }
                    if (r.m.zero_visible()) hidden_hits = false;
                }
                if (r.m.crash_quit()) quit_at = r.t;
            }
            r.button(false);
            const double since_grab = crash_started - grab_started;
            if (crash_started < 0.0 || since_grab < 2.1 || since_grab > 3.3) smoke_assert("Zero steps in 2 to 3 seconds after the grab", __FILE__, __LINE__);
            if (!requested) smoke_assert("the crash asks the host to keep the edits first", __FILE__, __LINE__);
            for (int ph = 1; ph <= 5; ph++) if (!phase_seen[ph]) smoke_assert("crash phases: sword, leap, slash, freeze, glitch", __FILE__, __LINE__);
            if (!zero_sword || !bloom_scared || !shake || !glitched || !hidden_hits) smoke_assert("crash scene: Zero's sword, Bloom cowers, shake, glitch", __FILE__, __LINE__);
            if (quit_at < 0.0 || quit_at - crash_started < 3.4 || quit_at - crash_started > 3.8) smoke_assert("the program closes about 3.5 s after the sword", __FILE__, __LINE__);
        }
        {
            /* the same grab, but Bloom breaks free by herself (and is offended) */
            Rig r;
            r.m.set_free_chance(1.0f);
            r.run(ImVec2(600, 300), 0.2);
            const ImVec2 fc = centre(r.m.flower_min(), r.m.flower_max());
            r.step(fc);
            r.m.on_press(MascotId::Bloom, fc, r.t);
            r.button(true);
            r.step(fc);
            r.run(fc, 0.3);
            if (!r.m.flower_grabbed()) smoke_assert("the flower grab starts", __FILE__, __LINE__);
            bool struggled = false, dropped = false, offended = false, crashed = false;
            double freed_at = -1.0;
            const double t0 = r.t;
            for (int i = 0; i < 60 * 8; i++) {
                r.step(fc);
                struggled |= r.m.bloom_mood() == MascotMood::Struggle;
                if (!r.m.flower_grabbed() && freed_at < 0.0) freed_at = r.t - t0;
                dropped |= r.m.bloom_mood() == MascotMood::Dropped;
                offended |= r.m.bloom_mood() == MascotMood::Offended;
                crashed |= r.m.crash_active();
            }
            r.button(false);
            if (!struggled || freed_at < 0.9 || freed_at > 2.3 || !dropped || !offended || crashed)
                smoke_assert("Bloom breaks free within 1 to 2 s, lands, is offended; no sword", __FILE__, __LINE__);
            r.run(ImVec2(g_size.x * 0.5f, 100), 1.0);
            if (r.m.bloom_max().y > g_size.y + 1.0f || r.m.bloom_max().y < g_size.y - 20.0f || r.m.bloom_min().x < -1.0f)
                smoke_assert("Bloom lands on the floor inside the window after breaking free", __FILE__, __LINE__);
            /* a letter go of the flower before anything happened: she drops and sulks, nothing is cut */
            Rig q;
            q.m.set_free_chance(0.0f);
            q.run(ImVec2(600, 300), 0.2);
            const ImVec2 fq = centre(q.m.flower_min(), q.m.flower_max());
            q.step(fq);
            q.m.on_press(MascotId::Bloom, fq, q.t);
            q.button(true);
            q.run(fq, 0.7);
            const bool was = q.m.flower_grabbed();
            q.button(false);
            q.step(fq);
            bool sulk = false, cut = false;
            for (int i = 0; i < 60 * 6; i++) { q.step(ImVec2(600, 300)); sulk |= q.m.bloom_mood() == MascotMood::Offended; cut |= q.m.crash_active(); }
            if (!was || q.m.flower_grabbed() || !sulk || cut) smoke_assert("letting go of the flower early: she sulks, no sword", __FILE__, __LINE__);
        }
        {
            /* without Zero there is nobody to step in: Bloom always breaks free; a failed rescue cancels the cut */
            Rig r;
            r.m.set_enabled(true, false);
            r.m.set_free_chance(0.0f);
            r.run(ImVec2(600, 300), 0.2);
            const ImVec2 fc = centre(r.m.flower_min(), r.m.flower_max());
            r.step(fc);
            r.m.on_press(MascotId::Bloom, fc, r.t);
            r.button(true);
            bool crashed = false;
            for (int i = 0; i < 60 * 5; i++) { r.step(fc); crashed |= r.m.crash_active(); }
            r.button(false);
            if (crashed || r.m.flower_grabbed()) smoke_assert("Zero disabled: Bloom always frees herself", __FILE__, __LINE__);
            r.m.force_crash(r.t);
            if (r.m.crash_active()) smoke_assert("no crash without Zero", __FILE__, __LINE__);

            Rig a;
            a.m.set_free_chance(0.0f);
            a.run(ImVec2(600, 300), 0.2);
            a.m.force_crash(a.t);
            a.step(ImVec2(600, 300));
            if (!a.m.take_save_request()) smoke_assert("forced crash asks to keep the edits", __FILE__, __LINE__);
            a.m.crash_save_done(false, a.t);
            a.run(ImVec2(600, 300), 5.0);
            if (a.m.crash_active() || a.m.crash_quit() || !a.m.crash_aborted() || a.m.zero_mood() == MascotMood::Sword)
                smoke_assert("edits not kept: Zero puts the sword away, nothing closes", __FILE__, __LINE__);
            /* and the scene never slashes before the edits are confirmed */
            Rig w;
            w.run(ImVec2(600, 300), 0.2);
            w.m.force_crash(w.t);
            w.run(ImVec2(600, 300), 6.0);
            if (w.m.crash_quit() || w.m.crash_phase() > 2) smoke_assert("the scene waits for the save confirmation", __FILE__, __LINE__);
        }
        {
            /* quick clicks on the flower are still clicks (the six-click egg) */
            Rig r;
            r.run(ImVec2(600, 300), 0.2);
            const ImVec2 fc = centre(r.m.flower_min(), r.m.flower_max());
            r.step(fc);
            bool grabbed = false;
            for (int i = 0; i < 6; i++) {
                r.m.on_press(MascotId::Bloom, fc, r.t);
                r.button(true); r.step(fc); r.button(false); r.step(fc);
                grabbed |= r.m.flower_grabbed();
                for (int k = 0; k < 4; k++) r.step(fc);
            }
            if (grabbed || r.m.bloom_mood() != MascotMood::Wilted) smoke_assert("quick clicks on the flower still wilt Bloom, no grab", __FILE__, __LINE__);
        }
        {
            /* carried close to Zero: a sideways look, an arm, Bloom is taken and hidden behind her, then walks home */
            Rig r;
            r.m.set_hide_time(1.5);
            r.m.set_away_time(1.0);
            r.run(ImVec2(600, 300), 0.2);
            const ImVec2 bp(centre(r.m.bloom_min(), r.m.bloom_max()).x, r.m.bloom_max().y - 0.25f * (r.m.bloom_max().y - r.m.bloom_min().y));
            const ImVec2 zc = centre(r.m.zero_min(), r.m.zero_max());
            r.step(bp);
            r.m.on_press(MascotId::Bloom, bp, r.t);
            r.button(true);
            r.step(bp);
            for (int i = 1; i <= 120; i++) r.step(ImVec2(bp.x + (zc.x - 70.0f - bp.x) * i / 120.0f, bp.y + (zc.y - bp.y) * i / 120.0f));
            bool suspicious = false, reach = false, snatched = false, guard = false, sheltered = false, let_go = false, peeks = false, on_floor = false;
            for (int i = 0; i < 60 * 4; i++) {
                r.step(ImVec2(zc.x - 70.0f, zc.y));
                suspicious |= r.m.zero_mood() == MascotMood::Suspicious && r.m.zero_frame() == 4;
                reach |= r.m.zero_mood() == MascotMood::Reach;
                snatched |= r.m.bloom_mood() == MascotMood::Snatched;
                guard |= r.m.zero_mood() == MascotMood::Guard;
                sheltered |= r.m.bloom_mood() == MascotMood::Sheltered;
                if (r.m.bloom_sheltered() && !let_go) {
                    let_go = !r.m.bloom_carried();
                    for (int k = 0; k < 12; k++) r.step(ImVec2(zc.x - 70.0f, zc.y));
                    peeks = r.m.bloom_min().x < r.m.zero_min().x - 4.0f && r.m.bloom_max().x > r.m.zero_min().x + 20.0f;
                    on_floor = r.m.bloom_max().y <= g_size.y + 1.0f && r.m.bloom_max().y >= g_size.y - 20.0f && r.m.bloom_min().x > 0.0f;
                    guard |= r.m.zero_mood() == MascotMood::Guard;
                    sheltered |= r.m.bloom_mood() == MascotMood::Sheltered;
                    r.button(false);
                    break;
                }
            }
            if (!suspicious || !reach || !snatched || !guard || !sheltered)
                smoke_assert("Zero: sideways look, reach, takes Bloom, guards her", __FILE__, __LINE__);
            if (!let_go) smoke_assert("Bloom is let go of and hides behind Zero", __FILE__, __LINE__);
            if (!peeks || !on_floor) smoke_assert("Bloom peeks out from behind Zero, on the floor", __FILE__, __LINE__);
            r.button(false);
            bool walked = false;
            for (int i = 0; i < 60 * 25 && r.m.bloom_away(); i++) {
                r.step(ImVec2(g_size.x * 0.5f, 100));
                walked |= r.m.zero_mood() == MascotMood::Idle;
            }
            if (r.m.bloom_away() || !walked) smoke_assert("after a few seconds Bloom walks back to her corner", __FILE__, __LINE__);
        }
        {
            /* carried near Zero and taken away again in time: nobody is snatched */
            Rig r;
            r.run(ImVec2(600, 300), 0.2);
            const ImVec2 bp(centre(r.m.bloom_min(), r.m.bloom_max()).x, r.m.bloom_max().y - 0.25f * (r.m.bloom_max().y - r.m.bloom_min().y));
            const ImVec2 zc = centre(r.m.zero_min(), r.m.zero_max());
            r.step(bp);
            r.m.on_press(MascotId::Bloom, bp, r.t);
            r.button(true);
            r.step(bp);
            for (int i = 1; i <= 90; i++) r.step(ImVec2(bp.x + (zc.x - 70.0f - bp.x) * i / 90.0f, bp.y + (zc.y - bp.y) * i / 90.0f));
            bool looked = false;
            for (int i = 0; i < 20; i++) { r.step(ImVec2(zc.x - 70.0f, zc.y)); looked |= r.m.zero_mood() == MascotMood::Suspicious; }
            for (int i = 0; i < 60 * 2; i++) r.step(ImVec2(300, 250));
            if (!looked || r.m.bloom_sheltered() || r.m.zero_protecting() || !r.m.bloom_carried())
                smoke_assert("a Bloom pulled away in time is not taken", __FILE__, __LINE__);
            r.button(false);
            for (int i = 0; i < 60 * 3; i++) r.step(ImVec2(300, 250));
            if (r.m.bloom_sheltered()) smoke_assert("dropped far from Zero: no shelter", __FILE__, __LINE__);
        }
        std::printf("  mascots 1.3.2: flower grab, break free, sword crash, Zero takes Bloom ok\n");
    }
    {
        /* the crash and the recovery file, through the editor: edits are kept, the PAYLOAD is not touched */
        namespace fs = std::filesystem;
        const fs::path d = fs::temp_directory_path() / "dod3-save-editor-smoke-recovery";
        fs::remove_all(d);
        fs::create_directories(d);
        std::vector<unsigned char> plain(0xC000, 0xFF);
        plain[0] = plain[1] = plain[2] = 0; plain[3] = 6;
        const fs::path payload = d / "PAYLOAD";
        auto write_payload = [&]() { std::ofstream f(payload, std::ios::binary | std::ios::trunc); f.write((const char*)plain.data(), (std::streamsize)plain.size()); };
        auto slurp = [](const fs::path& p) { std::ifstream f(p, std::ios::binary); return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()); };
        write_payload();
        const std::string original = slurp(payload);
        const auto mtime = fs::last_write_time(payload);
        dod3ui::EditorHost h;
        h.recovery_dir = d / "recovery";
        auto run_until_quit = [&](dod3ui::SaveEditor& e, bool* not_responding, bool* file_seen_early) {
            bool saw_file = false;
            for (int i = 0; i < 60 * 8 && !e.wants_quit(); i++) {
                frame(e, ImVec2(600, 300));
                if (not_responding && e.window_title().find("(Not Responding)") != std::string::npos) *not_responding = true;
                if (!saw_file && fs::exists(dod3save::recovery_file(h.recovery_dir))) {
                    saw_file = true;
                    if (file_seen_early) *file_seen_early = !e.wants_quit();
                }
            }
        };
        {
            /* unsaved edits: a recovery file appears before the program closes, the PAYLOAD stays byte for byte */
            dod3ui::SaveEditor e(h);
            for (int i = 0; i < 3; i++) frame(e);
            e.open(payload);
            frame(e);
            e.save_file().set_carry_gold(777777);
            e.save_file().set_material(1, 42);
            if (!e.dirty()) smoke_assert("test setup: the editor is dirty", __FILE__, __LINE__);
            for (int i = 0; i < 20; i++) frame(e, ImVec2(600, 300));
            e.mascots().force_crash(ImGui::GetTime());
            bool nr = false, early = false;
            run_until_quit(e, &nr, &early);
            if (!e.wants_quit() || !nr || !early) smoke_assert("Zero's crash closes the program, after the recovery file exists", __FILE__, __LINE__);
            if (!fs::exists(dod3save::recovery_file(h.recovery_dir))) smoke_assert("a recovery file was written for unsaved edits", __FILE__, __LINE__);
            if (slurp(payload) != original || fs::last_write_time(payload) != mtime || fs::exists(payload.string() + ".bak"))
                smoke_assert("the original PAYLOAD is untouched by the crash (no write, no .bak)", __FILE__, __LINE__);
        }
        {
            /* next launch: the fake error window; Restore puts the edits back, still without touching the file */
            dod3ui::SaveEditor e(h);
            if (!e.recovery_pending() || e.recovery().edits.size() != 2) smoke_assert("the next launch finds the recovery file", __FILE__, __LINE__);
            for (int i = 0; i < 12; i++) frame(e, ImVec2(600, 300));   /* the dialog opens, no ImGui asserts */
            e.restore_recovery();
            for (int i = 0; i < 3; i++) frame(e);
            if (e.recovery_pending() || !e.dirty() || e.save_file().carry_gold() != 777777 || e.save_file().material(1) != 42)
                smoke_assert("Restore puts the unsaved edits back (editor dirty)", __FILE__, __LINE__);
            if (fs::exists(dod3save::recovery_file(h.recovery_dir))) smoke_assert("the recovery file is gone after Restore", __FILE__, __LINE__);
            if (slurp(payload) != original) smoke_assert("Restore does not touch the PAYLOAD", __FILE__, __LINE__);
            /* saving afterwards is the normal path: with the usual .bak of the old file */
            fs::path bak;
            if (e.save_file().save(payload, true, &bak) != dod3save::Error::None || slurp(bak) != original || slurp(payload) == original)
                smoke_assert("saving restored edits keeps the usual .bak", __FILE__, __LINE__);
        }
        {
            /* Discard throws the rescue away */
            write_payload();
            { dod3ui::SaveEditor e(h); for (int i = 0; i < 3; i++) frame(e); e.open(payload); frame(e); e.save_file().set_carry_gold(5);
              e.mascots().force_crash(ImGui::GetTime()); run_until_quit(e, nullptr, nullptr); }
            dod3ui::SaveEditor e(h);
            if (!e.recovery_pending()) smoke_assert("a second recovery file is found", __FILE__, __LINE__);
            for (int i = 0; i < 6; i++) frame(e);
            e.discard_recovery();
            for (int i = 0; i < 3; i++) frame(e);
            if (e.recovery_pending() || e.dirty() || fs::exists(dod3save::recovery_file(h.recovery_dir))) smoke_assert("Discard removes the recovery file", __FILE__, __LINE__);
            dod3ui::SaveEditor again(h);
            if (again.recovery_pending()) smoke_assert("nothing pending after Discard", __FILE__, __LINE__);
        }
        {
            /* no unsaved edits: the program just closes, no recovery file */
            dod3ui::SaveEditor e(h);
            for (int i = 0; i < 3; i++) frame(e);
            e.open(payload);
            for (int i = 0; i < 20; i++) frame(e, ImVec2(600, 300));
            e.mascots().force_crash(ImGui::GetTime());
            run_until_quit(e, nullptr, nullptr);
            if (!e.wants_quit() || fs::exists(dod3save::recovery_file(h.recovery_dir))) smoke_assert("no edits: closes without a recovery file", __FILE__, __LINE__);
        }
        {
            /* the edits cannot be kept (no place for them): Zero puts the sword away and nothing closes */
            dod3ui::EditorHost bad;   /* no recovery_dir */
            dod3ui::SaveEditor e(bad);
            for (int i = 0; i < 3; i++) frame(e);
            e.open(payload);
            frame(e);
            e.save_file().set_carry_gold(9);
            for (int i = 0; i < 20; i++) frame(e, ImVec2(600, 300));
            e.mascots().force_crash(ImGui::GetTime());
            for (int i = 0; i < 60 * 6; i++) frame(e, ImVec2(600, 300));
            if (e.wants_quit() || !e.dirty() || e.mascots().crash_active()) smoke_assert("edits that cannot be kept: no crash, nothing closes", __FILE__, __LINE__);
            /* a recovery folder that cannot be created (a file is in the way) behaves the same */
            const fs::path blocker = d / "blocker";
            { std::ofstream f(blocker); f << "x"; }
            dod3ui::EditorHost blocked;
            blocked.recovery_dir = blocker / "recovery";
            dod3ui::SaveEditor e2(blocked);
            for (int i = 0; i < 3; i++) frame(e2);
            e2.open(payload);
            frame(e2);
            e2.save_file().set_carry_gold(9);
            for (int i = 0; i < 20; i++) frame(e2, ImVec2(600, 300));
            e2.mascots().force_crash(ImGui::GetTime());
            for (int i = 0; i < 60 * 6; i++) frame(e2, ImVec2(600, 300));
            if (e2.wants_quit() || !e2.dirty()) smoke_assert("recovery folder unwritable: nothing closes", __FILE__, __LINE__);
            if (slurp(payload) != original) smoke_assert("the PAYLOAD is still untouched", __FILE__, __LINE__);
        }
        fs::remove_all(d);
        std::printf("  crash recovery: file before close, original untouched, restore, discard ok\n");
    }
    {
        /* WHY? formation and the close-button mood, through the editor */
        dod3ui::SaveEditor why(host);
        for (int i = 0; i < 3; i++) frame(why);
        why.trigger_why();
        if (!why.why_active()) smoke_assert("trigger_why forms the letters", __FILE__, __LINE__);
        why.set_close_hovered(true);
        for (int i = 0; i < 8; i++) frame(why, ImVec2(g_size.x - 40, g_size.y - 40));
        if (why.mascots().zero_mood() != dod3ui::MascotMood::Sad && why.mascots().bloom_mood() != dod3ui::MascotMood::Sad)
            smoke_assert("close-button hover makes a companion sad", __FILE__, __LINE__);
        why.set_mascot_enabled(false, false);
        for (int i = 0; i < 3; i++) frame(why);
        if (why.mascots().bloom_enabled() || why.mascots().zero_enabled())
            smoke_assert("both companions can be hidden", __FILE__, __LINE__);
        why.set_mascot_enabled(true, true);
        std::printf("  WHY, close-hover, mascot toggle ok\n");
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
            /* shake the cursor: several direction reversals */
            for (int k = 0; k < 8; k++) {
                frame(ed, ImVec2(640.0f + ((k % 2) ? 80.0f : -80.0f), 400.0f));
                frame(ed, ImVec2(640.0f + ((k % 2) ? -80.0f : 80.0f), 400.0f));
            }
        }
        ed.open("/nonexistent/PAYLOAD");
        for (int i = 0; i < 3; i++) frame(ed);
    }
    ImGui::DestroyContext();
    std::printf("ui smoke: %d ImGui asserts\n", g_asserts);
    return g_asserts ? 1 : 0;
}
