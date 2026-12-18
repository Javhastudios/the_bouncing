// The Bouncing — colocación de las repeticiones dentro de la caja.
// Es la cuenta del prototipo (función calc): la usan el motor y el dibujo, para que siempre coincidan.
// No depende de JUCE.
#pragma once
#include <algorithm>
#include <cmath>

namespace tb
{
constexpr int kMaxTaps = 32;
constexpr double kMaxSeconds = 10.0;   // tope de la caja y del pre-delay
constexpr double kPi = 3.14159265358979323846;

struct Channel
{
    bool preSync = true;  double preSteps = 0, preMs = 0;
    int reps = 8;
    bool sync = true;     double steps = 16, ms = 2000;
    float level[kMaxTaps];   // retoque relativo de cada repetición (1 = sin retocar)
    bool mute[kMaxTaps];
    Channel() { for (int i = 0; i < kMaxTaps; ++i) { level[i] = 1.0f; mute[i] = false; } }
    bool operator== (const Channel& o) const
    {
        if (preSync != o.preSync || preSteps != o.preSteps || preMs != o.preMs || reps != o.reps
            || sync != o.sync || steps != o.steps || ms != o.ms) return false;
        for (int i = 0; i < kMaxTaps; ++i) if (level[i] != o.level[i] || mute[i] != o.mute[i]) return false;
        return true;
    }
};

struct Settings
{
    bool stereo = true, wide = false, link = true;
    Channel ch[2];
    double reparto = 0, balanza = -0.5;       // −1 … 1
    double anchura = 1, apertura = 0;         // 0 … 1, −1 … 1
    double feedback = 0;                      // 0 … 0.95
    bool ownLoop = false;                     // false = A (lanza la caja), true = B (se repite a sí misma)
    bool autoLevel = true;
    double bpm = 120;
    bool operator== (const Settings& o) const
    {
        return stereo == o.stereo && wide == o.wide && link == o.link && ch[0] == o.ch[0] && ch[1] == o.ch[1]
            && reparto == o.reparto && balanza == o.balanza && anchura == o.anchura && apertura == o.apertura
            && feedback == o.feedback && ownLoop == o.ownLoop && autoLevel == o.autoLevel && bpm == o.bpm;
    }
    bool separate() const { return stereo && ! link; }
    bool pingPong() const { return stereo && wide; }
};

struct Box
{
    int n = 0;
    double pre = 0, total = 0, minGap = 0, maxGap = 0, sum = 0;
    double t[kMaxTaps] {};      // segundos desde el principio de la caja
    double base[kMaxTaps] {};   // volumen según la balanza
    double v[kMaxTaps] {};      // volumen final (con retoques; 0 si está callada)
    double gl[kMaxTaps] {}, gr[kMaxTaps] {};   // reparto izquierda/derecha respecto al original (1 = igual que el original)
};

inline double stepSeconds (double bpm) { return 15.0 / std::max (1.0, bpm); }
inline double preSeconds (const Channel& c, double bpm)
{
    return std::clamp (c.preSync ? c.preSteps * stepSeconds (bpm) : c.preMs * 0.001, 0.0, kMaxSeconds);
}
inline double totalSeconds (const Channel& c, double bpm)
{
    return std::clamp (c.sync ? c.steps * stepSeconds (bpm) : c.ms * 0.001, 0.001, kMaxSeconds);
}

// Caja k (0 = izquierda o única, 1 = derecha)
inline Box makeBox (const Settings& s, int k)
{
    const Channel& c = s.ch[k];
    Box b;
    b.n = std::clamp (c.reps, 1, kMaxTaps);
    b.pre = preSeconds (c, s.bpm);
    b.total = totalSeconds (c, s.bpm);

    // reparto: cada hueco es el anterior por un factor fijo; al 100 %, el más largo es 20 veces el más corto
    const double r = b.n > 1 ? std::pow (20.0, -s.reparto / (b.n - 1)) : 1.0;
    double gaps[kMaxTaps], sum = 0, pos = 0;
    for (int i = 0; i < b.n; ++i) { gaps[i] = std::pow (r, i); sum += gaps[i]; }
    b.minGap = 1e9;
    for (int i = 0; i < b.n; ++i)
    {
        const double g = gaps[i] / sum * b.total;
        pos += g;
        b.minGap = std::min (b.minGap, g); b.maxGap = std::max (b.maxGap, g);
        b.t[i] = i == b.n - 1 ? b.total : pos;
        b.base[i] = 1.0 - std::abs (s.balanza) * (s.balanza <= 0 ? i : b.n - 1 - i) / b.n;
        b.v[i] = c.mute[i] ? 0.0 : std::min (1.0, b.base[i] * c.level[i]);
        b.sum += b.v[i];
    }

    for (int j = 0; j < b.n; ++j)
    {
        double l = 1, rr = 1;
        if (s.pingPong())
        {
            if (! s.link && (j & 1) != k) l = rr = 0;      // cajas distintas: impares a la izquierda, pares a la derecha
            else
            {
                const double p = b.n > 1 ? (double) j / (b.n - 1) : 1.0;
                const double open = b.n > 1 ? 1.0 - std::abs (s.apertura) * (s.apertura < 0 ? p : 1.0 - p) : 1.0;
                const double pan = ((j & 1) ? 1.0 : -1.0) * s.anchura * open;
                l = std::sqrt (2.0) * std::cos ((pan + 1) * kPi / 4);
                rr = std::sqrt (2.0) * std::sin ((pan + 1) * kPi / 4);
                if (l < 1e-6) l = 0;
                if (rr < 1e-6) rr = 0;
            }
        }
        else if (s.stereo) { l = k == 0 ? 1 : 0; rr = k == 1 ? 1 : 0; }   // Normal: cada lado con su sonido
        b.gl[j] = l; b.gr[j] = rr;
    }
    return b;
}
} // namespace tb
