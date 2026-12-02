/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 * celestial.cpp -- see celestial.h.
 *
 * Each glyph lives in a box x 0..1, y 0..1.3 (top to bottom): polylines for
 * the strokes and points for the hollow circles. A stroke that ends on a
 * circle's centre is trimmed to the circle's edge, so the circles stay open.
 */
#include "celestial.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <vector>

namespace dod3ui {
namespace celestial {

namespace {

constexpr float kBoxH = 1.3f;
constexpr float kCircleR = 0.085f;   /* in box units */

struct Glyph {
    std::vector<std::vector<ImVec2>> strokes;
    std::vector<ImVec2> circles;
};

/* little builders */
struct G {
    Glyph g;
    G& line(ImVec2 a, ImVec2 b)
    {
        g.strokes.push_back({ a, b });
        return *this;
    }
    G& poly(std::initializer_list<ImVec2> pts)
    {
        g.strokes.emplace_back(pts);
        return *this;
    }
    G& bez(ImVec2 p0, ImVec2 p1, ImVec2 p2, ImVec2 p3)
    {
        std::vector<ImVec2> s;
        for (int i = 0; i <= 20; i++) {
            const float t = i / 20.0f, u = 1 - t;
            s.push_back(ImVec2(u * u * u * p0.x + 3 * u * u * t * p1.x + 3 * u * t * t * p2.x + t * t * t * p3.x,
                               u * u * u * p0.y + 3 * u * u * t * p1.y + 3 * u * t * t * p2.y + t * t * t * p3.y));
        }
        g.strokes.push_back(std::move(s));
        return *this;
    }
    G& spiral(ImVec2 c, float r0, float r1, float turns, float start)
    {
        std::vector<ImVec2> s;
        const int n = (int)(turns * 40);
        for (int i = 0; i <= n; i++) {
            const float t = (float)i / n, a = start + t * turns * 2.0f * 3.14159265f, r = r0 + (r1 - r0) * t;
            s.push_back(ImVec2(c.x + std::cos(a) * r, c.y + std::sin(a) * r));
        }
        g.strokes.push_back(std::move(s));
        return *this;
    }
    G& o(ImVec2 p)
    {
        g.circles.push_back(p);
        return *this;
    }
};

using V = ImVec2;

std::array<Glyph, 26> build()
{
    std::array<Glyph, 26> a;
    /* A: crossing strokes, circles at all four ends */
    a[0] = G().line(V(0, 0), V(1, 1.3f)).line(V(1, 0), V(0, 1.3f)).o(V(0, 0)).o(V(1, 0)).o(V(0, 1.3f)).o(V(1, 1.3f)).g;
    /* B: a zigzag, circles where it starts and ends on the left */
    a[1] = G().poly({ V(0, 0.05f), V(1, 0.4f), V(0.15f, 0.65f), V(1, 0.9f), V(0, 1.25f) }).o(V(0, 0.05f)).o(V(0, 1.25f)).g;
    /* C: a table: top bar with circles, two legs */
    a[2] = G().line(V(0, 0.2f), V(1, 0.2f)).line(V(0.28f, 0.2f), V(0.28f, 1.3f)).line(V(0.72f, 0.2f), V(0.72f, 1.3f))
               .o(V(0, 0.2f)).o(V(1, 0.2f)).g;
    /* D: bar from a left circle, bending down on the right */
    a[3] = G().poly({ V(0, 0.2f), V(0.9f, 0.2f), V(0.9f, 1.3f) }).o(V(0, 0.2f)).g;
    /* E: a stem with a circle at its foot; an arc from a top-left circle to one lower right */
    a[4] = G().line(V(0.3f, 0.45f), V(0.3f, 1.25f)).bez(V(0, 0.05f), V(0.8f, -0.1f), V(1.05f, 0.35f), V(0.95f, 0.75f))
               .o(V(0.3f, 1.25f)).o(V(0, 0.05f)).o(V(0.95f, 0.75f)).g;
    /* F: diagonal up to the top-right corner, a bar into it, then down: an arrow */
    a[5] = G().line(V(0, 1.25f), V(1, 0.05f)).poly({ V(0, 0.05f), V(1, 0.05f), V(1, 0.9f) }).o(V(0, 1.25f)).o(V(0, 0.05f)).g;
    /* G: a stem with circles at both ends, a short arm to the left */
    a[6] = G().line(V(0.65f, 0.05f), V(0.65f, 1.25f)).line(V(0.65f, 0.65f), V(0.05f, 0.65f))
               .o(V(0.65f, 0.05f)).o(V(0.65f, 1.25f)).o(V(0.05f, 0.65f)).g;
    /* H: a gate with a circle on the left of its bar */
    a[7] = G().line(V(0, 0.1f), V(1, 0.1f)).line(V(0.3f, 0.1f), V(0.3f, 1.3f)).line(V(1, 0.1f), V(1, 1.3f)).o(V(0, 0.1f)).g;
    /* I, J: a triangle with circles at its corners */
    a[8] = G().poly({ V(0.5f, 0.05f), V(1, 1.25f), V(0, 1.25f), V(0.5f, 0.05f) }).o(V(0.5f, 0.05f)).o(V(1, 1.25f)).o(V(0, 1.25f)).g;
    a[9] = a[8];
    /* K: two circles on the left, a reversed C joining them */
    a[10] = G().bez(V(0, 0.1f), V(1.25f, 0.1f), V(1.25f, 1.2f), V(0, 1.2f)).o(V(0, 0.1f)).o(V(0, 1.2f)).g;
    /* L: three circles and three lines */
    a[11] = G().line(V(0, 0.6f), V(1, 0.05f)).line(V(0, 0.6f), V(1, 0.75f)).line(V(1, 0.75f), V(0, 1.25f))
                .o(V(0, 0.6f)).o(V(1, 0.05f)).o(V(1, 0.75f)).o(V(0, 1.25f)).g;
    /* M: a diagonal from a top-left circle; up from the bottom-left and down to a bottom-right circle */
    a[12] = G().line(V(0, 0.05f), V(0.55f, 0.75f)).poly({ V(0, 1.3f), V(1, 0.05f), V(1, 1.25f) }).o(V(0, 0.05f)).o(V(1, 1.25f)).g;
    /* N: from a top circle, down to the right and back to a bottom-left circle */
    a[13] = G().bez(V(0.35f, 0.05f), V(1.2f, 0.3f), V(1.1f, 1.0f), V(0, 1.25f)).o(V(0.35f, 0.05f)).o(V(0, 1.25f)).g;
    /* O, Q: a short arm from a left circle, a long sweep from a top-right circle */
    a[14] = G().line(V(0, 0.5f), V(0.5f, 0.68f)).bez(V(1, 0.05f), V(0.55f, 0.35f), V(0.55f, 0.95f), V(0.1f, 1.3f))
                .o(V(0, 0.5f)).o(V(1, 0.05f)).g;
    a[16] = a[14];
    /* P: a spiral from a centre circle out to a circle at the bottom left */
    a[15] = G().spiral(V(0.52f, 0.6f), 0.1f, 0.5f, 1.4f, 0.0f).o(V(0.52f, 0.6f)).g;
    {
        const auto& sp = a[15].strokes[0];
        a[15].circles.push_back(sp.back());
    }
    /* R: a hook from a top-left circle */
    a[17] = G().bez(V(0, 0.1f), V(1.2f, 0.0f), V(1.1f, 0.85f), V(0.55f, 1.3f)).o(V(0, 0.1f)).g;
    /* S: a wide, square-ish U with circles on top */
    a[18] = G().poly({ V(0, 0.05f), V(0, 1.05f), V(0.15f, 1.25f), V(0.85f, 1.25f), V(1, 1.05f), V(1, 0.05f) })
                .o(V(0, 0.05f)).o(V(1, 0.05f)).g;
    /* T: a round U with circles on top */
    a[19] = G().bez(V(0.05f, 0.05f), V(0.05f, 1.65f), V(0.95f, 1.65f), V(0.95f, 0.05f)).o(V(0.05f, 0.05f)).o(V(0.95f, 0.05f)).g;
    /* U, V: a stem with a circle on top */
    a[20] = G().line(V(0.5f, 0.05f), V(0.5f, 1.3f)).o(V(0.5f, 0.05f)).g;
    a[21] = a[20];
    /* W: a stem with circles at both ends */
    a[22] = G().line(V(0.5f, 0.05f), V(0.5f, 1.25f)).o(V(0.5f, 0.05f)).o(V(0.5f, 1.25f)).g;
    /* X: two diagonals and a base */
    a[23] = G().line(V(0, 0.05f), V(1, 1.25f)).line(V(1, 0.05f), V(0.5f, 0.65f)).line(V(0, 1.25f), V(1, 1.25f))
                .o(V(0, 0.05f)).o(V(1, 0.05f)).o(V(0, 1.25f)).g;
    /* Y: a trident: three circles on top, joined by a U */
    a[24] = G().bez(V(0, 0.05f), V(0, 1.55f), V(1, 1.55f), V(1, 0.05f)).line(V(0.5f, 0.05f), V(0.5f, 1.17f))
                .o(V(0, 0.05f)).o(V(0.5f, 0.05f)).o(V(1, 0.05f)).g;
    /* Z: a T with circles at the ends of its bar */
    a[25] = G().line(V(0, 0.1f), V(1, 0.1f)).line(V(0.5f, 0.1f), V(0.5f, 1.3f)).o(V(0, 0.1f)).o(V(1, 0.1f)).g;
    return a;
}

const std::array<Glyph, 26>& glyphs()
{
    static const std::array<Glyph, 26> g = build();
    return g;
}

/* '?': a hook from a top circle, and a circle for the dot. Our own sign,
 * in the same stroke-and-circle style as the letters. */
const Glyph& question_glyph()
{
    static const Glyph g = G()
                               .bez(V(0.78f, 0.08f), V(1.15f, 0.20f), V(1.05f, 0.70f), V(0.50f, 0.82f))
                               .o(V(0.78f, 0.08f))
                               .o(V(0.50f, 1.18f))
                               .g;
    return g;
}

const Glyph* glyph_for(char ch)
{
    if (ch == '?') return &question_glyph();
    const unsigned char c = (unsigned char)ch;
    if (std::isalpha(c)) return &glyphs()[(unsigned)(std::toupper(c) - 'A')];
    return nullptr;
}

float dist(ImVec2 a, ImVec2 b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)); }

/* moves p towards q by d */
ImVec2 toward(ImVec2 p, ImVec2 q, float d)
{
    const float l = dist(p, q);
    if (l <= 1e-5f) return p;
    return ImVec2(p.x + (q.x - p.x) / l * d, p.y + (q.y - p.y) / l * d);
}

}   // namespace

