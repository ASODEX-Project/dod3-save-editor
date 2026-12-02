/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 * mascot.cpp -- see mascot.h.
 */
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "stb_image.h"

#include "mascot.h"
#include "ui_theme.h"
#include "mascot_sprites.h"

#include "imgui_internal.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace dod3ui {

namespace {

constexpr float kPi = 3.14159265f;

/* frame order in the atlases (see tools/cut_sprites.py) */
enum Frame { FCalm, FSmile, FCat, FTongue, FAngry, FKick, FSad, FScared, FDead, FPlea, FDizzy,
             FCheer, FSmileNF, FCatNF, FFeet, FPupCalm, FPupScared, FAngryNF, FScaredNF };   /* Bloom only, from FCheer on */

const float kEyesCalm[2][6] = DOD3SE_BLOOM_EYES_CALM;       /* x0 y0 x1 y1 max-shift-x max-shift-y, in frame px */
const float kEyesScared[2][6] = DOD3SE_BLOOM_EYES_SCARED;
const float kFlower[4] = DOD3SE_BLOOM_FLOWER;                  /* x0 y0 x1 y1 of her flower and stem, in frame px */

struct Sheet {
    ImTextureData* tex = nullptr;
    int fw = 0, fh = 0, frames = 0;
    float ax = 0.5f;
    ImVec4 box[24];   /* opaque bounds of each frame, in frame pixels */
};

Sheet g_zero, g_bloom, g_zero_px, g_bloom_px;
bool g_loaded = false;

ImTextureData* make_texture(const unsigned char* png, int size, int& w, int& h, unsigned char** keep)
{
    int n = 0;
    unsigned char* pix = stbi_load_from_memory(png, size, &w, &h, &n, 4);
    if (!pix) return nullptr;
    ImTextureData* t = IM_NEW(ImTextureData)();
    t->Create(ImTextureFormat_RGBA32, w, h);
    t->UseColors = true;
    std::memcpy(t->GetPixels(), pix, (size_t)w * (size_t)h * 4);
    ImGui::RegisterUserTexture(t);
    if (keep) *keep = pix;
    else stbi_image_free(pix);
    return t;
}

void load_sheet(Sheet& s, const unsigned char* png, int size, int fw, int fh, int frames, float ax)
{
    int w = 0, h = 0;
    unsigned char* pix = nullptr;
    s.tex = make_texture(png, size, w, h, &pix);
    s.fw = fw > 0 ? fw : w;
    s.fh = fh > 0 ? fh : h;
    s.frames = frames;
    s.ax = ax;
    if (!pix) return;
    for (int f = 0; f < frames && f < 24; f++) {
        int x0 = s.fw, y0 = s.fh, x1 = 0, y1 = 0;
        for (int y = 0; y < s.fh && y < h; y++)
            for (int x = 0; x < s.fw; x++) {
                const int gx = f * s.fw + x;
                if (gx >= w) continue;
                if (pix[((size_t)y * w + gx) * 4 + 3] > 96) {
                    x0 = std::min(x0, x); y0 = std::min(y0, y);
                    x1 = std::max(x1, x + 1); y1 = std::max(y1, y + 1);
                }
            }
        if (x1 <= x0) { x0 = 0; y0 = 0; x1 = s.fw; y1 = s.fh; }
        s.box[f] = ImVec4((float)x0, (float)y0, (float)x1, (float)y1);
    }
    stbi_image_free(pix);
}

void ensure_textures()
{
    if (g_loaded || !ImGui::GetCurrentContext()) return;
    g_loaded = true;
    load_sheet(g_zero, kZeroAtlasPng, (int)sizeof(kZeroAtlasPng), DOD3SE_ZERO_FRAME_W, DOD3SE_ZERO_FRAME_H, DOD3SE_ZERO_FRAMES,
               DOD3SE_ZERO_ANCHOR_X);
    load_sheet(g_bloom, kBloomAtlasPng, (int)sizeof(kBloomAtlasPng), DOD3SE_BLOOM_FRAME_W, DOD3SE_BLOOM_FRAME_H, DOD3SE_BLOOM_FRAMES,
               DOD3SE_BLOOM_ANCHOR_X);
    load_sheet(g_zero_px, kZeroPixelPng, (int)sizeof(kZeroPixelPng), 0, 0, 1, 0.5f);
    load_sheet(g_bloom_px, kBloomPixelPng, (int)sizeof(kBloomPixelPng), 0, 0, 1, 0.5f);
}

float S(float v) { return v * theme::dpi(); }

bool valid_mouse(ImVec2 m) { return m.x > -1e5f && m.y > -1e5f; }

bool over_box(ImVec2 m, ImVec2 a, ImVec2 b)
{
    return valid_mouse(m) && m.x >= a.x && m.x <= b.x && m.y >= a.y && m.y <= b.y;
}

ImU32 with_alpha(ImU32 c, float a)
{
    const int na = (int)(((c >> IM_COL32_A_SHIFT) & 0xFF) * std::clamp(a, 0.0f, 1.0f));
    return (c & ~IM_COL32_A_MASK) | ((ImU32)na << IM_COL32_A_SHIFT);
}

float ease_out(float t) { return 1.0f - (1.0f - t) * (1.0f - t); }

ImVec2 rot(ImVec2 p, ImVec2 pivot, float a)
{
    const float c = std::cos(a), s = std::sin(a);
    const float x = p.x - pivot.x, y = p.y - pivot.y;
    return ImVec2(pivot.x + x * c - y * s, pivot.y + x * s + y * c);
}

/* Maps frame pixels to the screen: the frame's anchor (head centre x, canvas bottom) sits at
 * `feet`; `angle` tilts it around `pivot`; `flip` mirrors it; `sy` squashes it. */
struct Xf {
    const Sheet* sh;
    ImVec2 feet;
    float scale, angle, sy;
    bool flip;
    ImVec2 pivot;
    ImVec2 map(float px, float py) const
    {
        const float fw = (float)sh->fw, fh = (float)sh->fh;
        const float axf = flip ? 1.0f - sh->ax : sh->ax;
        const float pm = flip ? fw - px : px;
        return rot(ImVec2(feet.x + (pm - axf * fw) * scale, feet.y - (fh - py) * scale * sy), pivot, angle);
    }
};

Xf make_xf(const Sheet& sh, ImVec2 feet, float scale, float angle = 0.0f, bool flip = false, float sy = 1.0f,
           ImVec2 pivot = ImVec2(-1e9f, 0))
{
    if (pivot.x < -1e8f) pivot = feet;
    return Xf{ &sh, feet, scale, angle, sy, flip, pivot };
}

/* A rectangle (frame pixels) of one frame, shifted by (dx, dy) frame pixels. */
void draw_sub(ImDrawList* dl, const Xf& xf, int frame, float x0, float y0, float x1, float y1, float dx = 0.0f, float dy = 0.0f,
              float alpha = 1.0f)
{
    const Sheet& sh = *xf.sh;
    if (!sh.tex || alpha <= 0.003f) return;
    const float W = (float)sh.fw * sh.frames, H = (float)sh.fh, ox = (float)(frame * sh.fw);
    const ImU32 col = IM_COL32(255, 255, 255, (int)(255 * std::clamp(alpha, 0.0f, 1.0f)));
    dl->AddImageQuad(sh.tex->GetTexRef(), xf.map(x0 + dx, y0 + dy), xf.map(x1 + dx, y0 + dy), xf.map(x1 + dx, y1 + dy),
                     xf.map(x0 + dx, y1 + dy), ImVec2((ox + x0) / W, y0 / H), ImVec2((ox + x1) / W, y0 / H),
                     ImVec2((ox + x1) / W, y1 / H), ImVec2((ox + x0) / W, y1 / H), col);
}

void draw_frame(ImDrawList* dl, const Xf& xf, int frame, float alpha = 1.0f)
{
    draw_sub(dl, xf, frame, 0, 0, (float)xf.sh->fw, (float)xf.sh->fh, 0, 0, alpha);
}

void draw_frame(ImDrawList* dl, const Sheet& sh, int frame, ImVec2 feet, float scale, float angle = 0.0f, bool flip = false,
                float alpha = 1.0f, float sy = 1.0f, ImVec2 pivot = ImVec2(-1e9f, 0))
{
    draw_frame(dl, make_xf(sh, feet, scale, angle, flip, sy, pivot), frame, alpha);
}

void heart(ImDrawList* dl, ImVec2 c, float r, ImU32 col)
{
    dl->AddCircleFilled(ImVec2(c.x - r * 0.5f, c.y), r * 0.55f, col, 12);
    dl->AddCircleFilled(ImVec2(c.x + r * 0.5f, c.y), r * 0.55f, col, 12);
    dl->AddTriangleFilled(ImVec2(c.x - r * 1.02f, c.y + r * 0.15f), ImVec2(c.x + r * 1.02f, c.y + r * 0.15f), ImVec2(c.x, c.y + r * 1.15f),
                          col);
}

void sparkle(ImDrawList* dl, ImVec2 c, float r, ImU32 col)
{
    dl->AddQuadFilled(ImVec2(c.x, c.y - r), ImVec2(c.x + r * 0.28f, c.y), ImVec2(c.x, c.y + r), ImVec2(c.x - r * 0.28f, c.y), col);
    dl->AddQuadFilled(ImVec2(c.x - r, c.y), ImVec2(c.x, c.y - r * 0.28f), ImVec2(c.x + r, c.y), ImVec2(c.x, c.y + r * 0.28f), col);
}

ImVec2 centre_of(ImVec2 a, ImVec2 b) { return ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); }

float dist2d(ImVec2 a, ImVec2 b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)); }

/* the red cross-hatch of an angry cartoon face */
void anger_mark(ImDrawList* dl, ImVec2 c, float r, float alpha = 1.0f)
{
    const ImU32 red = with_alpha(IM_COL32(226, 56, 56, 255), alpha), ink = with_alpha(IM_COL32(20, 8, 10, 255), alpha);
    for (int pass = 0; pass < 2; pass++)
        for (int q = 0; q < 4; q++) {
            const float sx = (q & 1) ? -1.0f : 1.0f, sy = (q & 2) ? -1.0f : 1.0f;
            dl->AddBezierQuadratic(ImVec2(c.x + sx * r * 0.28f, c.y + sy * r), ImVec2(c.x + sx * r * 0.28f, c.y + sy * r * 0.28f),
                                   ImVec2(c.x + sx * r, c.y + sy * r * 0.28f), pass ? red : ink,
                                   pass ? std::max(1.6f, r * 0.2f) : std::max(3.2f, r * 0.42f));
        }
}

/* A small sword in the sprites' style: steel blade, gold guard, dark grip, black outlines.
 * `hand` is where it is held, `ang` the direction of the blade (screen radians, 0 = right, -pi/2 = up). */
