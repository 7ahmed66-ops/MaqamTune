#pragma once
#include <array>
#include <juce_core/juce_core.h>

// درجات كل مقام بالسنت بالنسبة للقرار (التونيك).
// الأرقام تقريبية (نظام 24 ربع تون) وكل درجة قابلة للتعديل من البلاجن.
namespace maqam
{
    struct Def
    {
        const char* name;
        int count;
        std::array<float, 12> cents;
    };

    inline const std::array<Def, 7>& all()
    {
        static const std::array<Def, 7> defs {{
            { "Rast",               7,  { 0, 200, 350, 500, 700, 900, 1050 } },
            { "Bayati",             7,  { 0, 150, 300, 500, 700, 800, 1000 } },
            { "Hijaz",              7,  { 0, 100, 400, 500, 700, 800, 1000 } },
            { "Nahawand",           7,  { 0, 200, 300, 500, 700, 800, 1100 } },
            { "Kurd",               7,  { 0, 100, 300, 500, 700, 800, 1000 } },
            { "Ajam",               7,  { 0, 200, 400, 500, 700, 900, 1100 } },
            { "Chromatic (12-TET)", 12, { 0, 100, 200, 300, 400, 500, 600, 700, 800, 900, 1000, 1100 } }
        }};
        return defs;
    }

    inline juce::StringArray names()
    {
        juce::StringArray s;
        for (auto& d : all())
            s.add(d.name);
        return s;
    }
}
