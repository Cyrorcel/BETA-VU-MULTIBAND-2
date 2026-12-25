#pragma once
#include <cmath>
#include <algorithm>
#include <array>

// ============================================================================
//  Aiguille de VU virtuelle : système masse-ressort-amortisseur (2e ordre).
//  - montée et descente réglables séparément (Rise / Fall)
//  - rebond réglable (Bounce = coefficient d'amortissement zeta)
//  - butée mécanique à gauche ; la butée droite est gérée à l'affichage
//  Les temps sont définis comme le temps pour atteindre 99 % de la valeur
//  finale (définition de la norme VU : 300 ms).
// ============================================================================
class VuNeedle
{
public:
    // Amplitude RMS d'une sinusoïde à -18 dBFS crête = 0 VU
    static constexpr float kRefLin = 0.12589254f * 0.70710678f;
    static constexpr float kMaxRatio = 1.4125375f * 1.08f; // butée droite (+3 VU et un peu plus)

    void prepare (double sampleRate)
    {
        dt = (float) (1.0 / sampleRate);
        reset();
    }

    void reset() { pos = 0.0f; vel = 0.0f; trend = 0.0f; }

    void setParameters (float riseMs, float fallMs, float zeta)
    {
        z = std::clamp (zeta, 0.2f, 1.0f);
        const float k = t99ForZeta (z);
        wnUp   = k / std::max (riseMs, 1.0f) * 1000.0f;
        wnDown = k / std::max (fallMs, 1.0f) * 1000.0f;

        // lissage de décision : 15 % du temps de montée, entre 1 et 50 ms
        const float tau = std::clamp (riseMs * 0.15f, 1.0f, 50.0f) * 0.001f;
        trendCoef = 1.0f - std::exp (-dt / tau);
    }

    // input : signal redressé |x| déjà multiplié par 1,11 (étalonnage sinus)
    inline float process (float input) noexcept
    {
        // Le choix montée/descente se fait sur une version lissée de l'entrée :
        // sinon l'ondulation du signal redressé fait basculer le mode à chaque
        // alternance et l'aiguille lit trop haut quand Rise != Fall.
        trend += trendCoef * (input - trend);
        const bool rising = trend > pos;
        const float wn = rising ? wnUp : wnDown;
        const float acc = wn * wn * (input - pos) - 2.0f * z * wn * vel;
        vel += acc * dt;
        pos += vel * dt;

        // butée gauche ; la butée droite (+3 VU) n'est qu'affichée, pour que
        // la mesure reste juste même sur les signaux forts
        if (pos < 0.0f) { pos = 0.0f; vel = 0.0f; }
        return pos;
    }

    float getPosition() const noexcept { return pos; }

    // Niveau indiqué par l'aiguille en VU (0 VU = -18 dBFS)
    static inline float toVU (float p) noexcept
    {
        return 20.0f * std::log10 (std::max (p, 1.0e-7f) / kRefLin);
    }

private:
    // Temps normalisé (wn = 1) pour que la réponse indicielle atteigne 99 %.
    // Table calculée une seule fois par simulation, pour zeta de 0,20 à 1,00.
    static float t99ForZeta (float zeta)
    {
        static const std::array<float, 81> table = []
        {
            std::array<float, 81> t {};
            for (int i = 0; i < 81; ++i)
            {
                const double zz = 0.2 + 0.01 * i;
                double y = 0.0, v = 0.0, time = 0.0;
                const double h = 1.0e-4;
                while (y < 0.99 && time < 50.0)
                {
                    const double a = (1.0 - y) - 2.0 * zz * v;
                    v += a * h;
                    y += v * h;
                    time += h;
                }
                t[(size_t) i] = (float) time;
            }
            return t;
        }();

        const float idx = (zeta - 0.2f) / 0.01f;
        const int i0 = std::clamp ((int) idx, 0, 79);
        const float frac = std::clamp (idx - (float) i0, 0.0f, 1.0f);
        return table[(size_t) i0] + frac * (table[(size_t) i0 + 1] - table[(size_t) i0]);
    }

    float dt = 1.0f / 48000.0f;
    float pos = 0.0f, vel = 0.0f, trend = 0.0f, trendCoef = 0.0005f;
    float wnUp = 13.0f, wnDown = 13.0f, z = 0.81f;
};