void draw_sword(ImDrawList* dl, ImVec2 hand, float ang, float L, float alpha = 1.0f)
{
    if (alpha <= 0.003f) return;
    const float c = std::cos(ang), s = std::sin(ang);
    auto P = [&](float u, float v) { return ImVec2(hand.x + (u * c - v * s) * L, hand.y + (u * s + v * c) * L); };
    const float ol = std::max(1.7f, L * 0.034f);
    const ImU32 ink = with_alpha(IM_COL32(10, 10, 12, 255), alpha);
    const ImU32 steel = with_alpha(IM_COL32(232, 236, 245, 255), alpha), edge = with_alpha(IM_COL32(150, 158, 178, 255), alpha);
    const ImU32 gold = with_alpha(IM_COL32(222, 176, 72, 255), alpha), grip = with_alpha(IM_COL32(58, 46, 52, 255), alpha);
    const float w = 0.062f;
    const ImVec2 blade[5] = { P(0.10f, -w), P(0.86f, -w * 0.78f), P(1.0f, 0.0f), P(0.86f, w * 0.78f), P(0.10f, w) };
    const ImVec2 gr[4] = { P(-0.20f, -0.034f), P(0.07f, -0.034f), P(0.07f, 0.034f), P(-0.20f, 0.034f) };
    const ImVec2 gd[4] = { P(0.055f, -0.17f), P(0.125f, -0.17f), P(0.125f, 0.17f), P(0.055f, 0.17f) };
    dl->AddConvexPolyFilled(gr, 4, grip);
    dl->AddPolyline(gr, 4, ink, ol, ImDrawFlags_Closed);
    dl->AddCircleFilled(P(-0.225f, 0.0f), L * 0.052f, gold, 12);
    dl->AddCircle(P(-0.225f, 0.0f), L * 0.052f, ink, 12, ol);
    dl->AddConvexPolyFilled(blade, 5, steel);
    dl->AddLine(P(0.14f, 0.0f), P(0.93f, 0.0f), edge, std::max(1.2f, ol * 0.6f));
    dl->AddPolyline(blade, 5, ink, ol, ImDrawFlags_Closed);
    dl->AddConvexPolyFilled(gd, 4, gold);
    dl->AddPolyline(gd, 4, ink, ol, ImDrawFlags_Closed);
}

/* Zero's code-drawn arm: a dark tube with a black outline and a grey hand, like the leg of her kick frame. */
void draw_arm(ImDrawList* dl, ImVec2 a, ImVec2 b, float th, float alpha = 1.0f)
{
    const float o = std::max(1.5f, th * 0.15f);
    const ImU32 ink = with_alpha(IM_COL32(8, 8, 10, 255), alpha), fill = with_alpha(IM_COL32(40, 38, 46, 255), alpha);
    const ImU32 palm = with_alpha(IM_COL32(143, 144, 147, 255), alpha);
    dl->AddLine(a, b, ink, th + 2 * o);
    dl->AddCircleFilled(a, th * 0.5f + o, ink, 14);
    dl->AddLine(a, b, fill, th);
    dl->AddCircleFilled(a, th * 0.5f, fill, 14);
    dl->AddCircleFilled(b, th * 0.5f + o + 1.0f, ink, 16);
    dl->AddCircleFilled(b, th * 0.5f + 1.0f, palm, 16);
}

}   // namespace

/* ---------------------------------------------------------------- state */

float Mascots::rnd()
{
    rng_ = rng_ * 1664525u + 1013904223u;
    return (float)((rng_ >> 8) & 0xFFFF) / 65535.0f;
}

void Mascots::set_enabled(bool bloom, bool zero)
{
    bloom_on_ = bloom;
    zero_on_ = zero;
    if (!zero) {   /* no Zero: no sword, no rescue */
        crash_ = Crash{};
        snatch_ = Snatch{};
        if (carry_.s == Carry::Hiding || carry_.s == Carry::Snatched) carry_.s = Carry::Walking;
    }
}

namespace {
/* display height of one frame canvas; Zero sets the size, Bloom is a bit smaller */
float zero_canvas_h(float vp_w, float vp_h)
{
    float h = std::clamp(vp_h * 0.22f, S(124), S(240));
    h = std::min(h, vp_w * 0.20f * (float)DOD3SE_ZERO_FRAME_H / (float)DOD3SE_ZERO_FRAME_W);
    return h;
}
constexpr float kBloomRatio = 0.86f;
}   // namespace

float Mascots::reserved_bottom() const
{
    if (!bloom_on_ && !zero_on_) return 0.0f;
    const float h = zero_canvas_h(1e9f, last_vp_h_);
    return std::max(S(56), h * 0.55f);
}

float Mascots::left_extent() const
{
    if (!bloom_on_ || carry_.s != Carry::Home) return 0.0f;
    return std::max(S(72), b_.hit_max.x - b_.hit_min.x + S(20));
}

float Mascots::right_extent(double now) const
{
    if (!zero_on_ || zero_gone(now)) return 0.0f;
    return std::max(S(88), z_.hit_max.x - z_.hit_min.x + S(20));
}

bool Mascots::zero_biting(double now) const
{
    return bite_start_ >= 0.0 && now - bite_start_ < kBiteTime;
}

bool Mascots::zero_gone(double now) const
{
    return bite_start_ >= 0.0 && now - bite_start_ >= kBiteTime;
}

void Mascots::bite(double now)
{
    if (bite_start_ < 0.0) bite_start_ = now;
}

void Mascots::on_value_edited(double now) { edit_at_ = now; }
void Mascots::on_saved(double now) { save_at_ = now; }
void Mascots::on_shake(double now)
{
    if (bloom_on_ && now - dizzy_at_ > 3.0) dizzy_at_ = now;
}

void Mascots::on_click(MascotId who, double now)
{
    Pal& p = who == MascotId::Zero ? z_ : b_;
    if (who == MascotId::Zero && (zero_biting(now) || zero_gone(now))) return;
    if (p.egg_at >= 0.0 && now - p.egg_at < (who == MascotId::Zero ? kGlitchTime : kWiltTime)) return;
    if (now - p.click_at > 0.5) p.clicks = 0;
    p.clicks++;
    p.click_at = now;
    p.bob = 1.0f;
    if (p.clicks >= 6) {
        p.clicks = 0;
        p.egg_at = now;
        const int i = who == MascotId::Zero ? 1 : 0;
        puff_at_[i] = now;
        puff_pos_[i] = ImVec2((p.hit_min.x + p.hit_max.x) * 0.5f, (p.hit_min.y + p.hit_max.y) * 0.55f);
    }
}

void Mascots::on_press(MascotId who, ImVec2 mouse, double now)
{
    const Pal& p = who == MascotId::Zero ? z_ : b_;
    if (!p.visible || press_.on) return;
    if (p.egg_at >= 0.0 && now - p.egg_at < (who == MascotId::Zero ? kGlitchTime : kWiltTime)) {
        press_ = Press{ true, true, false, who, mouse, -1e9 };   /* swallowed: no click, no drag, during an egg */
        return;
    }
    /* the flower and stem are a separate handle, except while she hides behind Zero */
    const bool flower = who == MascotId::Bloom && carry_.s != Carry::Hiding && over_box(mouse, flower_min_, flower_max_);
    press_ = Press{ true, false, flower, who, mouse, now };
    last_input_ = now;
}

bool Mascots::zero_available(double now) const
{
    if (!zero_on_ || zero_biting(now) || zero_gone(now) || crash_.on) return false;
    if (z_.egg_at >= 0.0 && now - z_.egg_at < kGlitchTime) return false;
    return z_.mood != MascotMood::Angry && z_.mood != MascotMood::Kick && z_.mood != MascotMood::Hidden;
}

bool Mascots::bloom_grabbable(double now) const
{
    if (!bloom_on_ || zero_biting(now) || crash_.on) return false;
    if (b_.egg_at >= 0.0 && now - b_.egg_at < kWiltTime) return false;
    return carry_.s != Carry::Snatched && carry_.s != Carry::Pulled;
}

void Mascots::start_refuse(ImVec2 mouse, double now)
{
    (void)mouse;
    if (!zero_on_ || zero_biting(now) || zero_gone(now) || (z_.egg_at >= 0.0 && now - z_.egg_at < kGlitchTime)) return;
    if (z_.mood == MascotMood::Angry || z_.mood == MascotMood::Kick || z_.mood == MascotMood::Hidden) return;
    if (crash_.on || snatch_.on || carry_.s == Carry::Hiding) return;
    z_.mood = MascotMood::Angry;
    z_.mood_at = now;
    z_.seq_angry = 0.3f;
    z_.seq_kicks = 2 + (rnd() < 0.45f ? 1 : 0);
    z_.seq_hide = false;
    z_.kick_idx = -1;
}

/* Bloom is held by her flower: she hangs there, struggling. Either she breaks free by herself soon,
 * or Zero steps in (and then there is no Zero to break free for). */
void Mascots::begin_pull(ImVec2 mouse, double now)
{
    const ImVec2 cur = carry_.s == Carry::Home ? b_.home : carry_.pos;
    carry_.s = Carry::Pulled;
    carry_.pos = cur;
    const ImVec2 at = valid_mouse(mouse) ? mouse : press_.at;
    carry_.grab = ImVec2(cur.x - at.x, cur.y - at.y);
    carry_.vel = ImVec2(0, 0);
    carry_.meter = 0.0f;
    carry_.face = 0;
    carry_.lift = 0.0f;
    snatch_ = Snatch{};
    pull_.t0 = now;
    const bool free = !zero_available(now) || rnd() < free_chance_;
    pull_.free_at = free ? now + 1.0 + rnd() : -1.0;
    pull_.zero_at = free ? -1.0 : now + 2.2 + rnd() * 0.8;
}

void Mascots::break_free(ImVec2 mouse, double now)
{
    const float ch = g_bloom.fh * b_.scale;
    const float away = (!valid_mouse(mouse) || b_.feet.x >= mouse.x) ? 1.0f : -1.0f;
    pop_at_ = now;
    pop_pos_ = ImVec2(b_.feet.x, b_.feet.y - ch * 0.80f - carry_.lift * ch * 0.10f);
    carry_.s = Carry::Falling;
    carry_.vy = -ch * 3.0f;
    carry_.vel = ImVec2(away * ch * 5.0f, 0.0f);
    carry_.bounces = 0;
    carry_.face = 3;
    offended_until_ = now + 3.5;
    press_.moved = true;   /* the button may still be down: that is not a click */
}

void Mascots::start_crash(double now)
{
    crash_ = Crash{};
    crash_.on = true;
    crash_.t0 = now;
    crash_.save_pending = true;
    if (carry_.s == Carry::Pulled) {   /* Zero takes Bloom out of the grip first */
        carry_.s = Carry::Falling;
        carry_.vy = 0.0f;
        carry_.vel = ImVec2(0, 0);
        carry_.bounces = 0;
        carry_.face = 1;
    }
    press_.moved = true;
}

