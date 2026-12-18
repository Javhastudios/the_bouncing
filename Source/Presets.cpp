#include "Presets.h"
#include <BouncePresets.h>
using namespace juce;

namespace presets
{
bool travels (const String& id) { return id != "mix" && id != "tempo" && id != "freeze" && id != "muteL" && id != "muteR"; }

const std::vector<Preset>& factory()
{
    static const std::vector<Preset> list = []
    {
        std::vector<Preset> v;
        auto add = [&] (const char* cat, const char* name, std::map<String, float> values, std::vector<int> muted = {})
        {
            Preset p; p.factory = true; p.category = String::fromUTF8 (cat); p.name = String::fromUTF8 (name);
            p.values = std::move (values); p.muted[0] = std::move (muted); v.push_back (std::move (p));
        };
        const char* a = "Básicos"; const char* b = "Rebotes"; const char* c = "Ritmos"; const char* d = "Nubes"; const char* e = "Cortos";
        add (a, "Inicial", {});
        add (a, "Corchea con puntillo", { { "reps0", 1 }, { "steps0", 3 }, { "balanza", 0 }, { "feedback", 45 } });
        add (a, "Ping-pong de corcheas", { { "wide", 1 }, { "balanza", -75 } });
        add (a, "Cuatro iguales y silencio", { { "reps0", 4 }, { "steps0", 8 }, { "balanza", 0 } });

        add (b, "Pelota", { { "reps0", 14 }, { "reparto", 80 }, { "balanza", -85 } });
        add (b, "Pelota de lado a lado", { { "wide", 1 }, { "reps0", 16 }, { "reparto", 70 }, { "balanza", -50 }, { "apertura", 100 } });
        add (b, "Subida al compás", { { "wide", 1 }, { "reps0", 16 }, { "reparto", 60 }, { "balanza", 95 }, { "apertura", -70 } });
        add (b, "Frenazo", { { "reps0", 14 }, { "reparto", -80 }, { "balanza", -50 } });

        add (c, "Tres contra cinco", { { "link", 0 }, { "reps0", 5 }, { "steps0", 15 }, { "preSteps0", 1 }, { "reps1", 3 }, { "steps1", 15 }, { "preSteps1", 1 }, { "balanza", -40 } });
        add (c, "Tresillos", { { "wide", 1 }, { "reps0", 12 }, { "balanza", -60 }, { "anchura", 70 } });
        add (c, "Patrón roto", { { "wide", 1 }, { "reps0", 16 }, { "balanza", -40 }, { "apertura", 100 } }, { 1, 4, 6, 9, 12 });
        add (c, "Clave de son", { { "reps0", 16 }, { "balanza", -20 } }, { 0, 1, 3, 4, 6, 7, 8, 10, 12, 13, 14 });   // suenan 3, 6, 10, 12 y 16

        add (d, "Nube", { { "wide", 1 }, { "reps0", 9 }, { "sync0", 0 }, { "ms0", 1730 }, { "reparto", -35 }, { "balanza", -40 }, { "feedback", 82 }, { "duckOn", 1 }, { "duck", 50 } });
        add (d, "Constelación", { { "link", 0 }, { "wide", 1 }, { "reps0", 11 }, { "sync0", 0 }, { "ms0", 3100 }, { "reps1", 13 }, { "sync1", 0 }, { "ms1", 4300 }, { "reparto", 25 }, { "balanza", 0 }, { "fbMode", 1 }, { "feedback", 55 }, { "duckOn", 1 }, { "duck", 40 } });
        add (d, "Marea", { { "wide", 1 }, { "reps0", 32 }, { "sync0", 0 }, { "ms0", 8000 }, { "reparto", -20 }, { "balanza", 60 }, { "apertura", 100 }, { "feedback", 60 } });

        add (e, "Ensanchar", { { "wide", 1 }, { "reps0", 4 }, { "sync0", 0 }, { "ms0", 34 }, { "balanza", -30 } });
        add (e, "Tubo", { { "reps0", 5 }, { "sync0", 0 }, { "ms0", 9 }, { "balanza", 0 }, { "feedback", 75 } });
        add (e, "Cuerda (Mi)", { { "reps0", 32 }, { "sync0", 0 }, { "ms0", 97.1f }, { "balanza", -60 } });   // 32 ecos en 97,1 ms: 329,6 Hz
        add (e, "Láser", { { "reps0", 32 }, { "sync0", 0 }, { "ms0", 260 }, { "reparto", 85 }, { "balanza", -30 } });

        std::vector<Preset> t;
        for (int i = 0; i < BouncePresets::namedResourceListSize; ++i)
        {
            int size = 0; const char* data = BouncePresets::getNamedResource (BouncePresets::namedResourceList[i], size);
            Preset p; if (fromJson (String::fromUTF8 (data, size), p)) { p.factory = true; p.category = "Tadeo"; t.push_back (std::move (p)); }
        }
        std::sort (t.begin(), t.end(), [] (const Preset& x, const Preset& y) { return x.name.compareNatural (y.name) < 0; });
        v.insert (v.end(), t.begin(), t.end());
        return v;
    }();
    return list;
}

String toJson (const Preset& p)
{
    auto* o = new DynamicObject(); var root (o);
    o->setProperty ("plugin", "The Bouncing"); o->setProperty ("nombre", p.name);
    auto* s = new DynamicObject(); for (auto& [k, v] : p.values) s->setProperty (k, v);
    o->setProperty ("ajustes", var (s));
    for (int k = 0; k < 2; ++k)
    {
        Array<var> lv, mu; for (float x : p.level[k]) lv.add (x); for (int j : p.muted[k]) mu.add (j);
        o->setProperty ("volumen" + String (k), lv); o->setProperty ("calladas" + String (k), mu);
    }
    return JSON::toString (root);
}

bool fromJson (const String& text, Preset& p)
{
    const var root = JSON::parse (text);
    if (root["plugin"].toString() != "The Bouncing") return false;
    auto* s = root["ajustes"].getDynamicObject(); if (s == nullptr) return false;
    p.name = root["nombre"].toString(); p.factory = false; p.category = String::fromUTF8 ("Míos");
    for (auto& i : s->getProperties()) if (travels (i.name.toString())) p.values[i.name.toString()] = (float) i.value;
    for (int k = 0; k < 2; ++k)
    {
        if (auto* a = root[Identifier ("volumen" + String (k))].getArray()) for (int j = 0; j < jmin (a->size(), tb::kMaxTaps); ++j) p.level[k][j] = jlimit (0.0f, 100.0f, (float) (*a)[j]);
        if (auto* a = root[Identifier ("calladas" + String (k))].getArray()) for (auto& j : *a) if ((int) j >= 0 && (int) j < tb::kMaxTaps) p.muted[k].push_back ((int) j);
    }
    return true;
}
}
