// Prueba del motor sin JUCE. Compara con las cuentas del prototipo (función run, traducida tal cual),
// mide la limpieza de los ecos colocados entre muestras y comprueba que nada se descontrola.
#include "dsp/Engine.h"
#include <chrono>
#include <cstdio>
#include <string>
using namespace tb;
static int fails = 0;
static void check (bool ok, const std::string& name, double v) { std::printf ("%s  %-62s %.3g\n", ok ? "ok  " : "FALLA", name.c_str(), v); if (! ok) ++fails; }
static double dB (double e, double s) { return 10 * std::log10 ((e + 1e-30) / (s + 1e-30)); }

// prototipo: todo en double, ecos redondeados a la muestra
static void protoRun (const std::vector<double>& x, int len, double sr, const Box& b, bool own, double f, std::vector<double>& L, std::vector<double>& R)
{
    auto at = [&] (int k) { return k >= 0 && k < (int) x.size() ? x[(size_t) k] : 0.0; };
    const int ps = (int) std::floor (b.pre * sr + 0.5);
    std::vector<double> w ((size_t) len), l ((size_t) len), r ((size_t) len);
    int ds[kMaxTaps]; for (int j = 0; j < b.n; ++j) ds[j] = std::max (1, (int) std::floor (b.t[j] * sr + 0.5));
    if (! own)
        for (int i = 0; i < len; ++i)
        {
            double s = 0;
            for (int j = 0; j < b.n; ++j) if (i >= ds[j]) { const double a = b.v[j] * w[(size_t) (i - ds[j])]; s += a; l[(size_t) i] += a * b.gl[j]; r[(size_t) i] += a * b.gr[j]; }
            w[(size_t) i] = at (i) + (b.sum > 0 ? f / b.sum : 0) * s;
        }
    else
        for (int j = 0; j < b.n; ++j)
        {
            std::fill (w.begin(), w.end(), 0.0);
            for (int i = ds[j]; i < len; ++i) { const int k = i - ds[j]; w[(size_t) i] = at (k) + f * w[(size_t) k]; l[(size_t) i] += b.v[j] * w[(size_t) i] * b.gl[j]; r[(size_t) i] += b.v[j] * w[(size_t) i] * b.gr[j]; }
        }
    for (int i = ps; i < len; ++i) { L[(size_t) i] += l[(size_t) (i - ps)]; R[(size_t) i] += r[(size_t) (i - ps)]; }
}
static std::vector<double> noise (int n) { std::vector<double> x ((size_t) n); long long q = 1; for (auto& v : x) { q = q * 16807 % 2147483647; v = 0.5 * (q / 1073741823.5 - 1); } return x; }

static void play (Engine& e, const Settings& s, std::vector<float>& L, std::vector<float>& R, double mix = 1, bool duck = false, int blk = 480)
{
    for (int i = 0; i < (int) L.size(); i += blk) e.process (&L[(size_t) i], &R[(size_t) i], std::min (blk, (int) L.size() - i), s, mix, duck, 0.8);
}

