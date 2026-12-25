#pragma once
#include "VuFaderEngine.h"

// ============================================================================
//  Filtre TPT du 2e ordre (Butterworth). Deux passages = Linkwitz-Riley 24 dB/oct.
// ============================================================================
struct Tpt2
{
    float s1 = 0.0f, s2 = 0.0f;
    static constexpr float k = 1.41421356f;

    struct Out { float lp, bp, hp; };

    inline Out process (float x, float g) noexcept
    {
        const float h  = 1.0f / (1.0f + g * (g + k));
        const float hp = (x - (g + k) * s1 - s2) * h;
        const float bp = g * hp + s1;
        const float lp = g * bp + s2;
        s1 = g * hp + bp;
        s2 = g * bp + lp;
        return { lp, bp, hp };
    }
    void reset() { s1 = s2 = 0.0f; }
};

// Séparation grave / aigu, 24 dB/oct. grave + aigu = passe-tout (niveau intact)
struct Lr4Split
{
    Tpt2 a, l, h;
    inline void process (float x, float g, float& low, float& high) noexcept
    {
        const auto o = a.process (x, g);
        low  = l.process (o.lp, g).lp;
        high = h.process (o.hp, g).hp;
    }
    void reset() { a.reset(); l.reset(); h.reset(); }
};

// Le même passe-tout que la somme grave + aigu ci-dessus
struct Lr4Allpass
{
    Tpt2 a;
    inline float process (float x, float g) noexcept
    {
        return x - 2.0f * Tpt2::k * a.process (x, g).bp;
    }
    void reset() { a.reset(); }
};

// ============================================================================
//  Séparateur 4 bandes, compensé en phase : la somme des 4 bandes a
//  exactement le niveau du signal d'origine à toutes les fréquences.
// ============================================================================
class BandSplitter
{
public:
    void prepare (double sampleRate) { sr = (float) sampleRate; reset(); }

    void reset()
    {
        for (auto& c : ch) { c.mid.reset(); c.lo.reset(); c.hi.reset(); c.apLo.reset(); c.apHi.reset(); }
    }

    void setFrequencies (float f1, float f2, float f3) noexcept
    {
        g1 = coef (f1); g2 = coef (f2); g3 = coef (f3);
    }

    inline void process (int channel, float x, float* bands) noexcept
    {
        auto& c = ch[channel];
        float low, high;
        c.mid.process (x, g2, low, high);
        c.lo.process (c.apLo.process (low,  g3), g1, bands[0], bands[1]);
        c.hi.process (c.apHi.process (high, g1), g3, bands[2], bands[3]);
    }

private:
    float coef (float f) const noexcept
    {
        return std::tan (3.14159265f * std::min (f, 0.45f * sr) / sr);
    }

    struct Channel { Lr4Split mid, lo, hi; Lr4Allpass apLo, apHi; };
    Channel ch[2];
    float sr = 48000.0f, g1 = 0.01f, g2 = 0.07f, g3 = 0.3f;
};

// ============================================================================
//  Retard simple, aligné sur l'anticipation (1,5 ms) du VU Fader
// ============================================================================
class AlignDelay
{
public:
    void prepare (int samples) { buf.assign ((size_t) samples + 1, 0.0f); pos = 0; }
    inline float process (float x) noexcept
    {
        buf[(size_t) pos] = x;
        pos = (pos + 1) % (int) buf.size();
        return buf[(size_t) pos];
    }
private:
    std::vector<float> buf { 0.0f };
    int pos = 0;
};