static float advance(float h) { return h * kAspect * 1.45f; }
static float space(float h) { return h * kAspect * 1.1f; }

bool is_glyph(char ch) { return glyph_for(ch) != nullptr; }

float line_width(float h, const char* t, const char* end)
{
    if (!end) end = t + std::strlen(t);
    float w = 0.0f;
    for (const char* p = t; p < end; p++) w += is_glyph(*p) ? advance(h) : space(h);
    return w > 0.0f ? w - (advance(h) - h * kAspect) : 0.0f;
}

float draw_glyph(ImDrawList* dl, ImVec2 pos, float h, ImU32 col, char ch, float angle_rad)
{
    const Glyph* gp = glyph_for(ch);
    if (!gp) return space(h);
    const Glyph& g = *gp;
    const float unit = h / kBoxH;
    const float sx = h * kAspect;
    const float th = std::max(1.0f, h * 0.045f);
    const float r = kCircleR * unit;
    const ImVec2 pivot(pos.x + sx * 0.5f, pos.y + h * 0.5f);
    const float ca = std::cos(angle_rad), sa = std::sin(angle_rad);
    auto P = [&](ImVec2 v) {
        ImVec2 q(pos.x + v.x * sx, pos.y + v.y * unit);
        if (angle_rad == 0.0f) return q;
        const float dx = q.x - pivot.x, dy = q.y - pivot.y;
        return ImVec2(pivot.x + ca * dx - sa * dy, pivot.y + sa * dx + ca * dy);
    };
    for (const auto& s : g.strokes) {
        std::vector<ImVec2> pts;
        pts.reserve(s.size());
        for (const ImVec2& v : s) pts.push_back(P(v));
        for (const ImVec2& c : g.circles) {
            const ImVec2 cp = P(c);
            if (pts.size() >= 2 && dist(pts.front(), cp) < 0.5f) pts.front() = toward(pts.front(), pts[1], r);
            if (pts.size() >= 2 && dist(pts.back(), cp) < 0.5f) pts.back() = toward(pts.back(), pts[pts.size() - 2], r);
        }
        dl->AddPolyline(pts.data(), (int)pts.size(), col, th, ImDrawFlags_None);
    }
    for (const ImVec2& c : g.circles) dl->AddCircle(P(c), r, col, 12, th);
    return advance(h);
}

