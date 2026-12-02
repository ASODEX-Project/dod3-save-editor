/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 *
 * mascot.h -- the two corner companions, drawn from sprite sheets made by
 * FaaSNER (Zero is fan art; Bloom is the project's own ink spirit). Every
 * emotion is a frame of the sheet; code only moves, tilts and slides them.
 * They take turns: the one nearer the cursor reacts, the other idles.
 * Zero bites if the user maxes everything too fast, then leaves until the
 * program is restarted; Bloom looks scared. No mini-game.
 *
 * 1.3.2: Bloom can be picked up (by her body: happy or scared; by her flower:
 * she struggles, and either breaks free or Zero cuts the window's close
 * button with a sword and the program "crashes" after the editor has kept the
 * unsaved edits, see recovery.h). Dragged close to Zero, Bloom is taken and
 * hidden behind her.
 */
#pragma once

#include "imgui.h"

namespace dod3ui {

enum class MascotId { Bloom, Zero };

enum class MascotMood {
    Idle,
    Hover,       /* the cursor rests on them: smile */
    Pet,         /* side-to-side wiggle over them: cat face, maybe a tongue */
    Sad,         /* the cursor is over the window's close button */
    Plead,       /* Bloom: sad/pleading eyes (close button, own toggle) */
    Peek,        /* a fast approach: scared, slips behind the frame and peeks */
    Angry,       /* Zero, sometimes, when the cursor comes close */
    Kick,        /* ...followed by a kick at the cursor */
    Hidden,      /* Zero sulks behind the window frame for a moment */
    Skeptical,   /* the user just edited a value */
    Happy,       /* a save just succeeded */
    Scared,      /* Bloom, while Zero is biting */
    Dizzy,       /* Bloom, after the cursor was shaken */
    Bite,
    Gone,
    Glitch,      /* Zero's click easter egg: the pixelated 1.2.0 Zero */
    Wilted,      /* Bloom's click easter egg: wilts, falls over, revives */
    Judge,       /* Bloom, after a long time without input: the calm, disapproving look */
    Carried,     /* Bloom is held and dragged (happy, scared or dizzy by speed) */
    Dropped,     /* Bloom was let go and is falling / bouncing */
    Struggle,    /* Bloom is held by her flower: angry/scared, wiggling to break free */
    Offended,    /* Bloom broke free (or was let go) and sulks */
    Suspicious,  /* Zero: Bloom is brought close, a sideways look */
    Reach,       /* Zero: reaches out an arm and takes Bloom */
    Guard,       /* Zero: Bloom is hidden behind her */
    Snatched,    /* Bloom: pulled behind Zero by the arm */
    Sheltered,   /* Bloom: peeking from behind Zero */
    Sword        /* Zero: draws a sword, jumps to the close button, slashes (the crash egg) */
};

class Mascots {
public:
    void draw(ImDrawList* dl, ImVec2 vp_min, ImVec2 vp_max, ImVec2 mouse, double now);

    void set_enabled(bool bloom, bool zero);
    bool bloom_enabled() const { return bloom_on_; }
    bool zero_enabled() const { return zero_on_; }

    MascotId active() const { return active_; }

    /* Zero jumps at the cursor, bites, and leaves; Bloom is scared. Once. */
    void bite(double now);
    bool zero_biting(double now) const;
    bool zero_gone(double now) const;
    bool zero_has_bitten() const { return bite_start_ >= 0.0; }

    void set_close_hovered(bool v) { close_hovered_ = v; }
    /* the Companions checkbox of one of them is hovered: they plead */
    void set_toggle_hovered(int which) { toggle_hovered_ = which; }   /* -1 none, 0 Bloom, 1 Zero */
    void on_value_edited(double now);
    void on_saved(double now);
    void on_shake(double now);                 /* the cursor was shaken: Bloom gets dizzy */
    void on_click(MascotId who, double now);   /* a click on a companion (6+ quick ones: easter egg) */
    /* The left button went down on a companion. A press that stays put and is released
     * quickly is a click; a press that moves picks Bloom up, and makes Zero beat up the cursor. */
    void on_press(MascotId who, ImVec2 mouse, double now);
    void note_input(double now) { last_input_ = now; }
    bool bloom_carried() const { return carry_.s == Carry::Held || carry_.s == Carry::Pulled; }
    bool bloom_away() const { return carry_.s != Carry::Home; }
    /* Bloom is held by her flower (as opposed to her body) */
    bool flower_grabbed() const { return carry_.s == Carry::Pulled; }
    ImVec2 flower_min() const { return flower_min_; }
    ImVec2 flower_max() const { return flower_max_; }
    /* Bloom is behind Zero, and Zero is taking her there / guarding her */
    bool bloom_sheltered() const { return carry_.s == Carry::Hiding; }
    bool zero_protecting() const { return snatch_.on || carry_.s == Carry::Hiding; }
    /* 0 happy, 1 scared, 2 dizzy */
    int carry_face() const { return carry_.face; }
    ImVec2 bloom_look() const { return look_; }
    /* frame drawn last: 0 calm 1 smile 2 cat 3 tongue 4 angry 5 kick 6 sad 7 scared 8 dead 9 plea 10 dizzy
     * (Bloom only: 11 cheerful, 12 and 13 feet-less smile and cat) */
    int bloom_frame() const { return b_.shown; }
    int zero_frame() const { return z_.shown; }
    void set_judge_after(double seconds) { judge_after_ = seconds; }
    void set_away_time(double seconds) { away_time_ = seconds; }
    void set_hide_time(double seconds) { hide_time_ = seconds; }
    /* chance (0..1) that Bloom breaks free of the flower grip by herself; Zero steps in otherwise */
    void set_free_chance(float p) { free_chance_ = p; }
    void reseed(unsigned seed) { rng_ = seed ? seed : 1u; }  // the app seeds from the clock; tests keep the fixed default

    /* The crash egg. Zero is about to jump to the close button: the host must keep the unsaved edits
     * (write the recovery file) and say how it went with crash_save_done; nothing closes before that.
     * If the edits could not be kept, Zero puts the sword away and nothing is closed. */
    bool take_save_request();
    void crash_save_done(bool ok, double now);
    bool crash_active() const { return crash_.on; }
    bool crash_aborted() const { return crash_.aborted; }
    /* 0 none, 1 draws the sword, 2 jumps, 3 slashes, 4 frozen, 5 glitching */
    int crash_phase() const;
    /* the scene is over and the edits are kept: the program should close now */
    bool crash_quit() const { return crash_.on && crash_.quit && crash_.resolved && crash_.ok; }
    /* Window shake (pixels, to add to the window's place) and screen-glitch strength (0..1) */
    ImVec2 window_shake(double now) const;
    float glitch_amount(double now) const;
    /* tears horizontal bands of the finished frame sideways (call between ImGui::Render and the backend) */
    void apply_glitch(ImDrawData* dd, double now) const;
    /* test/preview: start the crash scene right away */
    void force_crash(double now);

    /* test/preview hooks: start a reaction directly */
    void force_mood(MascotId who, MascotMood mood, double now);

    MascotMood bloom_mood() const { return b_.mood; }
    MascotMood zero_mood() const { return z_.mood; }
    bool zero_glitched(double now) const { return z_.egg_at >= 0.0 && now - z_.egg_at < kGlitchTime; }
    bool bloom_wilted(double now) const { return b_.egg_at >= 0.0 && now - b_.egg_at < kWiltTime; }

    /* on-screen boxes of the visible sprites (for hit testing and hover) */
    ImVec2 bloom_min() const { return b_.hit_min; }
    ImVec2 bloom_max() const { return b_.hit_max; }
    ImVec2 zero_min() const { return z_.hit_min; }
    ImVec2 zero_max() const { return z_.hit_max; }
    bool bloom_visible() const { return b_.visible; }
    bool zero_visible() const { return z_.visible; }

    /* Space to keep at the bottom of the drop zone / content so the
     * companions do not sit on the dashed border. 0 when both are off. */
    float reserved_bottom() const;
    /* width each one takes from its corner, for the footer text */
    float left_extent() const;
    float right_extent(double now) const;

    static constexpr double kBiteTime = 1.6;
    static constexpr double kGlitchTime = 30.0;
    static constexpr double kWiltTime = 7.5;
    static constexpr double kHideTime = 2.0;
    static constexpr double kJudgeAfter = 60.0;   /* seconds without input before Bloom judges you */
    static constexpr double kCrashLength = 3.55;  /* the crash scene, from the sword to the close */

private:
    struct Pal {
        MascotMood mood = MascotMood::Idle;
        double mood_until = 0.0;       /* timed moods (Skeptical, Happy, Kick...) */
        int seq_kicks = 1;             /* Zero's anger: how many kicks, and whether she then hides */
        bool seq_hide = true;
        float seq_angry = 0.55f;
        float kick_phase = 0.0f;       /* 0..1 within the current kick */
        int kick_idx = -1;
        double mood_at = 0.0;
        float slide = 0.0f;            /* 0 visible .. 1 fully behind the frame */
        float bob = 0.0f;
        bool hovered = false, was_near = false;
        double near_cooldown = 0.0;
        /* petting: direction reversals of the cursor while over them */
        float last_dx = 0.0f;
        int reversals = 0;
        double reversal_at = -10.0, pet_until = -10.0;
        bool tongue = false;
        /* click easter egg */
        int clicks = 0;
        double click_at = -10.0, egg_at = -1.0;
        /* last placement */
        ImVec2 feet = ImVec2(0, 0);
        ImVec2 home = ImVec2(0, 0);    /* the corner spot (feet) */
        float scale = 1.0f;
        ImVec2 hit_min = ImVec2(0, 0), hit_max = ImVec2(0, 0);
        bool visible = false;
        mutable int shown = 0;         /* frame index drawn last (tests, previews) */
    };

    bool bloom_on_ = true, zero_on_ = true;
    MascotId active_ = MascotId::Zero;
    bool close_hovered_ = false;
    int toggle_hovered_ = -1;

    double bite_start_ = -1.0;
    ImVec2 bite_target_ = ImVec2(0, 0);
    double edit_at_ = -100.0, save_at_ = -100.0, dizzy_at_ = -100.0, kick_fx_at_ = -100.0;
    ImVec2 kick_fx_pos_ = ImVec2(0, 0);
    double puff_at_[2] = { -100.0, -100.0 };
    ImVec2 puff_pos_[2] = { ImVec2(0, 0), ImVec2(0, 0) };

    /* shared motion */
    ImVec2 last_mouse_ = ImVec2(-1e6f, -1e6f);
    ImVec2 mouse_vel_ = ImVec2(0, 0);
    float mouse_speed_ = 0.0f;
    float shake_last_dx_ = 0.0f, shake_travel_ = 0.0f;
    int shake_reversals_ = 0;
    double shake_at_ = -10.0;
    unsigned rng_ = 0x9E3779B9u;

    /* Bloom can be picked up and put down anywhere; she stays a while, then walks home. */
    struct Carry {
        enum State { Home, Held, Pulled, Falling, Away, Walking, Snatched, Hiding } s = Home;
        ImVec2 pos = ImVec2(0, 0);     /* feet, while not at home */
        ImVec2 grab = ImVec2(0, 0);
        ImVec2 vel = ImVec2(0, 0);
        float vy = 0.0f;
        float lift = 0.0f;             /* extra visual lift while held, 0..1 */
        float squash = 0.0f;
        float meter = 0.0f;            /* dizziness meter */
        double fast_at = -10.0;
        double since = 0.0;            /* when she was put down / last bothered */
        int face = 0;
        int bounces = 0;
        bool flip = false;
    } carry_;
    /* Bloom held by her flower: when she breaks free or Zero steps in */
    struct Pull {
        double t0 = 0.0, free_at = -1.0, zero_at = -1.0;
    } pull_;
    float free_chance_ = 0.45f;
    double hide_time_ = 8.0, hide_until_ = 0.0, snatch_cd_ = 0.0, offended_until_ = -1.0;
    double pop_at_ = -100.0, last_now_ = 0.0;
    ImVec2 pop_pos_ = ImVec2(0, 0);
    ImVec2 flower_min_ = ImVec2(0, 0), flower_max_ = ImVec2(0, 0);
    /* Zero takes Bloom that is brought close and hides her behind herself */
    struct Snatch {
        bool on = false;
        double t0 = 0.0;
        ImVec2 from = ImVec2(0, 0);    /* Bloom's feet when she was taken */
        ImVec2 hand = ImVec2(0, 0);    /* where Zero's hand is (screen) */
        float reach = 0.0f;            /* 0..1: how far the arm is out */
        bool grabbed = false;
    } snatch_;
    /* Zero cuts the close button */
    struct Crash {
        bool on = false, save_pending = false, resolved = false, ok = false, aborted = false, quit = false;
        double t0 = 0.0;
    } crash_;
    struct Press {
        bool on = false, moved = false, flower = false;
        MascotId who = MascotId::Bloom;
        ImVec2 at = ImVec2(0, 0);
        double t = 0.0;
    } press_;
    double last_input_ = -1.0;
    double judge_after_ = kJudgeAfter, away_time_ = 20.0;
    ImVec2 look_ = ImVec2(0, 0);       /* Bloom's gaze, -1..1 */

    Pal b_, z_;
    float last_vp_h_ = 766.0f;
    ImVec2 vp_min_ = ImVec2(0, 0), vp_max_ = ImVec2(0, 0);

    float rnd();
    void tick_motion(ImVec2 mouse, double now);
    void update_pal(Pal& p, MascotId who, ImVec2 mouse, double now);
    void place(ImVec2 vp_min, ImVec2 vp_max);
    void update_carry(ImVec2 mouse, double now);
    void update_press(ImVec2 mouse, double now);
    void start_refuse(ImVec2 mouse, double now);
    bool bloom_grabbable(double now) const;
    bool zero_available(double now) const;
    void begin_pull(ImVec2 mouse, double now);
    void break_free(ImVec2 mouse, double now);
    void start_crash(double now);
    void update_snatch(ImVec2 mouse, double now);
    void update_crash(double now);
    void draw_crash(ImDrawList* dl, ImVec2 mouse, double now);
    ImVec2 shelter_feet() const;
    void compute_hit(Pal& p, MascotId who);
    void draw_pal(ImDrawList* dl, const Pal& p, MascotId who, ImVec2 mouse, double now);
    void draw_bite(ImDrawList* dl, ImVec2 mouse, double now);
    void draw_effects(ImDrawList* dl, double now);
};

}   // namespace dod3ui
