#pragma once
#include "VuNeedle.h"
#include <vector>

// ============================================================================
//  Moteur du VU Fader (version A : le gain ne fait que baisser)
//
//  Deux lectures du même signal :
//   - lecture RAPIDE : suit le vrai signal (crête, attaque ~0,3 ms)
//   - lecture VU     : l'aiguille, lente et modérée (INERTIE / RETOUR)
//  Quand la lecture rapide dépasse l'aiguille (attaque d'un coup), le gain
//  baisse de l'écart en dB, multiplié par la PONDÉRATION, sans dépasser
//  TRANSIENT GUARD. Sur un son tenu, les deux lectures se rejoignent et le
//  gain revient à 0 dB.
//  Un petit retard (lookahead 1,5 ms) sur le signal audio permet au gain
//  d'être en place au tout début du coup, sans claquement.
// ============================================================================
class VuFaderEngine
{
public:
    static constexpr float kLookaheadMs = 1.5f;

    void prepare (double sampleRate, int numChannels)
    {
        sr = (float) sampleRate;
        needle.prepare (sampleRate);
        lookahead = (int) std::lround (kLookaheadMs * 0.001 * sampleRate);
        delay.assign ((size_t) std::max (1, numChannels), std::vector<float> ((size_t) lookahead + 1, 0.0f));
        writePos = 0;
        fastAtt  = 1.0f - std::exp (-1.0f / (0.0003f * sr));   // 0,3 ms
        fastRel  = 1.0f - std::exp (-1.0f / (0.060f  * sr));   // 60 ms
        gainSmooth = 1.0f - std::exp (-1.0f / (0.0005f * sr)); // 0,5 ms
        reset();
    }

    void reset()
    {
        needle.reset();
        fast = 0.0f;
        gainDbState = 0.0f;
        for (auto& d : delay) std::fill (d.begin(), d.end(), 0.0f);
    }

    int getLatencySamples() const { return lookahead; }

    void setParameters (float inertiaMs, float returnMs, float weight01, float guardDb)
    {
        needle.setParameters (inertiaMs, returnMs, 0.81f);
        weight = weight01;
        guard = guardDb;
    }

    // Traite un échantillon multicanal (in-place). Renvoie le gain appliqué en dB.
    inline float processFrame (float* frame, int numChannels) noexcept
    {
        // --- analyse (signal pur, lié en stéréo) ---
        float a = 0.0f;
        for (int c = 0; c < numChannels; ++c) a = std::max (a, std::abs (frame[c]));

        // lecture rapide : crête, étalonnée pour lire comme le VU sur un sinus
        const float target = a * 0.70710678f;
        fast += (target > fast ? fastAtt : fastRel) * (target - fast);

        // lecture VU : l'aiguille
        const float vuPos = needle.process (a * 1.1107207f);

        // --- valeur transmise au VCA ---
        float gDb = 0.0f;
        if (fast > vuPos && fast > 1.0e-6f)
        {
            const float diffDb = 20.0f * std::log10 (std::max (vuPos, 1.0e-7f) / fast);
            gDb = std::max (weight * diffDb, guard);
        }
        gainDbState += gainSmooth * (gDb - gainDbState);
        const float g = std::pow (10.0f, gainDbState * 0.05f);

        // --- module 2 : VCA sur le signal retardé ---
        const int readPos = (writePos + 1) % (lookahead + 1);
        for (int c = 0; c < numChannels; ++c)
        {
            auto& d = delay[(size_t) c];
            d[(size_t) writePos] = frame[c];
            frame[c] = d[(size_t) readPos] * g;
        }
        writePos = readPos;
        return gainDbState;
    }

    float getNeedle() const noexcept { return needle.getPosition(); }

private:
    VuNeedle needle;
    float sr = 48000.0f;
    float fast = 0.0f, fastAtt = 0.1f, fastRel = 0.001f;
    float gainDbState = 0.0f, gainSmooth = 0.04f;
    float weight = 0.5f, guard = -24.0f;
    int lookahead = 72, writePos = 0;
    std::vector<std::vector<float>> delay;
};