float draw_line(ImDrawList* dl, ImVec2 pos, float h, ImU32 col, const char* t, const char* end)
{
    if (!end) end = t + std::strlen(t);
    float x = pos.x;
    for (const char* p = t; p < end; p++) {
        if (!is_glyph(*p)) {
            x += space(h);
            continue;
        }
        draw_glyph(dl, ImVec2(x, pos.y), h, col, *p, 0.0f);
        x += advance(h);
    }
    return x - pos.x;
}

/* ---------------------------------------------------------------- drifting letters */

void DriftField::reset()
{
    letters_.clear();
    reversals_.clear();
    last_mouse_ = ImVec2(-1, -1);
    last_delta_ = ImVec2(0, 0);
    why_t_ = 0.0f;
    rng_ = 1;
}

float DriftField::rnd()
{
    rng_ = rng_ * 1664525u + 1013904223u;
    return (rng_ >> 8) * (1.0f / 16777216.0f);
}

void DriftField::wander_target(Letter& L)
{
    const float w = area_max_.x - area_min_.x, h = area_max_.y - area_min_.y;
    L.home = ImVec2(area_min_.x + 0.08f * w + rnd() * 0.84f * w, area_min_.y + 0.10f * h + rnd() * 0.80f * h);
}

void DriftField::seed_letters(ImVec2 a, ImVec2 b)
{
    area_min_ = a;
    area_max_ = b;
    letters_.clear();
    const char* pool = "ABCDEFGHKLMNOPRSTWYZ";
    const int n = 22;
    letters_.resize((size_t)n);
    for (int i = 0; i < n; i++) {
        Letter& L = letters_[(size_t)i];
        L.ch = pool[(int)(rnd() * 20.0f) % 20];
        wander_target(L);
        L.pos = L.home;
        L.vel = ImVec2((rnd() - 0.5f) * 12.0f, (rnd() - 0.5f) * 10.0f);
        L.ang = (rnd() - 0.5f) * 0.4f;
        L.ang_vel = (rnd() - 0.5f) * 0.25f;
        L.h = 18.0f + rnd() * 14.0f;
        L.phase = rnd() * 6.28318f;
        L.forming = false;
    }
}

