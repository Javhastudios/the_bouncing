// The Bouncing — motor del delay en tiempo real. No depende de JUCE.
//
// Hay dos "líneas" (izquierda y derecha). Cada una guarda el sonido que entra y lee de ahí hasta 32 ecos.
//  · Los ecos se colocan entre muestras con un filtro sinc de 24 puntos calculado una vez por ajuste.
//  · Feedback A: todos los ecos vuelven a la entrada, repartidos para que la suma nunca pase del valor pedido.
//  · Feedback B: cada eco tiene su propio bucle (necesita una memoria por eco, que se reserva solo si se usa).
//  · Al mover un mando se calcula un juego nuevo de ecos y se pasa del viejo al nuevo con un fundido de 40 ms.
// process() no reserva memoria ni espera a nadie.
#pragma once
#include "Layout.h"
#include <atomic>
#include <memory>
#include <vector>

namespace tb
{
constexpr int kHalf = 12, kPoints = 2 * kHalf, kChunk = 32, kGuard = kPoints + kChunk;

struct Tap
{
    int first = 1, len = 1;       // muestra más reciente que lee, y cuántas lee
    float c[kPoints] {};          // pesos, de la más antigua a la más reciente
    float v = 0, l = 0, r = 0;    // volumen y lados
};

struct TapSet
{
    int n = 0;
    float fb = 0;                 // A: ya repartido entre los ecos · B: directo
    bool own = false;
    Tap tap[kMaxTaps];
};

inline double bessel0 (double x) { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; }

inline void placeTap (Tap& t, double delay)
{
    delay = std::max (1.0, delay);
    int whole = (int) std::floor (delay);
    double frac = delay - whole;
    if (frac > 0.9999) { ++whole; frac = 0; }
    if (frac < 0.0001) { t.first = whole; t.len = 1; t.c[0] = 1.0f; return; }
    const int h = std::min (kHalf, whole);          // muy cerca del original no hay sitio para el filtro entero
    t.first = whole - h + 1; t.len = 2 * h;
    double sum = 0, w[kPoints];
    const double beta = 8.0, i0 = bessel0 (beta);
    for (int m = 0; m < t.len; ++m)
    {
        const double x = (t.first + t.len - 1 - m) - delay;   // distancia al punto exacto
        const double s = std::abs (x) < 1e-12 ? 1.0 : std::sin (kPi * x) / (kPi * x);
        const double u = x / h;
        w[m] = h == 1 ? 1.0 - std::abs (x) : s * bessel0 (beta * std::sqrt (std::max (0.0, 1 - u * u))) / i0;
        sum += w[m];
    }
    for (int m = 0; m < t.len; ++m) t.c[m] = (float) (w[m] / sum);
}

class Line
{
public:
    void prepare (double rate)
    {
        sr = rate;
        size = (int) std::ceil (kMaxSeconds * sr) + kGuard + 8;
        main.assign ((size_t) (size + kGuard), 0.0f);
        ownReady.store (nullptr);
        ownMem.reset();
        pos = 0; ownAge = 0; mix = 1; cur = {}; next = {};
    }
    void clear()
    {
        std::fill (main.begin(), main.end(), 0.0f);
        ownAge = 0; mix = 1;
    }

    // Fuera del hilo de audio. Memoria para el feedback B.
    void reserveOwn()
    {
        if (ownMem != nullptr || size == 0) return;
        ownMem.reset (new float[(size_t) (size + kGuard) * kMaxTaps]());
        ownReady.store (ownMem.get());
    }
    bool busy() const { return mix < 1; }

    void set (const Box& b, const Settings& s, bool active, bool jump)
    {
        next.n = active ? b.n : 0;
        next.own = s.ownLoop;
        next.fb = (float) (s.ownLoop ? s.feedback : b.sum > 0 ? s.feedback / b.sum : 0.0);
        for (int j = 0; j < next.n; ++j)
        {
            auto& t = next.tap[j];
            placeTap (t, b.t[j] * sr);
            double dens = 0;                        // ecos tan juntos que se suman como uno solo
            if (s.autoLevel) for (int i = 0; i < b.n; ++i) if (std::abs (b.t[i] - b.t[j]) < 0.01) dens += b.v[i];
            const double g = 1.0 / std::max (1.0, dens);
            t.v = (float) b.v[j]; t.l = (float) (b.gl[j] * g); t.r = (float) (b.gr[j] * g);
        }
        mix = jump ? 1.0f : 0.0f;
        if (jump) cur = next;
    }