void Mascots::force_crash(double now)
{
    if (zero_on_ && !crash_.on) start_crash(now);
}

bool Mascots::take_save_request()
{
    const bool r = crash_.on && crash_.save_pending;
    if (r) crash_.save_pending = false;
    return r;
}

void Mascots::crash_save_done(bool ok, double now)
{
    (void)now;
    if (!crash_.on) return;
    crash_.resolved = true;
    crash_.ok = ok;
    if (!ok) {   /* the edits could not be kept: nothing is cut, Zero puts the sword away */
        crash_.aborted = true;
        crash_.on = false;
        crash_.quit = false;
        z_.mood = MascotMood::Idle;
    }
}

int Mascots::crash_phase() const
{
    if (!crash_.on) return 0;
    const double t = last_now_ - crash_.t0;
    if (t < 0.9) return 1;
    if (t < 1.75) return 2;
    if (t < 2.03) return 3;
    if (t < 2.48) return 4;
    return 5;
}

void Mascots::update_crash(double now)
{
    last_now_ = now;
    if (!crash_.on) return;
    if (now - crash_.t0 >= kCrashLength) crash_.quit = true;
    /* the slash waits until the edits are safe */
    if (!crash_.resolved && now - crash_.t0 > 1.7) crash_.t0 = now - 1.7;
}

ImVec2 Mascots::window_shake(double now) const
{
    if (!crash_.on) return ImVec2(0, 0);
    const double t = now - crash_.t0;
    float amp = 0.0f;
    if (t >= 1.88 && t < 2.5) amp = 9.0f * (float)(1.0 - (t - 1.88) / 0.62);
    else if (t >= 2.5 && t < 3.4) amp = 3.0f;
    if (amp <= 0.0f) return ImVec2(0, 0);
    return ImVec2(std::sin((float)t * 83.0f) * amp, std::cos((float)t * 71.0f) * amp * 0.6f);
}

float Mascots::glitch_amount(double now) const
{
    if (!crash_.on) return 0.0f;
    const double t = now - crash_.t0;
    if (t >= 2.03 && t < 2.15) return 0.35f;                      /* the hit */
    if (t >= 2.48) return (float)std::min(1.0, 0.35 + (t - 2.48) * 0.9);
    return 0.0f;
}

void Mascots::apply_glitch(ImDrawData* dd, double now) const
{
    const float g = glitch_amount(now);
    if (g <= 0.0f || !dd) return;
    unsigned seed = (unsigned)(now * 17.0) * 2654435761u + 977u;
    auto r = [&]() {
        seed = seed * 1664525u + 1013904223u;
        return (float)((seed >> 8) & 0xFFFF) / 65535.0f;
    };
    struct Band { float y0, y1, dx; } bands[12];
    const int nb = 3 + (int)(g * 9.0f);
    const float top = vp_min_.y, h = std::max(1.0f, vp_max_.y - vp_min_.y);
    for (int i = 0; i < nb; i++) {
        bands[i].y0 = top + r() * h;
        bands[i].y1 = bands[i].y0 + S(4) + r() * S(10 + 70 * g);
        bands[i].dx = (r() - 0.5f) * 2.0f * S(30 + 90 * g);
    }
    for (int n = 0; n < dd->CmdLists.Size; n++) {
        ImDrawList* l = dd->CmdLists[n];
        for (int i = 0; i < l->VtxBuffer.Size; i++) {
            ImDrawVert& v = l->VtxBuffer.Data[i];
            for (int b = 0; b < nb; b++)
                if (v.pos.y >= bands[b].y0 && v.pos.y < bands[b].y1) {
                    v.pos.x += bands[b].dx;
                    break;
                }
        }
    }
}

void Mascots::update_press(ImVec2 mouse, double now)
{
    if (!press_.on) return;
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        const bool click = !press_.moved && now - press_.t < 0.6;
        if (click) on_click(press_.who, now);
        if (carry_.s == Carry::Held) {   /* let go: she falls */
            carry_.s = Carry::Falling;
            carry_.vy = std::clamp(carry_.vel.y, -S(500), S(700)) * 0.35f;
            carry_.bounces = 0;
            if (carry_.face == 2) dizzy_at_ = now - 1.2;
        } else if (carry_.s == Carry::Pulled) {   /* let go of the flower early: she drops, offended */
            carry_.s = Carry::Falling;
            carry_.vy = 0.0f;
            carry_.bounces = 0;
            carry_.face = 3;
            offended_until_ = now + 2.5;
        }
        press_.on = false;
        return;
    }
    if (press_.moved || !valid_mouse(mouse)) return;
    /* the flower held still for a moment is a grab too */
    if (press_.flower && now - press_.t > 0.22 && bloom_grabbable(now)) {
        press_.moved = true;
        begin_pull(mouse, now);
        return;
    }
    const float dx = mouse.x - press_.at.x, dy = mouse.y - press_.at.y;
    if (dx * dx + dy * dy > S(6) * S(6)) {
        press_.moved = true;
        if (press_.who == MascotId::Zero) {
            start_refuse(mouse, now);
        } else if (bloom_grabbable(now)) {
            if (press_.flower) {
                begin_pull(mouse, now);
            } else {
                const ImVec2 cur = carry_.s == Carry::Home ? b_.home : carry_.pos;
                carry_.s = Carry::Held;
                carry_.pos = cur;
                carry_.grab = ImVec2(cur.x - press_.at.x, cur.y - press_.at.y);
                carry_.vel = ImVec2(0, 0);
                carry_.meter = 0.0f;
                carry_.face = 0;
                carry_.fast_at = -10.0;
                carry_.lift = 0.0f;
                snatch_cd_ = std::max(snatch_cd_, now + 0.5);
            }
        }
    }
}

void Mascots::compute_hit(Pal& p, MascotId who)
{
    const Sheet& sh = who == MascotId::Zero ? g_zero : g_bloom;
    const ImVec4 box = sh.box[FCalm];
    const float ax = sh.ax * sh.fw;
    const float insx = (box.z - box.x) * 0.08f, insy = (box.w - box.y) * 0.05f;
    p.hit_min = ImVec2(p.feet.x + (box.x - ax + insx) * p.scale, p.feet.y - (sh.fh - box.y - insy) * p.scale);
    p.hit_max = ImVec2(p.feet.x + (box.z - ax - insx) * p.scale, p.feet.y - (sh.fh - box.w) * p.scale);
    if (who == MascotId::Bloom) {
        flower_min_ = ImVec2(p.feet.x + (kFlower[0] - ax) * p.scale - S(5), p.feet.y - (sh.fh - kFlower[1]) * p.scale - S(5));
        flower_max_ = ImVec2(p.feet.x + (kFlower[2] - ax) * p.scale + S(5), p.feet.y - (sh.fh - kFlower[3]) * p.scale);
    }
}

/* where Bloom's feet are while she hides behind Zero: half of her peeks out from Zero's left side */
ImVec2 Mascots::shelter_feet() const
{
    const ImVec4 zb = g_zero.box[FCalm], bb = g_bloom.box[FCalm];
    const float zax = g_zero.ax * g_zero.fw, bax = g_bloom.ax * g_bloom.fw;
    const float zero_left = z_.home.x + (zb.x - zax) * z_.scale;
    const float bloom_half = (bb.z - bb.x) * 0.5f * b_.scale;
    const float centre_off = ((bb.x + bb.z) * 0.5f - bax) * b_.scale;   /* her body centre vs her anchor */
    return ImVec2(zero_left + bloom_half * 0.30f - centre_off, b_.home.y);
}

/* Zero notices Bloom being carried to her, gives the user a look, reaches out and takes her. */
void Mascots::update_snatch(ImVec2 mouse, double now)
{
    (void)mouse;
    const ImVec2 zc = centre_of(z_.hit_min, z_.hit_max), bc = centre_of(b_.hit_min, b_.hit_max);
    const float zh = z_.hit_max.y - z_.hit_min.y;
    if (!snatch_.on) {
        if (carry_.s == Carry::Held && now > snatch_cd_ && zero_available(now) && z_.hit_max.x > z_.hit_min.x &&
            z_.mood != MascotMood::Sad && z_.mood != MascotMood::Plead && dist2d(zc, bc) < zh * 0.95f) {
            snatch_ = Snatch{};
            snatch_.on = true;
            snatch_.t0 = now;
        }
        return;
    }
    const double t = now - snatch_.t0;
    const bool cancel = !zero_on_ || zero_biting(now) || zero_gone(now) || crash_.on ||
                        (t < 1.1 && (carry_.s != Carry::Held || dist2d(zc, bc) > zh * 1.55f)) ||
                        (t >= 1.1 && carry_.s != Carry::Snatched && carry_.s != Carry::Held);
    if (cancel) {
        snatch_ = Snatch{};
        snatch_cd_ = now + 2.0;
        return;
    }
    snatch_.reach = t < 0.6 ? 0.0f : t < 1.1 ? ease_out((float)((t - 0.6) / 0.5)) : 1.0f;
    if (t >= 1.1 && carry_.s == Carry::Held) {   /* got her */
        snatch_.from = carry_.pos;
        carry_.s = Carry::Snatched;
        press_.on = false;   /* the grip is Zero's now: the button being down no longer means anything */
        carry_.face = 1;
    }
    if (t >= 1.85 && carry_.s == Carry::Snatched) {   /* she is behind Zero now */
        carry_.s = Carry::Hiding;
        hide_until_ = now + hide_time_;
        snatch_cd_ = now + hide_time_ + 4.0;
        snatch_.on = false;
    }
}