void DriftField::trigger_why(ImVec2 centre)
{
    why_t_ = kWhyHold;
    why_centre_ = centre;
    const char* word = "WHY?";
    /* spread the four glyphs as a short line, centred */
    float h = 42.0f;
    const float total = line_width(h, word);
    ImVec2 p(centre.x - total * 0.5f, centre.y - h * 0.5f);
    for (int i = 0; i < 4 && i < (int)letters_.size(); i++) {
        Letter& L = letters_[(size_t)i];
        L.ch = word[i];
        L.forming = true;
        L.h = h;
        L.home = p;
        L.ang_vel = 0.0f;
        p.x += (word[i] == '?' || is_glyph(word[i])) ? (h * kAspect * 1.45f) : (h * kAspect * 1.1f);
    }
    for (int i = 4; i < (int)letters_.size(); i++) {
        letters_[(size_t)i].forming = false;
        wander_target(letters_[(size_t)i]);
    }
}

void DriftField::update(float dt, ImVec2 mouse, ImVec2 a, ImVec2 b)
{
    if (b.x - a.x < 80.0f || b.y - a.y < 80.0f) return;
    const bool area_changed = (a.x != area_min_.x || a.y != area_min_.y || b.x != area_max_.x || b.y != area_max_.y);
    if (letters_.empty() || (area_changed && why_t_ <= 0.0f && letters_.empty())) seed_letters(a, b);
    else if (letters_.empty()) seed_letters(a, b);
    area_min_ = a;
    area_max_ = b;

    /* shake: several rapid direction reversals within about a second */
    if (mouse.x > -1e5f && last_mouse_.x > -1e5f) {
        const ImVec2 d(mouse.x - last_mouse_.x, mouse.y - last_mouse_.y);
        const float sp = std::sqrt(d.x * d.x + d.y * d.y);
        if (sp > 6.0f) {
            const float dot = d.x * last_delta_.x + d.y * last_delta_.y;
            const float prev = std::sqrt(last_delta_.x * last_delta_.x + last_delta_.y * last_delta_.y);
            if (prev > 6.0f && dot < -0.15f * sp * prev) reversals_.push_back(0.0f);
            last_delta_ = d;
        }
    }
    if (mouse.x > -1e5f) last_mouse_ = mouse;
    if (!shake_enabled_) reversals_.clear();
    for (float& t : reversals_) t += dt;
    while (!reversals_.empty() && reversals_.front() > 1.0f) reversals_.erase(reversals_.begin());
    if (why_t_ <= 0.0f && reversals_.size() >= 4) {
        trigger_why(ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.42f));
        reversals_.clear();
    }

    if (why_t_ > 0.0f) {
        why_t_ -= dt;
        if (why_t_ <= 0.0f) {
            why_t_ = 0.0f;
            for (Letter& L : letters_) {
                L.forming = false;
                wander_target(L);
                L.ang_vel = (rnd() - 0.5f) * 0.25f;
            }
        }
    }

    for (Letter& L : letters_) {
        L.phase += dt;
        ImVec2 target = L.home;
        if (!L.forming) {
            target.x += std::sin(L.phase * 0.7f + L.h) * 18.0f;
            target.y += std::cos(L.phase * 0.5f) * 14.0f;
        }
        const float k = L.forming ? 3.2f : 0.7f;
        L.vel.x += (target.x - L.pos.x) * k * dt - L.vel.x * 1.8f * dt;
        L.vel.y += (target.y - L.pos.y) * k * dt - L.vel.y * 1.8f * dt;
        L.pos.x += L.vel.x * dt * 60.0f * 0.18f;
        L.pos.y += L.vel.y * dt * 60.0f * 0.18f;
        if (L.forming) L.ang += (0.0f - L.ang) * std::min(1.0f, dt * 4.0f);
        else L.ang += L.ang_vel * dt;
    }
}

void DriftField::draw(ImDrawList* dl, ImU32 colour, bool forming_only) const
{
    for (const Letter& L : letters_) {
        if (forming_only != L.forming) continue;
        const float boost = (L.forming && why_t_ > 0.0f) ? 1.7f : 1.0f;
        const int a = (int)(((colour >> IM_COL32_A_SHIFT) & 0xFF) * boost);
        const ImU32 c = (colour & ~IM_COL32_A_MASK) | ((ImU32)std::min(a, 255) << IM_COL32_A_SHIFT);
        draw_glyph(dl, L.pos, L.h, c, L.ch, L.ang);
    }
}

}   // namespace celestial
}   // namespace dod3ui