    // Suma los ecos en outL/outR.
    void process (const float* in, float* outL, float* outR, int n)
    {
        while (n > 0)
        {
            int m = std::min (n, kChunk);
            m = std::min (m, size - pos);
            const bool fading = mix < 1;
            m = std::min (m, nearest (cur));
            if (fading) m = std::min (m, nearest (next));
            chunk (in, outL, outR, m, fading);
            in += m; outL += m; outR += m; n -= m;
        }
    }

private:
    static int nearest (const TapSet& s) { int f = kChunk; for (int j = 0; j < s.n; ++j) f = std::min (f, s.tap[j].first); return std::max (1, f); }

    void read (const float* buf, const Tap& t, float* dst, int m) const
    {
        int start = pos - (t.first + t.len - 1);
        if (start < 0) start += size;
        // la zona de guarda repite el principio al final, así que siempre se puede leer de corrido
        const float* p = buf + start;
        for (int s = 0; s < m; ++s) dst[s] = t.c[0] * p[s];
        for (int k = 1; k < t.len; ++k) { const float c = t.c[k]; const float* q = p + k; for (int s = 0; s < m; ++s) dst[s] += c * q[s]; }
    }
    void write (float* buf, const float* src, int m)
    {
        for (int s = 0; s < m; ++s) buf[pos + s] = src[s];
        for (int s = 0; s < m && pos + s < kGuard; ++s) buf[size + pos + s] = src[s];
    }

    void chunk (const float* in, float* outL, float* outR, int m, bool fading)
    {
        float* own = ownReady.load();
        const bool useOwn = own != nullptr && (cur.own || (fading && next.own));
        if (! useOwn) ownAge = 0;
        const int stride = size + kGuard;

        float ramp[kChunk], back[kChunk] = {};
        const float step = (float) (1.0 / (0.04 * sr));
        for (int s = 0; s < m; ++s) ramp[s] = fading ? std::min (1.0f, mix + step * (float) (s + 1)) : 0.0f;

        float ownBack[kChunk], tmp[kChunk];
        const int count = useOwn ? kMaxTaps : std::max (cur.n, fading ? next.n : 0);
        for (int j = 0; j < count; ++j)
        {
            if (useOwn) std::fill (ownBack, ownBack + m, 0.0f);
            for (int which = 0; which < (fading ? 2 : 1); ++which)
            {
                const TapSet& set = which == 0 ? cur : next;
                if (j >= set.n) continue;
                const Tap& t = set.tap[j];
                if (t.v == 0 || (set.own && t.l == 0 && t.r == 0)) continue;
                const bool fromOwn = useOwn && set.own && ownAge >= t.first + t.len - 1;
                read (fromOwn ? own + (size_t) j * (size_t) stride : main.data(), t, tmp, m);
                if (fading) for (int s = 0; s < m; ++s) tmp[s] *= which == 0 ? 1.0f - ramp[s] : ramp[s];
                const float l = t.v * t.l, r = t.v * t.r;
                for (int s = 0; s < m; ++s) { outL[s] += l * tmp[s]; outR[s] += r * tmp[s]; }
                if (set.own) { if (useOwn) for (int s = 0; s < m; ++s) ownBack[s] += set.fb * tmp[s]; }
                else { const float f = set.fb * t.v; for (int s = 0; s < m; ++s) back[s] += f * tmp[s]; }
            }
            if (useOwn)
            {
                for (int s = 0; s < m; ++s) ownBack[s] = tidy (ownBack[s] + in[s]);
                write (own + (size_t) j * (size_t) stride, ownBack, m);
            }
        }
        for (int s = 0; s < m; ++s) back[s] = tidy (back[s] + in[s]);
        write (main.data(), back, m);

        pos += m; if (pos >= size) pos = 0;
        if (useOwn) ownAge = std::min (size, ownAge + m);
        if (fading) { mix = ramp[m - 1]; if (mix >= 1) { mix = 1; cur = next; } }
    }
    static float tidy (float x) { return std::abs (x) < 1e-15f || ! (std::abs (x) < 1e6f) ? 0.0f : x; }