void Mascots::update_carry(ImVec2 mouse, double now)
{
    const float dt = std::min(ImGui::GetIO().DeltaTime, 0.05f);
    if (!bloom_on_) {
        carry_.s = Carry::Home;
        snatch_ = Snatch{};
        press_.on = press_.on && press_.who != MascotId::Bloom;
    }
    const float ch = g_bloom.fh * b_.scale;
    const ImVec4 bb = g_bloom.box[FCalm];
    const float halfw = (bb.z - bb.x) * 0.5f * b_.scale + S(4);
    const float floor_y = b_.home.y;
    auto clampx = [&](float x) { return std::clamp(x, vp_min_.x + halfw, vp_max_.x - halfw); };
    carry_.squash = std::max(0.0f, carry_.squash - dt * 5.0f);
    switch (carry_.s) {
    case Carry::Home: b_.feet = b_.home; return;
    case Carry::Held:
    case Carry::Pulled: {
        if (valid_mouse(mouse)) {
            const ImVec2 target(mouse.x + carry_.grab.x, mouse.y + carry_.grab.y);
            const ImVec2 np(carry_.pos.x + (target.x - carry_.pos.x) * std::min(1.0f, dt * 22.0f),
                            carry_.pos.y + (target.y - carry_.pos.y) * std::min(1.0f, dt * 22.0f));
            if (dt > 1e-4f) {
                const ImVec2 v((np.x - carry_.pos.x) / dt, (np.y - carry_.pos.y) / dt);
                carry_.vel = ImVec2(carry_.vel.x + (v.x - carry_.vel.x) * 0.35f, carry_.vel.y + (v.y - carry_.vel.y) * 0.35f);
            }
            carry_.pos = np;
        }
        carry_.pos.x = clampx(carry_.pos.x);
        carry_.pos.y = std::clamp(carry_.pos.y, vp_min_.y + ch * 0.95f, floor_y);
        carry_.lift = std::min(1.0f, carry_.lift + dt * 7.0f);
        if (carry_.s == Carry::Pulled) {
            /* held by the flower: she breaks free, or Zero steps in */
            if (pull_.free_at > 0.0 && now >= pull_.free_at) break_free(mouse, now);
            else if (pull_.zero_at > 0.0 && now >= pull_.zero_at) {
                if (zero_available(now)) start_crash(now);
                else break_free(mouse, now);
            }
            break;
        }
        /* slow: happy; fast: scared, and if it goes on, dizzy */
        const float fast = S(1100);
        if (mouse_speed_ > fast) {
            carry_.fast_at = now;
            carry_.meter += dt;
        } else carry_.meter = std::max(0.0f, carry_.meter - dt * 0.7f);
        if (carry_.face == 2) {
            if (carry_.meter < 0.15f) carry_.face = 0;
        } else if (carry_.meter > 0.7f) carry_.face = 2;
        else carry_.face = (now - carry_.fast_at < 0.35) ? 1 : 0;
        break;
    }
    case Carry::Falling: {
        carry_.lift = std::max(0.0f, carry_.lift - dt * 6.0f);
        carry_.vy += ch * 9.0f * dt;
        carry_.pos.y += carry_.vy * dt;
        carry_.pos.x = clampx(carry_.pos.x + carry_.vel.x * dt * 0.35f);
        carry_.vel.x *= std::exp(-dt * 6.0f);
        if (carry_.pos.y >= floor_y) {
            carry_.pos.y = floor_y;
            carry_.squash = 1.0f;
            if (carry_.vy > ch * 1.1f && carry_.bounces < 2) {
                carry_.vy = -carry_.vy * 0.36f;
                carry_.bounces++;
            } else {
                carry_.vy = 0.0f;
                carry_.s = Carry::Away;
                carry_.since = now;
            }
        }
        break;
    }
    case Carry::Away:
        carry_.pos.y = floor_y;
        carry_.pos.x = clampx(carry_.pos.x);
        carry_.lift = 0.0f;
        if (b_.hovered || press_.on) carry_.since = now;
        if (now - carry_.since > away_time_ && !b_.hovered) carry_.s = Carry::Walking;
        break;
    case Carry::Walking: {
        carry_.pos.y = floor_y;
        const float dir = b_.home.x - carry_.pos.x, step = ch * 0.8f * dt;
        if (std::fabs(dir) <= step) {
            carry_.pos.x = b_.home.x;
            carry_.s = Carry::Home;
            b_.feet = b_.home;
            return;
        }
        carry_.pos.x += dir > 0 ? step : -step;
        if (b_.hovered || press_.on) { carry_.s = Carry::Away; carry_.since = now; }
        break;
    }
    case Carry::Snatched: {   /* Zero's arm brings her in */
        const float k = std::clamp((float)((now - snatch_.t0 - 1.1) / 0.75), 0.0f, 1.0f);
        const float e = k * k * (3.0f - 2.0f * k);
        const ImVec2 to = shelter_feet();
        carry_.pos = ImVec2(snatch_.from.x + (to.x - snatch_.from.x) * e, snatch_.from.y + (to.y - snatch_.from.y) * e - std::sin(k * kPi) * ch * 0.22f);
        carry_.lift = 0.0f;
        break;
    }
    case Carry::Hiding:
        carry_.pos = shelter_feet();
        carry_.lift = 0.0f;
        if (now > hide_until_ || !zero_on_ || zero_gone(now) || zero_biting(now)) carry_.s = Carry::Walking;
        break;
    }
    b_.feet = carry_.pos;
}

void Mascots::force_mood(MascotId who, MascotMood mood, double now)
{
    Pal& p = who == MascotId::Zero ? z_ : b_;
    switch (mood) {
    case MascotMood::Angry:
    case MascotMood::Kick:
        p.mood = MascotMood::Angry;
        p.seq_kicks = 1; p.seq_hide = true; p.seq_angry = 0.55f; p.kick_idx = -1;
        p.mood_at = mood == MascotMood::Kick ? now - 0.56 : now;
        break;
    case MascotMood::Pet:
        p.pet_until = now + 1.2;
        p.tongue = rnd() < 0.5f;
        break;
    case MascotMood::Dizzy: dizzy_at_ = now; break;
    case MascotMood::Glitch:
    case MascotMood::Wilted:
        p.clicks = 5;
        p.click_at = now;
        on_click(who, now);
        break;
    default:
        p.mood = mood;
        p.mood_at = now;
        p.mood_until = now + 2.0;
        break;
    }
}

void Mascots::tick_motion(ImVec2 mouse, double now)
{
    const float dt = ImGui::GetIO().DeltaTime;
    if (valid_mouse(mouse) && valid_mouse(last_mouse_)) {
        const ImVec2 d(mouse.x - last_mouse_.x, mouse.y - last_mouse_.y);
        if (d.x != 0.0f || d.y != 0.0f) last_input_ = now;
        const float inst = (dt > 1e-4f) ? std::sqrt(d.x * d.x + d.y * d.y) / dt : 0.0f;
        mouse_speed_ += (inst - mouse_speed_) * std::min(1.0f, dt * 12.0f);
        mouse_vel_ = (dt > 1e-4f) ? ImVec2(d.x / dt, d.y / dt) : ImVec2(0, 0);
        /* a fast shake anywhere (not over a companion) makes Bloom dizzy */
        const bool over_any = over_box(mouse, b_.hit_min, b_.hit_max) || over_box(mouse, z_.hit_min, z_.hit_max) || press_.on;
        if (over_any) {
            shake_reversals_ = 0;
            shake_travel_ = 0.0f;
        } else if (std::fabs(d.x) > 0.5f) {
            if (shake_last_dx_ * d.x < 0.0f) {
                /* only wide swings count: petting is a small wiggle, a shake is not */
                if (shake_travel_ > S(90)) {
                    shake_reversals_ = (now - shake_at_ < 0.45) ? shake_reversals_ + 1 : 1;
                    shake_at_ = now;
                    if (shake_reversals_ >= 5) {
                        on_shake(now);
                        shake_reversals_ = 0;
                    }
                } else shake_reversals_ = 0;
                shake_travel_ = 0.0f;
            }
            shake_travel_ += std::fabs(d.x);
            shake_last_dx_ = d.x;
        }
    }
    if (valid_mouse(mouse)) last_mouse_ = mouse;
}

