// Params.h - knob list, articulations (keyswitches) and presets shared by processor and editor
#pragma once
#include <cmath>

namespace gp
{
// ---------------------------------------------------------------- articulations = keyswitches
// Keyswitch note = index (MIDI note 0..13 = C0..C#1 in FL Studio's naming, where middle C = C5)
enum Art
{
    Pluck = 0, Muted, Harmonic, Tremolo, Sweep, SlideUp, SlideDown,
    BendBack, PushBend, Vibrato, Gliss, Legato, Slap, Soft, NumArts
};

struct ArtInfo { const char* zh; const char* en; };
inline const ArtInfo kArts[NumArts] = {
    { "单弹", "PLUCK" },     { "闷音", "MUTED" },     { "泛音", "HARMONIC" },  { "轮指", "TREMOLO" },
    { "扫弦", "SWEEP" },     { "上滑", "SLIDE UP" },  { "下滑", "SLIDE DOWN" }, { "回滑", "BEND BACK" },
    { "推弦", "PUSH BEND" }, { "揉弦", "VIBRATO" },   { "滑音", "GLISS" },      { "连音", "LEGATO" },
    { "拍弦", "SLAP" },      { "托弹", "SOFT" } };

constexpr int kLowestPlayable  = 45;   // A2 (standard) - the lowest open string
constexpr int kHighestPlayable = 100;

// ---------------------------------------------------------------- knobs
enum Fmt { Percent, Times, Seconds, Hertz, Millis, Decibels, Position };

struct KnobDef
{
    const char* id; const char* zh; const char* en;
    float lo, hi, def, skewMid;      // skewMid > 0: value that sits at the middle of the knob
    Fmt fmt;
    int group;                       // 0 tone, 1 body, 2 playing
};

constexpr int kNumKnobs = 17;
inline const KnobDef kKnobs[kNumKnobs] = {
    // ---- TONE
    { "brightness", "音色", "BRIGHTNESS", 0.f, 1.f, 0.70f, 0.f, Percent, 0 },
    { "twang",      "铮鸣", "TWANG",      0.f, 1.f, 0.55f, 0.f, Percent, 0 },
    { "metal",      "钢弦", "METAL",      0.f, 1.f, 0.70f, 0.f, Percent, 0 },
    { "pick",       "义甲", "PICK",       0.f, 1.f, 0.75f, 0.f, Percent, 0 },
    { "strike",     "打击", "STRIKE",     0.f, 1.f, 0.60f, 0.f, Percent, 0 },
    // ---- BODY
    { "thin",       "清透", "THIN",       0.f, 1.f, 0.60f, 0.f, Percent, 1 },
    { "resonance",  "共鸣", "RESONANCE",  0.f, 1.f, 0.40f, 0.f, Percent, 1 },
    { "soundboard", "箱体", "SOUNDBOARD", 0.f, 1.f, 0.45f, 0.f, Percent, 1 },
    { "sympathetic","共振", "SYMPATHY",   0.f, 1.f, 0.25f, 0.f, Percent, 1 },
    { "hall",       "混响", "HALL",       0.f, 1.f, 0.00f, 0.f, Percent, 1 },
    // ---- PLAYING
    { "sustain",    "余韵", "SUSTAIN",    0.3f, 3.f, 1.00f, 1.0f, Times, 2 },
    { "pluckpos",   "拨位", "PLUCK POS",  0.f, 1.f, 0.27f, 0.f, Position, 2 },
    { "release",    "止音", "RELEASE",    0.05f, 3.f, 0.35f, 0.4f, Seconds, 2 },
    { "tremrate",   "摇速", "TREM RATE",  4.f, 24.f, 14.f, 0.f, Hertz, 2 },
    { "slidems",    "滑速", "SLIDE SPEED",30.f, 1000.f, 400.f, 300.f, Millis, 2 },
    { "human",      "人感", "HUMAN",      0.f, 1.f, 0.50f, 0.f, Percent, 2 },
    { "output",     "音量", "OUTPUT",     -24.f, 6.f, 0.f, 0.f, Decibels, 2 },
};

constexpr const char* kArtId = "art";

// ---------------------------------------------------------------- presets (same order as kKnobs)
struct Preset { const char* name; float v[kNumKnobs]; };
inline const Preset kPresets[] = {
    { "Steel Pick",      { .70f,.55f,.70f,.75f,.60f,  .60f,.40f,.45f,.25f,0.f,   1.0f,.27f,.35f,14.f,400.f,.50f, 0.f } },
    { "Nylon Soft",      { .45f,.30f,.25f,.30f,.25f,  .45f,.45f,.55f,.35f,0.f,   1.2f,.40f,.50f,12.f,450.f,.50f, 0.f } },
    { "Bright Solo",     { .90f,.75f,.90f,.90f,.75f,  .70f,.35f,.40f,.20f,.10f,  0.9f,.20f,.30f,15.f,350.f,.40f, 0.f } },
    { "Dry Studio",      { .65f,.45f,.65f,.70f,.55f,  .75f,.25f,.30f,.10f,0.f,   0.8f,.27f,.20f,14.f,400.f,.30f, 0.f } },
    { "Warm Room",       { .50f,.40f,.55f,.55f,.40f,  .40f,.55f,.65f,.45f,.30f,  1.3f,.30f,.60f,13.f,420.f,.60f,-1.f } },
    { "Percussive Bite", { .85f,.60f,.80f,.95f,.95f,  .65f,.30f,.35f,.15f,0.f,   0.7f,.15f,.18f,16.f,300.f,.60f, 0.f } },
};
constexpr int kNumPresets = (int) (sizeof (kPresets) / sizeof (kPresets[0]));
}