    double sr = 48000;
    int size = 0, pos = 0, ownAge = 0;
    float mix = 1;
    std::vector<float> main;
    std::unique_ptr<float[]> ownMem;
    std::atomic<float*> ownReady { nullptr };
    TapSet cur, next;
};

// Pre-delay: mueve la caja. Al cambiarlo, fundido de 40 ms.
class PreDelay
{
public:
    void prepare (double rate) { sr = rate; buf.assign ((size_t) std::ceil (kMaxSeconds * sr) + 8, 0.0f); pos = 0; a = b = 0; mix = 1; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); mix = 1; a = b; }
    void process (float* x, int n, double seconds, bool jump)
    {
        const int want = std::min ((int) std::floor (seconds * sr + 0.5), (int) buf.size() - 2);
        if (jump) { a = b = want; mix = 1; }
        const float step = (float) (1.0 / (0.04 * sr));
        const int size = (int) buf.size();
        for (int i = 0; i < n; ++i)
        {
            if (mix >= 1 && want != b) { a = b; b = want; mix = 0; }
            buf[(size_t) pos] = x[i];
            if (mix < 1) { mix = std::min (1.0f, mix + step); x[i] = at (a, size) * (1 - mix) + at (b, size) * mix; }
            else x[i] = at (b, size);
            if (++pos >= size) pos = 0;
        }
    }
private:
    float at (int d, int size) const { int p = pos - d; if (p < 0) p += size; return buf[(size_t) p]; }
    double sr = 48000; std::vector<float> buf; int pos = 0, a = 0, b = 0; float mix = 1;
};

// Congelar: recuerda los últimos 10 s de ecos. Al encenderlo, lo último que se oyó (una caja entera) se repite sin fin:
// la salida pasa a ser ella misma, una vuelta antes, así que es una copia exacta y la unión entre vueltas no se oye.
class Freezer
{
public:
    void prepare (double rate)
    {
        if (rate == sr && g > 0) return;               // algunos DAW reinician al dar al play: el bucle sobrevive
        sr = rate; size = (int) std::ceil (kMaxSeconds * sr) + 8;
        for (auto& r : ring) r.assign ((size_t) size, 0.0f);
        pos = 0; g = 0; live = 1; held = false; was = true;   // solo se congela al pulsar, no por empezar encendido
    }
    void clear() { if (g > 0) return; for (auto& r : ring) std::fill (r.begin(), r.end(), 0.0f); }
    bool isHeld() const { return held; }
    bool sounding() const { return g > 0; }
    void process (float* l, float* r, int n, bool on, double seconds)
    {
        if (on && ! was)
        {
            held = true;
            if (g <= 0)
            {
                const double whole = std::max (0.001, seconds), loop = whole * std::ceil (0.1 / whole - 1e-9);   // cajas muy cortas: varias por vuelta
                len = std::clamp ((int) std::floor (std::max (whole, loop) * sr + 0.5), 1, size - 1);
            }
        }
        if (! on) held = false;
        was = on;
        const float quick = (float) (1 / (0.02 * sr)), slow = (float) (1.0 / std::max (1, len));
        for (int i = 0; i < n; ++i)
        {
            if (held) { g = std::min (1.0f, g + quick); live = std::max (0.0f, live - quick); }
            else { g = std::max (0.0f, g - slow); live = std::min (1.0f, live + quick); }    // al soltar, se apaga en una vuelta
            int q = pos - len; if (q < 0) q += size;
            l[i] = l[i] * live + (g > 0 ? g * ring[0][(size_t) q] : 0.0f);
            r[i] = r[i] * live + (g > 0 ? g * ring[1][(size_t) q] : 0.0f);
            ring[0][(size_t) pos] = l[i]; ring[1][(size_t) pos] = r[i];
            if (++pos >= size) pos = 0;
        }
    }
private:
    double sr = 0; std::vector<float> ring[2]; int size = 0, pos = 0, len = 1;
    float g = 0, live = 1; bool held = false, was = true;
};