void Mascots::update_pal(Pal& p, MascotId who, ImVec2 mouse, double now)
{
    const float dt = ImGui::GetIO().DeltaTime;
    const bool zero = who == MascotId::Zero;
    const bool active = active_ == who;
    p.bob = std::max(0.0f, p.bob - dt * 4.0f);

    /* hover and petting (side-to-side wiggle over them) */
    p.hovered = over_box(mouse, p.hit_min, p.hit_max);
    if (p.hovered && valid_mouse(last_mouse_)) {
        const float dx = mouse_vel_.x * dt;
        if (std::fabs(dx) > 0.5f) {
            if (p.last_dx * dx < 0.0f) {
                p.reversals = (now - p.reversal_at < 0.5) ? p.reversals + 1 : 1;
                p.reversal_at = now;
                if (p.reversals >= 3) {
                    if (now > p.pet_until) p.tongue = rnd() < 0.5f;
                    p.pet_until = now + 1.2;
                }
            }
            p.last_dx = dx;
        }
    }

    /* fast approach toward them */
    bool approach = false;
    const bool busy_carry = carry_.s == Carry::Held || carry_.s == Carry::Pulled || carry_.s == Carry::Snatched;
    if (valid_mouse(mouse) && active && !busy_carry) {
        const ImVec2 c((p.hit_min.x + p.hit_max.x) * 0.5f, (p.hit_min.y + p.hit_max.y) * 0.5f);
        const ImVec2 to(c.x - mouse.x, c.y - mouse.y);
        const float dist = std::sqrt(to.x * to.x + to.y * to.y);
        const float reach = (p.hit_max.y - p.hit_min.y) * 1.7f;
        const bool near = dist < reach;
        const float speed_dot = mouse_vel_.x * to.x + mouse_vel_.y * to.y;
        if (near && !p.was_near && now > p.near_cooldown && mouse_speed_ > 650.0f && speed_dot > 0.0f) {
            approach = true;
            p.near_cooldown = now + 3.5;
        }
        p.was_near = near;
    }

    const MascotMood prev = p.mood;
    MascotMood m = MascotMood::Idle;
    const double egg_len = zero ? kGlitchTime : kWiltTime;
    const bool timed = prev == MascotMood::Angry || prev == MascotMood::Kick || prev == MascotMood::Hidden ||
                       prev == MascotMood::Peek || prev == MascotMood::Skeptical || prev == MascotMood::Happy;

    if (p.egg_at >= 0.0 && now - p.egg_at < egg_len) {
        m = zero ? MascotMood::Glitch : MascotMood::Wilted;
    } else if (zero && zero_gone(now)) {
        m = MascotMood::Gone;
    } else if (zero && zero_biting(now)) {
        m = MascotMood::Bite;
    } else if (!zero && zero_biting(now)) {
        m = MascotMood::Scared;
    } else if (!zero && crash_.on) {
        m = MascotMood::Scared;   /* Zero is cutting the program: Bloom cowers */
    } else if (zero && crash_.on) {
        m = MascotMood::Sword;
    } else if (zero && snatch_.on) {
        m = (now - snatch_.t0 < 0.6) ? MascotMood::Suspicious : MascotMood::Reach;
    } else if (zero && carry_.s == Carry::Hiding) {
        m = MascotMood::Guard;
    } else if (zero && carry_.s == Carry::Pulled && pull_.zero_at > 0.0 && now > pull_.zero_at - 1.0) {
        m = MascotMood::Suspicious;   /* she has had enough of this */
    } else if (!zero && carry_.s == Carry::Pulled) {
        m = MascotMood::Struggle;
    } else if (!zero && carry_.s == Carry::Snatched) {
        m = MascotMood::Snatched;
    } else if (!zero && carry_.s == Carry::Hiding) {
        m = MascotMood::Sheltered;
    } else if (zero && (prev == MascotMood::Angry || prev == MascotMood::Kick || prev == MascotMood::Hidden)) {
        /* angry -> kick (one or a few) -> maybe sulk behind the frame -> back */
        const double t = now - p.mood_at, A = p.seq_angry, K = 0.42;
        const double kk = (t - A) / K;
        if (t < A) m = MascotMood::Angry;
        else if (kk < p.seq_kicks) {
            m = MascotMood::Kick;
            p.kick_phase = (float)(kk - std::floor(kk));
            if ((int)kk != p.kick_idx) {
                p.kick_idx = (int)kk;
                kick_fx_at_ = now;
                kick_fx_pos_ = valid_mouse(mouse) ? mouse : ImVec2(p.hit_min.x - S(30), p.hit_min.y);
            }
        } else if (p.seq_hide && t < A + p.seq_kicks * K + kHideTime) m = MascotMood::Hidden;
        else m = MascotMood::Idle;
    } else if (!zero && carry_.s == Carry::Held) {
        m = MascotMood::Carried;
    } else if (!zero && carry_.s == Carry::Falling) {
        m = MascotMood::Dropped;
    } else if (!zero && now < offended_until_) {
        m = MascotMood::Offended;
    } else if (close_hovered_) {
        m = zero ? MascotMood::Sad : MascotMood::Plead;
    } else if (toggle_hovered_ == (zero ? 1 : 0)) {
        m = zero ? MascotMood::Sad : MascotMood::Plead;
    } else if (!zero && now - dizzy_at_ < 3.0) {
        m = MascotMood::Dizzy;
    } else if (p.hovered && now < p.pet_until) {
        m = MascotMood::Pet;
    } else if (approach) {
        if (zero && rnd() < 0.4f) {
            m = MascotMood::Angry;
            p.seq_kicks = 1; p.seq_hide = true; p.seq_angry = 0.55f; p.kick_idx = -1;
        } else m = MascotMood::Peek;   /* Zero keeps a poker face and just steps back */
        p.mood_at = now;
        p.mood_until = now + (zero ? 1.7 : 1.3);
    } else if (prev == MascotMood::Peek && now < p.mood_until) {
        m = MascotMood::Peek;
    } else if (p.hovered) {
        m = MascotMood::Hover;
    } else if (now - save_at_ < 2.5) {
        m = MascotMood::Happy;
    } else if (active && now - edit_at_ < 1.8) {
        m = MascotMood::Skeptical;
    } else if (!zero && last_input_ >= 0.0 && now - last_input_ > judge_after_) {
        m = MascotMood::Judge;
    } else if (timed && now < p.mood_until && prev != MascotMood::Peek) {
        m = prev;   /* forced moods in previews/tests */
    }
    if (m == MascotMood::Angry && prev != MascotMood::Angry && prev != MascotMood::Kick) {
        p.mood_at = now;
        p.kick_idx = -1;
    }
    /* the bite egg: a finished glitch/wilt puffs back to normal */
    if ((prev == MascotMood::Glitch || prev == MascotMood::Wilted) && m != prev) {
        const int i = zero ? 1 : 0;
        puff_at_[i] = now;
        puff_pos_[i] = ImVec2((p.hit_min.x + p.hit_max.x) * 0.5f, (p.hit_min.y + p.hit_max.y) * 0.55f);
    }
    p.mood = m;

    /* slide behind the window frame */
    float target = 0.0f;
    if (m == MascotMood::Peek) target = zero ? 0.3f : 0.42f;
    if (m == MascotMood::Hidden) target = 1.15f;
    if (!zero && carry_.s != Carry::Home) target = 0.0f;
    if (zero && (m == MascotMood::Suspicious || m == MascotMood::Reach || m == MascotMood::Guard || m == MascotMood::Sword)) target = 0.0f;
    const float k = std::min(1.0f, dt * (m == MascotMood::Hidden ? 9.0f : 7.0f));
    p.slide += (target - p.slide) * k;
}

void Mascots::place(ImVec2 vp_min, ImVec2 vp_max)
{
    const float vw = vp_max.x - vp_min.x, vh = vp_max.y - vp_min.y;
    last_vp_h_ = vh;
    vp_min_ = vp_min;
    vp_max_ = vp_max;
    const float zh = zero_canvas_h(vw, vh);
    const float bh = zh * kBloomRatio;
    z_.scale = zh / (float)DOD3SE_ZERO_FRAME_H;
    b_.scale = bh / (float)DOD3SE_BLOOM_FRAME_H;
    const float base = vp_max.y - S(2);
    /* place by the calm frame's opaque bounds, so each one sits snugly in its corner */
    const ImVec4 zb = g_zero.box[FCalm], bb = g_bloom.box[FCalm];
    const float zax = g_zero.ax * g_zero.fw, bax = g_bloom.ax * g_bloom.fw;
    z_.feet = ImVec2(vp_max.x - S(6) - (zb.z - zax) * z_.scale, base + (g_zero.fh - zb.w) * z_.scale);
    b_.feet = ImVec2(vp_min.x + S(6) + (bax - bb.x) * b_.scale, base + (g_bloom.fh - bb.w) * b_.scale);
    b_.home = b_.feet;
    z_.home = z_.feet;
    compute_hit(z_, MascotId::Zero);
    compute_hit(b_, MascotId::Bloom);
}

/* ---------------------------------------------------------------- drawing */

void Mascots::draw(ImDrawList* dl, ImVec2 vp_min, ImVec2 vp_max, ImVec2 mouse, double now)
{
    ensure_textures();
    if (last_input_ < 0.0) last_input_ = now;
    {   /* any input at all keeps Bloom cheerful */
        const ImGuiIO& io = ImGui::GetIO();
        bool in = io.MouseWheel != 0.0f || io.MouseWheelH != 0.0f || io.InputQueueCharacters.Size > 0;
        for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END && !in; k++) in = ImGui::IsKeyDown((ImGuiKey)k);
        if (in) last_input_ = now;
    }
    tick_motion(mouse, now);
    place(vp_min, vp_max);
    update_press(mouse, now);
    update_carry(mouse, now);
    compute_hit(b_, MascotId::Bloom);
    update_snatch(mouse, now);
    update_crash(now);
    {   /* Bloom's gaze: a smoothed vector toward the cursor (cheap: a few flops per frame) */
        const float dt = std::min(ImGui::GetIO().DeltaTime, 0.1f);
        const float bch = g_bloom.fh * b_.scale;
        ImVec2 target(0, 0);
        if (bloom_on_ && valid_mouse(mouse)) {
            const ImVec2 head(b_.feet.x, b_.feet.y - bch * 0.42f);
            const float dx = mouse.x - head.x, dy = mouse.y - head.y, len = std::sqrt(dx * dx + dy * dy);
            if (len > 1.0f) {
                const float k = std::min(1.0f, len / (bch * 1.2f)) / len;
                target = ImVec2(dx * k, dy * k);
            }
        }
        const float f = std::min(1.0f, dt * 9.0f);
        look_ = ImVec2(look_.x + (target.x - look_.x) * f, look_.y + (target.y - look_.y) * f);
    }

    const bool z_here = zero_on_ && !zero_gone(now);
    const bool b_here = bloom_on_;
    if (valid_mouse(mouse) && z_here && b_here) {
        const float mid = (b_.home.x + z_.home.x) * 0.5f;
        active_ = mouse.x < mid ? MascotId::Bloom : MascotId::Zero;
    } else if (z_here && !b_here) active_ = MascotId::Zero;
    else if (b_here) active_ = MascotId::Bloom;

    if (bloom_on_) update_pal(b_, MascotId::Bloom, mouse, now);
    else b_.mood = MascotMood::Idle;
    if (zero_on_) update_pal(z_, MascotId::Zero, mouse, now);
    else z_.mood = MascotMood::Idle;
    b_.visible = bloom_on_;
    z_.visible = zero_on_ && z_.mood != MascotMood::Gone && z_.mood != MascotMood::Hidden && z_.mood != MascotMood::Sword;
    if (!bloom_on_) b_.hit_min = b_.hit_max = ImVec2(-1e6f, -1e6f);
    if (!z_.visible) z_.hit_min = z_.hit_max = ImVec2(-1e6f, -1e6f);

    dl->PushClipRect(vp_min, vp_max, true);
    if (bloom_on_) draw_pal(dl, b_, MascotId::Bloom, mouse, now);
    if (zero_on_) {
        if (z_.mood == MascotMood::Bite) draw_bite(dl, mouse, now);
        else if (z_.mood == MascotMood::Sword) draw_crash(dl, mouse, now);
        else if (z_.mood != MascotMood::Gone) draw_pal(dl, z_, MascotId::Zero, mouse, now);
    }
    draw_effects(dl, now);
    dl->PopClipRect();
}