int main()
{
    const double sr = 48000;
    const int len = (int) sr * 8;
    const auto x = noise (6000);
    for (int c = 0; c < 10; ++c)      // tiempos que caen justo en muestras enteras: tiene que salir lo mismo
    {
        Settings s; s.autoLevel = false;
        s.ch[0].steps = 16; s.ch[0].reps = 8; s.ch[1].steps = 15; s.ch[1].reps = 5; s.ch[1].preSteps = 1;
        s.ownLoop = c & 1; s.feedback = 0.7;
        const char* names[] = { "mono", "normal con Link", "normal, dos cajas", "wide con Link", "wide, dos cajas" };
        const int mode = c / 2;
        s.stereo = mode > 0; s.wide = mode >= 3; s.link = mode == 1 || mode == 3; s.apertura = 0.8; s.anchura = 0.9; s.balanza = c % 4 < 2 ? -0.6 : 0.6;
        s.ch[0].mute[2] = true; s.ch[0].level[3] = 0.5f;
        std::vector<double> pl ((size_t) len), pr ((size_t) len);
        Settings q = s; if (s.link || ! s.stereo) q.ch[1] = q.ch[0];
        protoRun (x, len, sr, makeBox (q, 0), s.ownLoop, s.feedback, pl, pr);
        if (Engine::usesSecond (s)) protoRun (x, len, sr, makeBox (q, 1), s.ownLoop, s.feedback, pl, pr);
        Engine e; e.prepare (sr, 480); e.reserveFor (s);
        std::vector<float> L ((size_t) len), R ((size_t) len);
        for (size_t i = 0; i < x.size(); ++i) L[i] = R[i] = (float) x[i];
        play (e, s, L, R);
        double er = 0, si = 0;
        for (int i = 0; i < len; ++i) { const double a = L[(size_t) i] - pl[(size_t) i], b = R[(size_t) i] - pr[(size_t) i]; er += a * a + b * b; si += pl[(size_t) i] * pl[(size_t) i] + pr[(size_t) i] * pr[(size_t) i]; }
        check (si > 1 && dB (er, si) < -100, std::string ("igual que el prototipo: ") + names[mode] + (s.ownLoop ? " (B)" : " (A)") + ", dB", dB (er, si));
    }

    for (double f : { 1000.0, 5000.0, 10000.0, 15000.0 })   // limpieza entre muestras: seno frente a la suma exacta
    {
        Settings s; s.autoLevel = false; s.ch[0].sync = false; s.ch[0].ms = 137.3; s.ch[0].reps = 13; s.reparto = 0.4;
        Engine e; e.prepare (sr, 480);
        std::vector<float> L (48000), R;
        for (size_t i = 0; i < L.size(); ++i) L[i] = (float) (0.1 * std::sin (2 * kPi * f * (double) i / sr));
        R = L; play (e, s, L, R);
        const Box b = makeBox (s, 0); double er = 0, si = 0;
        for (int i = 24000; i < 48000; ++i) { double v = 0; for (int j = 0; j < b.n; ++j) v += 0.1 * b.v[j] * std::sin (2 * kPi * f * (i / sr - b.t[j])); er += (L[(size_t) i] - v) * (L[(size_t) i] - v); si += 13 * 0.005 * 0.6; }
        check (dB (er, si) < -75, "limpieza entre muestras a " + std::to_string ((int) f) + " Hz, dB", dB (er, si));
    }

    {   // extremos: ni infinitos ni se descontrola
        double worst = 0; bool bad = false;
        for (int c = 0; c < 48; ++c)
        {
            Settings s; s.ch[0].sync = s.ch[1].sync = false; s.ch[0].ms = s.ch[1].ms = (c % 3 == 0 ? 1 : c % 3 == 1 ? 30 : 10000);
            s.ch[0].reps = s.ch[1].reps = c % 2 ? 32 : 1; s.reparto = (c / 6 % 3) - 1; s.ownLoop = c >= 24; s.feedback = 0.95; s.stereo = c % 4 > 0; s.wide = c % 4 > 1; s.link = c % 8 < 4; s.balanza = 0;
            Engine e; e.prepare (44100, 512); e.reserveFor (s);
            auto n = noise (44100 * 3); std::vector<float> L (44100 * 6), R; for (size_t i = 0; i < n.size(); ++i) L[i] = (float) n[i]; R = L;
            play (e, s, L, R, 1, false, 512);
            for (size_t i = 0; i < L.size(); ++i) { if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) bad = true; worst = std::max ({ worst, (double) std::abs (L[i]), (double) std::abs (R[i]) }); }
        }
        check (! bad && worst < 4, "ajustes extremos con ruido a 0,5 y nivel automático: pico", worst);
    }

    {   // nivel automático: no toca un sonido corto, sí contiene uno largo
        Settings s; s.balanza = 0; s.ch[0].reps = 16; s.ch[0].steps = 16;
        for (int lng = 0; lng < 2; ++lng)
        {
            Engine e; e.prepare (sr, 480); auto n = noise (lng ? 48000 * 6 : 2000);
            std::vector<float> L (48000 * 6), R; for (size_t i = 0; i < n.size(); ++i) L[i] = (float) n[i]; R = L; play (e, s, L, R);
            double p = 0, q = 0; if (lng) { for (int i = 48000 * 4; i < 48000 * 6; ++i) p += L[(size_t) i] * L[(size_t) i]; for (int i = 48000 * 4; i < 48000 * 6; ++i) q += n[(size_t) i] * n[(size_t) i]; }
            else for (int i = 0; i < 2000; ++i) { p += L[(size_t) (i + 6000 * 9)] * L[(size_t) (i + 6000 * 9)]; q += n[(size_t) i] * n[(size_t) i]; }
            check (std::abs (dB (p, q)) < (lng ? 1.6 : 0.2), lng ? "sonido largo, 16 ecos iguales: nivel frente al original, dB" : "sonido corto: el eco 9 conserva su nivel, dB", dB (p, q));
        }
    }

    {   // mover los mandos mientras suena: sin chasquidos (salto máximo entre muestras con un seno de 200 Hz)
        for (int own = 0; own < 2; ++own)
        {
            Settings s; s.ownLoop = own; s.feedback = 0.5; s.ch[0].reps = 4; s.link = true;
            Engine e; e.prepare (sr, 64); e.reserveFor (s); Settings all = s; all.link = false; e.reserveFor (all);
            double prev = 0, jump = 0;
            for (int b = 0; b < 48000 * 12 / 64; ++b)
            {
                float L[64], R[64]; for (int i = 0; i < 64; ++i) L[i] = R[i] = (float) (0.2 * std::sin (2 * kPi * 200 * (b * 64 + i) / sr));
                if (b > 3000 && b % 5 == 0) { const int k = b / 5; s.ch[0].steps = 1 + k % 30; s.ch[0].reps = 1 + k % 32; s.reparto = std::sin (k * 0.1); s.balanza = std::cos (k * 0.07); s.wide = k % 100 > 50; s.stereo = k % 300 > 100; s.link = k % 170 > 60; s.ch[0].preSteps = k / 40 % 5; }
                e.process (L, R, 64, s, 1, false, 0);
                for (int i = 0; i < 64; ++i) { if (b > 3000) jump = std::max (jump, std::abs (L[i] - prev)); prev = L[i]; }
            }
            check (jump < 0.08, own ? "mover todo mientras suena (B): salto máximo" : "mover todo mientras suena (A): salto máximo", jump);
        }
    }

    {   // congelar
        for (int two = 0; two < 2; ++two)
        {
            Settings s; s.feedback = 0.4; s.ch[0].steps = 16; s.ch[1].steps = 12; s.ch[1].reps = 5; s.link = ! two;
            Engine e; e.prepare (sr, 480); auto n = noise (48000 * 100);
            std::vector<float> L (48000 * 100), R; for (int i = 0; i < 30000; ++i) L[(size_t) i] = (float) n[(size_t) i];
            for (int i = 48000 * 20; i < 48000 * 60; ++i) L[(size_t) i] = (float) n[(size_t) i];      // se toca encima: no debe sumar ecos
            R = L;
            const int on = 48000 * 3, off = 48000 * 90;
            for (int i = 0; i < (int) L.size(); i += 480) e.process (&L[(size_t) i], &R[(size_t) i], 480, s, 1, false, 0, i >= on && i < off);
            const int lenL = 96000, lenR = two ? 72000 : 96000; double dl = 0, dr = 0, es = 0, after = 0;
            for (int i = on + 2 * 96000; i < off; ++i) { dl = std::max (dl, (double) std::abs (L[(size_t) i] - L[(size_t) (i - lenL)])); dr = std::max (dr, (double) std::abs (R[(size_t) i] - R[(size_t) (i - lenR)])); es += std::abs (L[(size_t) i]); }
            for (int i = off + 97000; i < (int) L.size(); ++i) after = std::max (after, (double) std::abs (L[(size_t) i]));
            check (es > 100 && dl < 1e-7 && dr < 1e-7, two ? "congelado, dos cajas: cada lado repite su vuelta exacta" : "congelado 87 s: todas las vueltas son idénticas", std::max (dl, dr));
            check (after < 1e-3, "al soltar, se apaga en una vuelta", after);
        }
        Settings s; s.balanza = 0; s.autoLevel = false; s.ch[0].steps = 5; s.ch[0].reps = 3;
        Engine e; e.prepare (sr, 64); double prev = 0, jump = 0;
        for (int b = 0; b < 48000 * 8 / 64; ++b)
        {
            float L[64], R[64]; for (int i = 0; i < 64; ++i) L[i] = R[i] = (float) (0.2 * std::sin (2 * kPi * 203 * (b * 64 + i) / sr));
            e.process (L, R, 64, s, 1, false, 0, b > 2000 && b % 1300 > 500);
            for (int i = 0; i < 64; ++i) { if (b > 1900) jump = std::max (jump, std::abs (L[i] - prev)); prev = L[i]; }
        }
        check (jump < 0.06, "congelar y soltar con un seno sonando: salto máximo", jump);
    }

    {   // coste con todo al máximo
        for (int own = 0; own < 2; ++own)
        {
            Settings s; s.ownLoop = own; s.feedback = 0.6; s.ch[0].reps = 32; s.ch[0].sync = false; s.ch[0].ms = 2345.6;
            Engine e; e.prepare (sr, 480); e.reserveFor (s); auto n = noise (48000 * 10); std::vector<float> L (n.begin(), n.end()), R = L;
            const auto t0 = std::chrono::steady_clock::now(); play (e, s, L, R);
            const double pct = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() * 10;
            check (pct < 40, own ? "uso de un núcleo con 32 repeticiones (B), %" : "uso de un núcleo con 32 repeticiones (A), %", pct);
        }
    }
    std::printf (fails ? "\n%d pruebas fallan\n" : "\nTodo correcto\n", fails);
    return fails != 0;
}