class Engine
{
public:
    void prepare (double rate, int maxBlock)
    {
        sr = rate;
        for (auto& f : freezer) f.prepare (rate);
        for (auto& l : line) l.prepare (rate);
        for (auto& p : pre) p.prepare (rate);
        for (auto* v : { &x0, &x1, &wl, &wr, &vl, &vr }) v->assign ((size_t) std::max (1, maxBlock), 0.0f);
        block = std::max (1, maxBlock);
        first = true; resetLevels();
    }
    void reset() { for (auto& l : line) l.clear(); for (auto& p : pre) p.clear(); for (auto& f : freezer) f.clear(); first = true; resetLevels(); }

    // ¿Qué líneas necesitan la memoria del feedback B? Se llama fuera del hilo de audio.
    void reserveFor (const Settings& s)
    {
        if (! s.ownLoop) return;
        line[0].reserveOwn();
        if (usesSecond (s)) line[1].reserveOwn();
    }

    void process (float* L, float* R, int n, const Settings& s, double mixAmount, bool duckOn, double duckAmount, bool freeze = false, bool muteL = false, bool muteR = false)
    {
        while (n > 0)
        {
            const int m = std::min ({ n, block, 64 });
            part (L, R, m, s, mixAmount, duckOn, duckAmount, freeze, muteL, muteR);
            L += m; if (R != nullptr) R += m; n -= m;
        }
    }