void Mascots::draw_pal(ImDrawList* dl, const Pal& p, MascotId who, ImVec2 mouse, double now)
{
    const bool zero = who == MascotId::Zero;
    const Sheet& sh = zero ? g_zero : g_bloom;
    const float t = (float)now;
    const float sc = p.scale;
    const float ch = sh.fh * sc;
    ImVec2 feet = p.feet;
    const float out = zero ? 1.0f : -1.0f;   /* direction of "behind the frame" */
    const float charw = (sh.box[FCalm].z - sh.box[FCalm].x) * sc;
    feet.x += out * p.slide * charw;

    int frame = FCalm;
    float angle = 0.0f, sy = 1.0f, lift = 0.0f;
    bool flip = false;
    bool kicking_legs = false;       /* Bloom, held or walking: feet-less body + code-animated feet */
    float leg_amp = 1.0f, leg_rate = -1.0f;
    int leg_body = -1;               /* which feet-less body the legs hang under (default: smile/cat alternating) */
    bool reach_arm = false;          /* Zero: the code-drawn arm toward Bloom */
    ImVec2 pivot(-1e9f, 0);
    const float breathe = std::sin(t * 2.1f + (zero ? 1.3f : 0.0f));
    sy = 1.0f + 0.012f * breathe;
    lift = p.bob * ch * 0.04f;

    switch (p.mood) {
    case MascotMood::Idle:
        if (zero) frame = FCalm;
        else if (carry_.s == Carry::Walking) {
            kicking_legs = true;
            leg_amp = 0.7f;
            angle = std::sin(t * 9.0f) * 0.05f;
            pivot = ImVec2(feet.x, feet.y - ch * 0.7f);
            lift += std::fabs(std::sin(t * 9.0f)) * ch * 0.015f;
        } else frame = FCheer;
        break;
    case MascotMood::Judge: frame = FCalm; break;
    case MascotMood::Carried: {
        const float vx = std::clamp(carry_.vel.x / S(1500), -1.0f, 1.0f);
        pivot = ImVec2(feet.x, feet.y - ch * 0.75f);   /* she hangs from where she is held */
        lift += carry_.lift * ch * 0.10f;
        if (carry_.face == 0) {
            kicking_legs = true;
            angle = std::sin(t * 11.0f) * 0.07f + vx * 0.18f;
        } else if (carry_.face == 1) {
            frame = FScared;
            angle = std::sin(t * 42.0f) * 0.05f + vx * 0.3f;
        } else {
            frame = FDizzy;
            angle = std::sin(t * 6.0f) * 0.12f + vx * 0.3f;
            const ImVec2 c((p.hit_min.x + p.hit_max.x) * 0.5f, p.hit_min.y + ch * 0.06f);
            for (int i = 0; i < 3; i++) {
                const float a = t * 3.6f + i * 2.094f;
                sparkle(dl, ImVec2(c.x + std::cos(a) * ch * 0.26f, c.y + std::sin(a) * ch * 0.06f), ch * 0.04f,
                        IM_COL32(244, 214, 120, 230));
            }
        }
        break;
    }
    case MascotMood::Dropped:
        frame = carry_.face == 2 ? FDizzy : (carry_.face == 1 ? FScared : (carry_.face == 3 ? FAngry : FSmile));
        lift += carry_.lift * ch * 0.10f;
        if (carry_.face == 3) anger_mark(dl, ImVec2(feet.x + ch * 0.27f, feet.y - ch * 0.60f), ch * 0.075f);
        break;
    case MascotMood::Struggle: {   /* held by the flower: hangs there, kicks, wiggles to get free */
        const float tp = (float)(now - pull_.t0);
        const float inten = std::min(1.0f, 0.45f + tp * 0.5f);
        const float vx = std::clamp(carry_.vel.x / S(1500), -1.0f, 1.0f);
        pivot = ImVec2(feet.x, feet.y - ch * 0.80f);   /* she hangs from the flower */
        lift += carry_.lift * ch * 0.10f;
        angle = std::sin(t * 21.0f) * 0.14f * inten + std::sin(t * 7.3f) * 0.05f + vx * 0.25f;
        feet.x += std::sin(t * 37.0f) * ch * 0.010f * inten;
        kicking_legs = true;
        leg_rate = 26.0f;
        leg_amp = 1.9f;
        const bool scared = std::fmod(tp, 0.9f) > 0.62f || (tp > 1.9f && std::fmod(tp, 0.5f) > 0.28f);
        leg_body = scared ? FScaredNF : FAngryNF;
        if (!scared) anger_mark(dl, ImVec2(feet.x + ch * 0.24f, feet.y - lift - ch * 0.58f), ch * 0.08f);
        break;
    }
    case MascotMood::Offended:   /* broke free: sulks */
        frame = FAngry;
        feet.x += std::sin(t * 45.0f) * ch * 0.004f;
        anger_mark(dl, ImVec2(feet.x + ch * 0.27f, feet.y - ch * 0.60f), ch * 0.075f, std::clamp((float)(offended_until_ - now), 0.0f, 1.0f));
        break;
    case MascotMood::Snatched:   /* Zero's arm brings her in */
        pivot = ImVec2(feet.x, feet.y - ch * 0.5f);
        angle = std::sin(t * 16.0f) * 0.15f;
        kicking_legs = true;
        leg_rate = 24.0f;
        leg_amp = 1.6f;
        leg_body = FScaredNF;
        break;
    case MascotMood::Sheltered:   /* peeks out from behind Zero, leaning on her */
        frame = FCheer;
        angle = 0.07f + std::sin(t * 1.7f) * 0.015f;
        lift += (0.5f + 0.5f * std::sin(t * 2.4f)) * ch * 0.008f;
        break;
    case MascotMood::Suspicious:   /* a sideways look: the sprite mirrored, so her eye is toward the other one */
        frame = FAngry;
        flip = true;
        angle = -0.05f;
        sy *= 0.985f;
        feet.x += std::sin(t * 40.0f) * ch * 0.003f;
        break;
    case MascotMood::Reach:
        frame = FAngry;
        flip = true;
        angle = -0.07f * snatch_.reach;
        reach_arm = true;
        break;
    case MascotMood::Guard: {
        flip = true;
        const bool near_cursor = valid_mouse(mouse) && dist2d(mouse, centre_of(p.hit_min, p.hit_max)) < ch * 1.35f;
        frame = near_cursor ? FAngry : FCalm;
        angle = -0.03f;
        break;
    }
    case MascotMood::Hover:
        frame = FSmile;
        lift += std::fabs(std::sin(t * 5.0f)) * ch * 0.012f;
        break;
    case MascotMood::Pet:
        frame = p.tongue ? FTongue : FCat;
        angle = std::sin(t * 9.0f) * 0.05f;
        sy = 1.0f - 0.03f * (0.5f + 0.5f * std::sin(t * 9.0f));
        for (int i = 0; i < 2; i++) {
            const float k = std::fmod(t * 0.9f + i * 0.5f, 1.0f);
            const ImVec2 c(p.hit_min.x + (p.hit_max.x - p.hit_min.x) * (0.3f + 0.4f * i) + std::sin(k * 6.0f) * ch * 0.03f,
                           p.hit_min.y - ch * 0.02f - k * ch * 0.2f);
            heart(dl, c, ch * 0.035f, with_alpha(IM_COL32(236, 120, 150, 255), 1.0f - k));
        }
        break;
    case MascotMood::Sad: frame = FSad; sy = 0.985f; break;
    case MascotMood::Plead: frame = zero ? FSad : FPlea; angle = out * -0.04f; break;
    case MascotMood::Peek:
        if (zero) frame = FCalm;   /* poker face, she just steps back */
        else {
            frame = FScared;
            feet.x += std::sin(t * 60.0f) * ch * 0.006f;
        }
        break;
    case MascotMood::Angry:
        frame = FAngry;
        feet.x += std::sin(t * 48.0f) * ch * 0.008f;
        break;
    case MascotMood::Kick: {
        frame = FKick;
        flip = valid_mouse(mouse) ? (mouse.x < p.feet.x) : zero;   /* face the cursor */
        const float k = p.kick_phase;
        feet.x += (flip ? -1.0f : 1.0f) * std::sin(k * kPi) * ch * 0.08f;
        lift += std::sin(k * kPi) * ch * 0.05f;
        break;
    }
    case MascotMood::Hidden: frame = FAngry; break;
    case MascotMood::Skeptical:
        frame = zero ? FAngry : FCheer;
        angle = out * -0.07f;
        break;
    case MascotMood::Happy:
        frame = FSmile;
        lift += std::fabs(std::sin(t * 7.0f)) * ch * 0.05f;
        break;
    case MascotMood::Scared:
        frame = FScared;
        feet.x += std::sin(t * 70.0f) * ch * 0.006f;
        break;
    case MascotMood::Dizzy: {
        frame = zero ? FScared : FDizzy;
        angle = std::sin(t * 4.0f) * 0.09f;
        const ImVec2 c((p.hit_min.x + p.hit_max.x) * 0.5f, p.hit_min.y + ch * 0.06f);
        for (int i = 0; i < 3; i++) {
            const float a = t * 3.2f + i * 2.094f;
            sparkle(dl, ImVec2(c.x + std::cos(a) * ch * 0.26f, c.y + std::sin(a) * ch * 0.06f), ch * 0.04f,
                    IM_COL32(244, 214, 120, 230));
        }
        break;
    }
    case MascotMood::Glitch: {
        const float e = (float)(now - p.egg_at);
        if (e < 0.3f) return;   /* poof */
        const Sheet& px = g_zero_px;
        if (!px.tex) return;
        /* the pixelated 1.2.0 Zero, about as tall as the real one, with a little glitch jitter */
        const float target_h = (sh.box[FCalm].w - sh.box[FCalm].y) * sc;
        float s2 = target_h / (float)px.fh;
        s2 = std::max(1.0f, std::round(s2 * 5.0f)) / 5.0f;   /* whole screen pixels per art pixel */
        const float step = s2 * 5.0f;
        const float jx = (std::fmod(t * 1.3f, 1.0f) < 0.08f) ? -step : 0.0f;
        const float w = px.fw * s2, h = px.fh * s2;
        const float x = std::min((p.hit_min.x + p.hit_max.x) * 0.5f - w * 0.5f, vp_max_.x - S(6) - w);
        const ImVec2 a(std::floor(x + jx), std::floor(p.feet.y - (sh.fh - sh.box[FCalm].w) * sc - h));
        dl->AddImage(px.tex->GetTexRef(), a, ImVec2(a.x + w, a.y + h));
        return;
    }
    case MascotMood::Wilted: {
        const float e = (float)(now - p.egg_at);
        const ImVec2 base = p.feet;
        if (e < 0.9f) {   /* droops */
            const float k = ease_out(e / 0.9f);
            draw_frame(dl, sh, FSad, base, sc, 0.18f * k, false, 1.0f, 1.0f - 0.08f * k);
        } else if (e < 1.3f) {   /* falls over */
            const float k = (e - 0.9f) / 0.4f;
            draw_frame(dl, sh, FScared, base, sc, 0.18f + (kPi * 0.5f - 0.18f) * k * k, false, 1.0f, 0.92f);
        } else if (e < 5.6f) {   /* lies there, x_x, in glorious low resolution */
            const Sheet& px = g_bloom_px;
            if (px.tex) {
                const float target_h = (sh.box[FCalm].w - sh.box[FCalm].y) * sc;
                const float s2 = std::max(1.0f, std::round(target_h / (float)px.fh * 4.0f)) / 4.0f;
                const float w = px.fw * s2, h = px.fh * s2;
                const ImVec2 pivot(std::floor(base.x), std::floor(base.y));
                const ImVec2 a(pivot.x - w * 0.5f, pivot.y - h), b(pivot.x + w * 0.5f, pivot.y);
                const float ang = kPi * 0.5f;
                ImVec2 q[4] = { rot(a, pivot, ang), rot(ImVec2(b.x, a.y), pivot, ang), rot(b, pivot, ang), rot(ImVec2(a.x, b.y), pivot, ang) };
                for (ImVec2& v : q) {   /* rest on the ground, keep the pixels on the grid */
                    v.y = std::floor(v.y - w * 0.5f);
                    v.x = std::floor(v.x);
                }
                dl->AddImageQuad(px.tex->GetTexRef(), q[0], q[1], q[2], q[3]);
            }
        } else {   /* back up: pleading, a bit offended */
            const float k = std::min(1.0f, (e - 5.6f) / 0.25f);
            const float ang = (1.0f - k) * kPi * 0.5f + std::sin(e * 30.0f) * 0.03f * (1.0f - std::min(1.0f, (e - 5.6f)));
            draw_frame(dl, sh, FPlea, base, sc, ang, false, 1.0f, 1.0f);
        }
        return;
    }
    default: break;
    }

    if (frame >= sh.frames) frame = FCalm;
    feet.y -= lift;
    if (!zero && carry_.squash > 0.0f && (carry_.s == Carry::Falling || carry_.s == Carry::Away)) sy *= 1.0f - 0.16f * carry_.squash;
    if (pivot.x > -1e8f) pivot.y -= lift;
    const Xf xf = make_xf(sh, feet, sc, angle, flip, sy, pivot);
    if (kicking_legs && leg_body < 0) leg_body = std::fmod(t, 2.4f) < 1.2f ? FSmileNF : FCatNF;
    p.shown = kicking_legs ? leg_body : frame;
    if (reach_arm) {   /* behind her: it grows out from under her hair */
        const float asc = p.scale;
        const ImVec2 root = xf.map(sh.ax * sh.fw + 36.0f, sh.fh - 52.0f);   /* where the kick frame's limb leaves her body */
        const ImVec2 bt(b_.hit_max.x - (b_.hit_max.x - b_.hit_min.x) * 0.22f, (b_.hit_min.y + b_.hit_max.y) * 0.5f);
        const ImVec2 hand(root.x + (bt.x - root.x) * snatch_.reach, root.y + (bt.y - root.y) * snatch_.reach);
        draw_arm(dl, root, hand, 14.0f * asc);
    }
    if (kicking_legs) {
        /* the feet are separate pieces: they kick alternately under a feet-less body */
        const float ph = t * (leg_rate > 0.0f ? leg_rate : (carry_.s == Carry::Walking ? 12.0f : 15.0f));
        const float a = 4.5f * leg_amp;
        const float cx = sh.fw * sh.ax;
        draw_sub(dl, xf, FFeet, 0, 0, cx, (float)sh.fh, std::sin(ph) * 1.2f * leg_amp, -2.0f + std::sin(ph) * a);
        draw_sub(dl, xf, FFeet, cx, 0, (float)sh.fw, (float)sh.fh, std::sin(ph + kPi) * 1.2f * leg_amp, -2.0f + std::sin(ph + kPi) * a);
        draw_frame(dl, xf, leg_body);
        if (leg_body == FScaredNF)
            for (int i = 0; i < 2; i++)
                draw_sub(dl, xf, FPupScared, kEyesScared[i][0], kEyesScared[i][1], kEyesScared[i][2], kEyesScared[i][3], look_.x * kEyesScared[i][4],
                         look_.y * kEyesScared[i][5]);
        return;
    }
    draw_frame(dl, xf, frame);
    if (!zero && (frame == FCalm || frame == FCheer || frame == FScared)) {
        /* the pupils are a separate layer: shift them toward the cursor */
        const bool sc_eye = frame == FScared;
        const float(*eyes)[6] = sc_eye ? kEyesScared : kEyesCalm;
        const int pf = sc_eye ? FPupScared : FPupCalm;
        for (int i = 0; i < 2; i++)
            draw_sub(dl, xf, pf, eyes[i][0], eyes[i][1], eyes[i][2], eyes[i][3], look_.x * eyes[i][4], look_.y * eyes[i][5]);
    }
}

