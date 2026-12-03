// SharedState.h - общая память между копиями плагина внутри одной программы (FL Studio).
// Копия на дорожке «МИНУСОВКА» пишет сюда ноты, копия на дорожке «ГОЛОС» читает.
#pragma once
#include <atomic>

namespace mv
{
struct Shared
{
    std::atomic<int>   instRoot { -1 };
    std::atomic<int>   instMinor { 0 };
    std::atomic<float> instConf { 0.0f };
    std::atomic<int>   resetGeneration { 0 };
    std::atomic<float> shortChroma[12];
    std::atomic<float> longChroma[12];

    Shared()
    {
        for (auto& a : shortChroma) a.store (0.0f);
        for (auto& a : longChroma)  a.store (0.0f);
    }

    void clearInstrument()
    {
        instRoot.store (-1);
        instMinor.store (0);
        instConf.store (0.0f);
        for (auto& a : shortChroma) a.store (0.0f);
        for (auto& a : longChroma)  a.store (0.0f);
    }
};

inline Shared& shared()
{
    static Shared s;
    return s;
}
} // namespace mv
