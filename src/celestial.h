/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 *
 * celestial.h -- a "Celestial Alphabet"-style script, drawn as vectors:
 * strokes ending in small hollow circles. Our own approximations of the
 * occult alphabet's letter shapes (no font file). A-Z and a '?' we invented
 * in the same style; other characters become spaces.
 */
#pragma once

#include "imgui.h"

#include <vector>

namespace dod3ui {
namespace celestial {

/* Width of a glyph cell, as a fraction of the glyph height. */
constexpr float kAspect = 0.62f;

/* Draws one line of text with its top-left at pos; height = glyph height in
 * pixels. Returns the width drawn. */
float draw_line(ImDrawList* dl, ImVec2 pos, float height, ImU32 colour, const char* text, const char* text_end = nullptr);

/* One glyph, top-left at pos. angle_rad rotates it around the glyph centre. */
float draw_glyph(ImDrawList* dl, ImVec2 pos, float height, ImU32 colour, char ch, float angle_rad = 0.0f);

/* The width draw_line would use. */
float line_width(float height, const char* text, const char* text_end = nullptr);

bool is_glyph(char ch);

/* Faint letters that drift behind the panels once a save is open. Shaking
 * the cursor gathers them into "WHY?" for a few seconds. */
class DriftField {
public:
    /* while the cursor pets a companion its wiggle is not a "shake" */
    void set_shake_enabled(bool on) { shake_enabled_ = on; }
    void reset();
    void update(float dt, ImVec2 mouse, ImVec2 area_min, ImVec2 area_max);
    void draw(ImDrawList* dl, ImU32 colour, bool forming_only = false) const;
    void trigger_why(ImVec2 centre);
    bool why_active() const { return why_t_ > 0.0f; }
    int reversal_count() const { return (int)reversals_.size(); }

    static constexpr float kWhyHold = 3.2f;

private:
    bool shake_enabled_ = true;
    struct Letter {
        char ch = 'A';
        ImVec2 pos = ImVec2(0, 0);
        ImVec2 vel = ImVec2(0, 0);
        ImVec2 home = ImVec2(0, 0);   /* a slow wander target */
        float ang = 0.0f, ang_vel = 0.0f;
        float h = 22.0f;
        float phase = 0.0f;
        bool forming = false;
    };
    std::vector<Letter> letters_;
    std::vector<float> reversals_;    /* times of recent direction flips */
    ImVec2 last_mouse_ = ImVec2(-1, -1);
    ImVec2 last_delta_ = ImVec2(0, 0);
    float why_t_ = 0.0f;
    ImVec2 why_centre_ = ImVec2(0, 0);
    ImVec2 area_min_ = ImVec2(0, 0), area_max_ = ImVec2(0, 0);
    unsigned rng_ = 1;

    float rnd();
    void seed_letters(ImVec2 a, ImVec2 b);
    void wander_target(Letter& L);
};

}   // namespace celestial
}   // namespace dod3ui