/* The crash egg: Zero draws a small sword, leaps to the window's top-right corner (where the close button
 * is, just above the client area), slashes, and the program glitches and closes. */
void Mascots::draw_crash(ImDrawList* dl, ImVec2 mouse, double now)
{
    (void)mouse;
    const Sheet& sh = g_zero;
    const float sc = z_.scale, ch = sh.fh * sc;
    const float t = (float)(now - crash_.t0);
    const ImVec2 home = z_.home;
    const float apex_y = vp_min_.y + S(8) + (sh.fh - sh.box[FCalm].y) * sc;
    const ImVec2 corner(vp_max_.x - S(24), vp_min_.y + S(2));
    const float L = ch * 0.56f;
    const float axp = sh.ax * sh.fw;
    const float vw = vp_max_.x - vp_min_.x, vh = vp_max_.y - vp_min_.y;
    auto smooth = [](float k) { k = std::clamp(k, 0.0f, 1.0f); return k * k * (3.0f - 2.0f * k); };

    /* the pose: where she is, her spin, where the hand is (frame px beside the arm's root), and the blade */
    ImVec2 feet = home;
    float spin = 0.0f, lean = 0.0f, sword = 2.3f;
    float hx = -10.0f, hy = 4.0f;
    int frame = FAngry;
    if (t < 0.9f) {   /* draws the sword */
        const float k = ease_out(std::min(1.0f, t / 0.65f));
        hx = -10.0f - 74.0f * k;
        hy = 4.0f - 38.0f * k;
        sword = 2.3f - 4.1f * k;
        feet.x += std::sin(t * 45.0f) * ch * 0.004f;
    } else if (t < 1.75f) {   /* the leap, a front flip on the way up */
        const float k = (t - 0.9f) / 0.85f;
        feet = ImVec2(home.x - std::sin(k * kPi) * ch * 0.35f, home.y + (apex_y - home.y) * ease_out(k));
        spin = -2.0f * kPi * smooth(k / 0.85f);
        hx = -84.0f;
        hy = -34.0f;
        sword = -1.8f + 0.7f * k;
        frame = FKick;
    } else {   /* at the top: wind up, slash, and hold the pose */
        feet = ImVec2(home.x, apex_y);
        hx = -84.0f;
        hy = -34.0f;
        const float k = std::min(1.0f, (t - 1.75f) / 0.28f);
        if (k < 0.25f) sword = -1.1f - 1.3f * (k / 0.25f);
        else {
            const float u = std::min(1.0f, (k - 0.25f) / 0.45f);
            sword = -2.4f + 2.0f * u * u * (3.0f - 2.0f * u);
        }
        lean = 0.16f * smooth((k - 0.25f) / 0.4f);
        if (t >= 2.03f) lean = 0.16f;
        frame = FAngry;
    }
    const bool frozen = t >= 2.03f;
    float jitter = 0.0f;
    if (frozen && t >= 2.48f) jitter = std::sin(t * 90.0f) * S(2.5f) * glitch_amount(now);
    feet.x += jitter;
    const ImVec2 pivot(feet.x, feet.y - ch * 0.45f);
    const float angle = spin + lean;
    const Xf xf = make_xf(sh, feet, sc, angle, false, 1.0f, pivot);
    const ImVec2 root = xf.map(axp - 36.0f, sh.fh - 52.0f);
    const ImVec2 hand = xf.map(axp - 36.0f + hx, sh.fh - 52.0f + hy);
    draw_arm(dl, root, hand, 14.0f * sc);
    draw_frame(dl, xf, frame);
    z_.shown = frame;
    const float blade = sword + angle;
    draw_sword(dl, hand, blade, L);
    if (t < 0.9f) {   /* a "!" of anger, and the blade's gleam */
        anger_mark(dl, ImVec2(feet.x - ch * 0.30f, feet.y - ch * 0.86f), ch * 0.08f, std::min(1.0f, t / 0.25f));
        const float g = (t - 0.62f) / 0.28f;
        if (g > 0.0f && g < 1.0f) {
            const ImVec2 tip(hand.x + std::cos(blade) * L * 0.92f, hand.y + std::sin(blade) * L * 0.92f);
            sparkle(dl, tip, ch * 0.09f * std::sin(g * kPi), IM_COL32(255, 255, 255, 255));
        }
    }

    /* the slash: a trail around the swing and a crescent flying to the corner */
    if (t >= 1.75f && t < 2.2f) {
        const float k = (t - 1.75f) / 0.28f;
        if (k > 0.25f) {
            const float a1 = -2.4f + angle, a2 = std::min(sword, -0.4f) + angle;
            const int n = 16;
            ImVec2 pts[2 * 17];
            for (int i = 0; i <= n; i++) {
                const float a = a1 + (a2 - a1) * i / n;
                pts[i] = ImVec2(hand.x + std::cos(a) * L * 1.04f, hand.y + std::sin(a) * L * 1.04f);
                pts[2 * n + 1 - i] = ImVec2(hand.x + std::cos(a) * L * (1.04f - 0.28f * std::sin(kPi * (float)i / n)),
                                            hand.y + std::sin(a) * L * (1.04f - 0.28f * std::sin(kPi * (float)i / n)));
            }
            const float fade = std::clamp(1.0f - (t - 2.0f) / 0.2f, 0.0f, 1.0f);
            dl->AddConvexPolyFilled(pts, 2 * n + 2, IM_COL32(255, 255, 255, (int)(210 * fade)));
        }
        const float w = (k - 0.55f) / 0.45f;
        if (w > 0.0f && w < 1.0f + 0.1f) {
            const ImVec2 from(hand.x + std::cos(-1.0f) * L, hand.y + std::sin(-1.0f) * L);
            const float ww = std::min(w, 1.0f);
            const ImVec2 c(from.x + (corner.x - from.x) * ww, from.y + (corner.y - from.y) * ww);
            const float dir = std::atan2(corner.y - from.y, corner.x - from.x);
            const float R = ch * 0.30f;
            ImVec2 cp[2 * 13];
            for (int i = 0; i <= 12; i++) {
                const float a = dir - 1.1f + 2.2f * i / 12.0f;
                cp[i] = ImVec2(c.x + std::cos(a) * R * 0.55f, c.y + std::sin(a) * R);
                cp[2 * 12 + 1 - i] = ImVec2(c.x + std::cos(a) * R * 0.25f - std::cos(dir) * R * 0.25f * 0.0f,
                                            c.y + std::sin(a) * R * 0.86f);
            }
            /* a crescent: rotate the outline so it faces the direction of travel */
            for (ImVec2& v : cp) v = rot(v, c, 0.0f);
            dl->AddConvexPolyFilled(cp, 2 * 12 + 2, IM_COL32(255, 255, 255, 230));
        }
    }

    /* impact at the close button: a flash, rays, and a crack running down the window */
    if (t >= 2.03f) {
        const float e = t - 2.03f;
        const float flash = std::clamp(1.0f - e / 0.17f, 0.0f, 1.0f);
        if (flash > 0.0f) dl->AddRectFilled(vp_min_, vp_max_, IM_COL32(255, 255, 255, (int)(215 * flash)));
        const float rays = std::clamp(1.0f - e / 0.45f, 0.0f, 1.0f);
        for (int j = 0; j < 10 && rays > 0.0f; j++) {
            const float a = j * kPi * 0.2f + 0.15f, r0 = ch * 0.05f, r1 = ch * (0.14f + 0.22f * (1.0f - rays));
            dl->AddLine(ImVec2(corner.x + std::cos(a) * r0, corner.y + std::sin(a) * r0),
                        ImVec2(corner.x + std::cos(a) * r1, corner.y + std::sin(a) * r1), IM_COL32(255, 255, 255, (int)(255 * rays)),
                        std::max(2.0f, ch * 0.014f));
        }
        static const float cr[11][2] = { { 0.0f, 0.0f }, { -0.015f, 0.04f }, { -0.005f, 0.09f }, { -0.05f, 0.13f }, { -0.045f, 0.2f }, { -0.1f, 0.25f },
                                         { -0.09f, 0.31f }, { -0.15f, 0.36f }, { -0.17f, 0.43f }, { -0.23f, 0.47f }, { -0.24f, 0.55f } };
        static const float br[4][2] = { { -0.05f, 0.13f }, { -0.1f, 0.14f }, { -0.14f, 0.18f }, { -0.2f, 0.19f } };
        const float grow = std::clamp(e / 0.3f, 0.0f, 1.0f);
        const int segs = (int)(grow * 10.0f + 0.5f);
        auto P = [&](float fx, float fy) { return ImVec2(corner.x + fx * vw, vp_min_.y + fy * vh); };
        for (int pass = 0; pass < 2; pass++) {
            const ImU32 col = pass ? IM_COL32(236, 240, 255, 255) : IM_COL32(6, 6, 10, 255);
            const float th = pass ? std::max(1.2f, S(1.4f)) : std::max(3.0f, S(3.6f));
            for (int i = 0; i < segs; i++) dl->AddLine(P(cr[i][0], cr[i][1]), P(cr[i + 1][0], cr[i + 1][1]), col, th);
            if (segs >= 4)
                for (int i = 0; i < 3 && i < segs - 3; i++) dl->AddLine(P(br[i][0], br[i][1]), P(br[i + 1][0], br[i + 1][1]), col, th);
        }
    }
    /* frozen, then glitching: coloured blocks and scanlines (the bands come from apply_glitch) */
    if (t >= 2.48f) {
        const float g = glitch_amount(now);
        unsigned seed = (unsigned)(now * 21.0) * 2246822519u + 5u;
        auto r = [&]() {
            seed = seed * 1664525u + 1013904223u;
            return (float)((seed >> 8) & 0xFFFF) / 65535.0f;
        };
        static const ImU32 pal[4] = { IM_COL32(255, 0, 90, 150), IM_COL32(0, 240, 255, 140), IM_COL32(255, 255, 255, 150), IM_COL32(12, 12, 20, 190) };
        const int n = 8 + (int)(g * 34.0f);
        for (int i = 0; i < n; i++) {
            const float x = vp_min_.x + r() * vw, y = vp_min_.y + r() * vh;
            const float w = S(12) + r() * S(40 + 220 * g), h = S(2) + r() * S(4 + 18 * g);
            dl->AddRectFilled(ImVec2(x, y), ImVec2(std::min(x + w, vp_max_.x), y + h), pal[(int)(r() * 4.0f) & 3]);
        }
        for (float y = vp_min_.y; y < vp_max_.y; y += S(4)) dl->AddLine(ImVec2(vp_min_.x, y), ImVec2(vp_max_.x, y), IM_COL32(0, 0, 0, 34));
        if (t > kCrashLength - 0.22f) dl->AddRectFilled(vp_min_, vp_max_, IM_COL32(0, 0, 0, (int)(255 * std::min(1.0f, (t - (float)(kCrashLength - 0.22)) / 0.2f))));
    }
}