    static bool usesSecond (const Settings& s) { return s.stereo && (! s.wide || ! s.link); }

private:
    void part (float* L, float* R, int n, const Settings& s, double mixAmount, bool duckOn, double duckAmount, bool freeze, bool muteL, bool muteR)
    {
        if (first || dirty || ! (s == last)) { last = s; dirty = true; }
        if (dirty && (first || (! line[0].busy() && ! line[1].busy())))
        {
            const bool second = usesSecond (last);
            Settings right = last;
            if (last.link || ! last.stereo) right.ch[1] = last.ch[0];
            box[0] = makeBox (last, 0); box[1] = makeBox (right, 1);
            line[0].set (box[0], last, true, first);
            line[1].set (box[1], last, second, first);
            dirty = false;
        }

        // entrada de cada línea: en Normal, cada lado con lo suyo; en MONO y Wide, la suma
        const float own = s.stereo && ! s.wide ? 1.0f : 0.5f;
        if (first) split = own;
        const float ks = (float) (1 - std::exp (-1 / (0.01 * sr)));
        for (int i = 0; i < n; ++i)
        {
            split += ks * (own - split);
            const float l = L[i], r = R != nullptr ? R[i] : l;
            gate += ks * ((freezer[0].isHeld() ? 0.0f : 1.0f) - gate);      // congelado: lo que tocas no genera ecos nuevos
            x0[(size_t) i] = gate * (l * split + r * (1 - split));
            x1[(size_t) i] = gate * (r * split + l * (1 - split));
            wl[(size_t) i] = wr[(size_t) i] = vl[(size_t) i] = vr[(size_t) i] = 0;
        }
        pre[0].process (x0.data(), n, box[0].pre, first);
        pre[1].process (x1.data(), n, box[1].pre, first);
        line[0].process (x0.data(), wl.data(), wr.data(), n);
        line[1].process (x1.data(), vl.data(), vr.data(), n);
        // cada caja se congela con su propia duración: dos cajas distintas siguen cruzándose
        freezer[0].process (wl.data(), wr.data(), n, freeze, box[0].total);
        freezer[1].process (vl.data(), vr.data(), n, freeze, box[1].total);
        for (int i = 0; i < n; ++i) { wl[(size_t) i] += vl[(size_t) i]; wr[(size_t) i] += vr[(size_t) i]; }
        const bool frozen = freezer[0].sounding();

        // niveles
        const double dryT = std::min (1.0, 2 * (1 - mixAmount)), wetT = std::min (1.0, 2 * mixAmount);
        // silenciar un lado: solo calla sus ecos; por dentro siguen corriendo, así que al volver están en su sitio
        const double sideT[2] = { s.stereo && muteL ? 0.0 : 1.0, s.stereo && muteR ? 0.0 : 1.0 };
        if (first) { sideGain[0] = sideT[0]; sideGain[1] = sideT[1]; dry = dryT; wet = wetT; duckMix = duckOn ? duckAmount : 0; }
        first = false;
        const double kg = 1 - std::exp (-1 / (0.02 * sr)), kp = 1 - std::exp (-1 / (0.05 * sr));
        const double duckA = 1 - std::exp (-1 / (0.003 * sr)), duckR = 1 - std::exp (-1 / (0.2 * sr)), peakR = std::exp (-1 / (4.0 * sr));
        const double ga = 1 - std::exp (-1 / (0.01 * sr)), gr = 1 - std::exp (-1 / (0.3 * sr));
        const double T = std::max (box[0].total, box[1].total), P = std::max (box[0].pre, box[1].pre);
        const double hold = (P + 2 * T) * sr;
        const double tau = std::max (1.0, s.feedback > 0 ? 2 * T / -std::log (s.feedback) : 1.0);
        const double refR = std::exp (-1 / (tau * sr));
        for (int i = 0; i < n; ++i)
        {
            const double l = L[i], r = R != nullptr ? R[i] : L[i];
            double a = wl[(size_t) i], b = wr[(size_t) i];
            dry += kg * (dryT - dry); wet += kg * (wetT - wet);

            // Nivel automático: si los ecos, al pisarse, suman más que el sonido que entró, se bajan hasta igualarlo
            dryPow += kp * (0.5 * (l * l + r * r) - dryPow) + 1e-30;
            wetPow += kp * (0.5 * (a * a + b * b) - wetPow) + 1e-30;
            if (frozen) {}                              // el nivel se queda quieto mientras está congelado
            else if (dryPow >= ref) { ref = dryPow; held = 0; }
            else if (++held > hold) ref = std::max (1e-12, ref * refR * refR);
            const double lim = ref * 1.26, target = frozen ? level : s.autoLevel && wetPow > lim ? std::sqrt (lim / wetPow) : 1.0;
            level += (target < level ? ga : gr) * (target - level);

            // Apartarse: cuánto suena ahora el original respecto a su nivel habitual
            const double x = std::max (std::abs (l), std::abs (r));
            env += (x > env ? duckA : duckR) * (x - env);
            peak = std::max ({ env, peak * peakR, 0.003 });
            duckMix += kg * ((duckOn ? duckAmount : 0.0) - duckMix);
            const double g = wet * level * (1 - duckMix * std::min (1.0, 1.3 * env / peak));
            sideGain[0] += kg * (sideT[0] - sideGain[0]); sideGain[1] += kg * (sideT[1] - sideGain[1]);
            a *= g * sideGain[0]; b *= g * sideGain[1];
            if (R != nullptr) { L[i] = (float) (l * dry + a); R[i] = (float) (r * dry + b); }
            else L[i] = (float) (l * dry + 0.5 * (a + b));
        }
    }
    void resetLevels() { dryPow = wetPow = env = held = 0; ref = 1e-12; level = 1; peak = 0.003; }

    double sr = 48000; int block = 512;
    Line line[2]; PreDelay pre[2]; Box box[2];
    std::vector<float> x0, x1, wl, wr, vl, vr; Freezer freezer[2]; float gate = 1;
    Settings last; bool first = true, dirty = true;
    float split = 1;
    double sideGain[2] = { 1, 1 }, dry = 1, wet = 1, duckMix = 0, dryPow = 0, wetPow = 0, ref = 1e-12, held = 0, level = 1, env = 0, peak = 0.003;
};
} // namespace tb