void Mascots::draw_bite(ImDrawList* dl, ImVec2 mouse, double now)
{
    const Sheet& sh = g_zero;
    const float t = (float)(now - bite_start_);
    const float sc = z_.scale, ch = sh.fh * sc;
    if (t < 0.02f && valid_mouse(mouse)) bite_target_ = mouse;
    if (bite_target_.x == 0 && bite_target_.y == 0)
        bite_target_ = valid_mouse(mouse) ? mouse : ImVec2(z_.feet.x - ch * 2.0f, z_.feet.y - ch);
    const ImVec2 target_feet(bite_target_.x, bite_target_.y + ch * 0.45f);
    const float jump = 0.38f, chomp = 1.05f;
    const bool flip = bite_target_.x < z_.feet.x;
    if (t < jump) {
        const float k = ease_out(t / jump);
        const ImVec2 p(z_.feet.x + (target_feet.x - z_.feet.x) * k,
                       z_.feet.y + (target_feet.y - z_.feet.y) * k - std::sin(k * kPi) * ch * 0.6f);
        draw_frame(dl, sh, FAngry, p, sc * (1.0f + 0.15f * k), (flip ? -1.0f : 1.0f) * 0.2f * std::sin(k * kPi));
    } else if (t < chomp) {
        const float k = (t - jump) / (chomp - jump);
        const float shake = std::sin(t * 60.0f) * ch * 0.015f;
        const bool kick = std::fmod(k * 3.0f, 1.0f) < 0.5f;
        draw_frame(dl, sh, kick ? FKick : FAngry, ImVec2(target_feet.x + shake, target_feet.y), sc * 1.15f, 0.0f, flip && kick);
        const int marks = 1 + (int)(k * 3.0f);
        for (int i = 0; i < marks && i < 3; i++) {
            const float a = -0.9f + i * 0.9f;
            const ImVec2 m(bite_target_.x + std::cos(a) * ch * 0.18f, bite_target_.y - ch * 0.1f + std::sin(a) * ch * 0.1f);
            const float r = ch * 0.03f;
            dl->AddLine(ImVec2(m.x - r, m.y - r), ImVec2(m.x + r, m.y + r), IM_COL32(255, 255, 255, 210), std::max(1.5f, ch * 0.012f));
            dl->AddLine(ImVec2(m.x - r, m.y + r), ImVec2(m.x + r, m.y - r), IM_COL32(255, 255, 255, 210), std::max(1.5f, ch * 0.012f));
        }
    } else {
        const float k = std::min(1.0f, (t - chomp) / (float)(kBiteTime - chomp));
        draw_frame(dl, sh, FAngry, ImVec2(target_feet.x, target_feet.y - k * ch * 0.2f), sc * 1.15f * (1.0f - 0.5f * k), 0.0f, false,
                   1.0f - k);
        if (puff_at_[1] < bite_start_ + chomp) {
            puff_at_[1] = now;
            puff_pos_[1] = ImVec2(target_feet.x, target_feet.y - ch * 0.4f);
        }
    }
}

void Mascots::draw_effects(ImDrawList* dl, double now)
{
    const float ch = std::max(g_zero.fh * z_.scale, S(80));
    /* puffs of smoke for the easter eggs */
    for (int i = 0; i < 2; i++) {
        const float e = (float)(now - puff_at_[i]);
        if (e < 0.0f || e > 0.6f) continue;
        const float k = e / 0.6f;
        for (int j = 0; j < 10; j++) {
            const float a = j * 0.628f + 0.3f;
            const float r = ch * (0.08f + 0.28f * ease_out(k));
            const ImVec2 c(puff_pos_[i].x + std::cos(a) * r, puff_pos_[i].y + std::sin(a) * r * 0.8f - k * ch * 0.08f);
            dl->AddCircleFilled(c, ch * (0.09f - 0.05f * k), IM_COL32(200, 196, 206, (int)(200 * (1.0f - k))), 16);
        }
    }
    /* Bloom pops out of the flower grip: a burst at the flower */
    {
        const float pe = (float)(now - pop_at_);
        if (pe >= 0.0f && pe < 0.5f) {
            const float k = pe / 0.5f;
            const float r = ch * 0.12f;
            for (int j = 0; j < 9; j++) {
                const float a = j * kPi * 2.0f / 9.0f + 0.3f;
                const float r0 = r * (0.4f + 1.2f * k), r1 = r * (0.9f + 1.9f * k);
                dl->AddLine(ImVec2(pop_pos_.x + std::cos(a) * r0, pop_pos_.y + std::sin(a) * r0),
                            ImVec2(pop_pos_.x + std::cos(a) * r1, pop_pos_.y + std::sin(a) * r1), IM_COL32(255, 255, 255, (int)(235 * (1.0f - k))),
                            std::max(2.0f, ch * 0.014f));
            }
            sparkle(dl, pop_pos_, r * (1.0f - k) * 1.3f, IM_COL32(255, 236, 170, (int)(255 * (1.0f - k))));
        }
    }
    /* Zero's kick: a whoosh at the cursor and a ghost cursor knocked away */
    const float e = (float)(now - kick_fx_at_);
    if (e >= 0.0f && e < 0.55f) {
        const float k = e / 0.55f;
        const ImVec2 c = kick_fx_pos_;
        const float r = ch * 0.15f;
        for (int j = 0; j < 8; j++) {
            const float a = j * kPi / 4.0f + 0.2f;
            const float r0 = r * (0.5f + 0.8f * k), r1 = r * (1.0f + 1.0f * k);
            dl->AddLine(ImVec2(c.x + std::cos(a) * r0, c.y + std::sin(a) * r0), ImVec2(c.x + std::cos(a) * r1, c.y + std::sin(a) * r1),
                        IM_COL32(255, 236, 170, (int)(255 * (1.0f - k * k))), std::max(2.0f, ch * 0.016f));
        }
        const ImVec2 dir(-0.85f, -0.5f);
        const float d = ch * 0.7f * ease_out(k);
        const ImVec2 g(c.x + dir.x * d, c.y + dir.y * d);
        for (int j = 0; j < 3; j++) {   /* whoosh lines behind the flying cursor */
            const float off = (j - 1) * ch * 0.035f;
            const ImVec2 s(g.x - dir.x * ch * 0.05f + off * 0.5f, g.y - dir.y * ch * 0.05f + off);
            dl->AddLine(s, ImVec2(s.x - dir.x * ch * 0.18f * (1.0f - k * 0.5f), s.y - dir.y * ch * 0.18f * (1.0f - k * 0.5f)),
                        IM_COL32(230, 230, 240, (int)(220 * (1.0f - k))), std::max(1.5f, ch * 0.011f));
        }
        const float u = ch * 0.14f;   /* a little arrow cursor, tumbling away */
        const float ang = k * 2.4f;
        const ImVec2 q[3] = { rot(g, g, ang), rot(ImVec2(g.x, g.y + u), g, ang), rot(ImVec2(g.x + u * 0.72f, g.y + u * 0.72f), g, ang) };
        const int al = (int)(255 * (1.0f - k * k));
        dl->AddTriangleFilled(q[0], q[1], q[2], IM_COL32(245, 245, 245, al));
        dl->AddTriangle(q[0], q[1], q[2], IM_COL32(10, 10, 12, al), std::max(1.0f, ch * 0.007f));
    }
}

}   // namespace dod3ui
