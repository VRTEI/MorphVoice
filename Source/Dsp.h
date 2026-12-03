// Dsp.h - чистый C++17 (без JUCE): анализ тональности, определение высоты голоса, сдвиг высоты.
// Файл специально не зависит от JUCE, чтобы его можно было проверять отдельно.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace mv
{
constexpr double kTwoPi = 6.283185307179586476925286766559;

inline const char* noteName (int pc)
{
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return names[((pc % 12) + 12) % 12];
}

inline float clampf (float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

//==============================================================================
// Определение тональности (профили Краммхансла-Шмуклера)
//==============================================================================
struct KeyResult
{
    int   root = -1;       // 0..11 (C=0), -1 = неизвестно
    bool  minor = false;
    float confidence = 0.0f; // 0..1
};

inline float pearson12 (const float* a, const float* b)
{
    float ma = 0.0f, mb = 0.0f;
    for (int i = 0; i < 12; ++i) { ma += a[i]; mb += b[i]; }
    ma /= 12.0f; mb /= 12.0f;
    float num = 0.0f, da = 0.0f, db = 0.0f;
    for (int i = 0; i < 12; ++i)
    {
        const float x = a[i] - ma, y = b[i] - mb;
        num += x * y; da += x * x; db += y * y;
    }
    const float den = std::sqrt (da * db);
    return den > 1.0e-9f ? num / den : 0.0f;
}

// "Мажорный эквивалент": у минора берём относительный мажор (A минор -> C).
inline int majorEquivalent (int root, bool minor) { return minor ? (root + 3) % 12 : root; }

inline KeyResult detectKey (const float* chroma)
{
    KeyResult r;
    float total = 0.0f;
    for (int i = 0; i < 12; ++i) total += chroma[i];
    if (total <= 1.0e-6f) return r;

    static const float prof[2][12] = {
        { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f },
        { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f } };

    float corr[24];
    for (int m = 0; m < 2; ++m)
        for (int k = 0; k < 12; ++k)
        {
            float rot[12];
            for (int i = 0; i < 12; ++i) rot[i] = prof[m][((i - k) % 12 + 12) % 12];
            corr[m * 12 + k] = pearson12 (chroma, rot);
        }

    int best = 0;
    for (int i = 1; i < 24; ++i) if (corr[i] > corr[best]) best = i;

    const int bestEq = majorEquivalent (best % 12, best >= 12);
    float second = -1.0f;
    for (int i = 0; i < 24; ++i)
        if (majorEquivalent (i % 12, i >= 12) != bestEq) second = std::max (second, corr[i]);

    r.root  = best % 12;
    r.minor = best >= 12;
    const float diff = corr[best] - second;
    r.confidence = clampf (diff / 0.12f, 0.0f, 1.0f) * clampf ((corr[best] - 0.2f) / 0.4f, 0.0f, 1.0f);
    return r;
}

inline std::array<bool, 12> scaleMask (int root, bool minor)
{
    std::array<bool, 12> m {};
    if (root < 0) return m;
    static const int steps[7] = { 0, 2, 4, 5, 7, 9, 11 };
    const int eq = majorEquivalent (root, minor);
    for (int s : steps) m[(size_t) ((eq + s) % 12)] = true;
    return m;
}

//==============================================================================
// Небольшой FFT (radix-2)
//==============================================================================
class SmallFFT
{
public:
    void init (int size)
    {
        n = size;
        rev.assign ((size_t) n, 0);
        int bits = 0;
        while ((1 << bits) < n) ++bits;
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            rev[(size_t) i] = r;
        }
        cosT.assign ((size_t) (n / 2), 0.0f);
        sinT.assign ((size_t) (n / 2), 0.0f);
        for (int k = 0; k < n / 2; ++k)
        {
            cosT[(size_t) k] = (float) std::cos (kTwoPi * k / n);
            sinT[(size_t) k] = (float) -std::sin (kTwoPi * k / n);
        }
    }

    void forward (float* re, float* im) const
    {
        for (int i = 0; i < n; ++i)
        {
            const int j = rev[(size_t) i];
            if (j > i) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); }
        }
        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len / 2, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int j = 0; j < half; ++j)
                {
                    const float wr = cosT[(size_t) (j * step)], wi = sinT[(size_t) (j * step)];
                    const int a = i + j, b = i + j + half;
                    const float tr = re[b] * wr - im[b] * wi;
                    const float ti = re[b] * wi + im[b] * wr;
                    re[b] = re[a] - tr; im[b] = im[a] - ti;
                    re[a] += tr;        im[a] += ti;
                }
        }
    }

private:
    int n = 0;
    std::vector<int> rev;
    std::vector<float> cosT, sinT;
};

//==============================================================================
// Анализ нот минусовки (хрома: энергия 12 нот)
//==============================================================================
class ChromaAnalyzer
{
public:
    static constexpr int kN = 8192;
    static constexpr int kHop = 4096;

    void prepare (double sr)
    {
        sampleRate = sr > 1000.0 ? sr : 44100.0;
        fft.init (kN);
        window.assign ((size_t) kN, 0.0f);
        for (int i = 0; i < kN; ++i) window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (kTwoPi * i / kN));
        ring.assign ((size_t) kN, 0.0f);
        re.assign ((size_t) kN, 0.0f);
        im.assign ((size_t) kN, 0.0f);
        mag.assign ((size_t) (kN / 2 + 1), 0.0f);
        reset();
    }

    void reset()
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        pos = 0; count = 0;
        shortC.fill (0.0f);
        longC.fill (0.0f);
    }

    // true - когда был проанализирован новый кадр
    bool pushSample (float x)
    {
        if (ring.empty()) return false;
        ring[(size_t) pos] = x;
        pos = (pos + 1) % kN;
        if (++count < kHop) return false;
        count = 0;
        analyse();
        return true;
    }

    void getShort (float* out12) const { normalised (shortC, out12); }
    void getLong  (float* out12) const { normalised (longC,  out12); }

private:
    static void normalised (const std::array<float, 12>& c, float* out)
    {
        float mx = 0.0f;
        for (float v : c) mx = std::max (mx, v);
        for (int i = 0; i < 12; ++i) out[i] = mx > 1.0e-9f ? c[(size_t) i] / mx : 0.0f;
    }

    void analyse()
    {
        float energy = 0.0f;
        for (int i = 0; i < kN; ++i)
        {
            const float s = ring[(size_t) ((pos + i) % kN)];
            energy += s * s;
            re[(size_t) i] = s * window[(size_t) i];
            im[(size_t) i] = 0.0f;
        }
        if (std::sqrt (energy / kN) < 1.0e-4f) return; // тишина - не учитываем

        fft.forward (re.data(), im.data());
        float maxMag = 0.0f;
        for (int k = 0; k <= kN / 2; ++k)
        {
            mag[(size_t) k] = std::sqrt (re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]);
        }

        const double binHz = sampleRate / kN;
        const int kLo = std::max (2, (int) std::ceil (100.0 / binHz));
        const int kHi = std::min (kN / 2 - 2, (int) std::floor (5000.0 / binHz));
        for (int k = kLo; k <= kHi; ++k) maxMag = std::max (maxMag, mag[(size_t) k]);
        if (maxMag <= 1.0e-9f) return;

        std::array<float, 12> frame {};
        float sum = 0.0f;
        for (int k = kLo; k <= kHi; ++k)
        {
            const float b = mag[(size_t) k];
            if (b < 0.04f * maxMag) continue;
            if (!(b > mag[(size_t) (k - 1)] && b >= mag[(size_t) (k + 1)])) continue;
            const float a = mag[(size_t) (k - 1)], c = mag[(size_t) (k + 1)];
            const float den = a - 2.0f * b + c;
            const float p = std::fabs (den) > 1.0e-12f ? 0.5f * (a - c) / den : 0.0f;
            const double f = (k + clampf (p, -0.5f, 0.5f)) * binHz;
            const int semis = (int) std::lround (12.0 * std::log2 (f / 440.0)) + 9;
            const int pc = ((semis % 12) + 12) % 12;
            const float w = std::sqrt (b);
            frame[(size_t) pc] += w;
            sum += w;
        }
        if (sum <= 1.0e-9f) return;

        for (int i = 0; i < 12; ++i)
        {
            const float v = frame[(size_t) i] / sum;
            shortC[(size_t) i] = shortC[(size_t) i] * 0.90f   + v;
            longC [(size_t) i] = longC [(size_t) i] * 0.9965f + v;
        }
    }

    double sampleRate = 44100.0;
    SmallFFT fft;
    std::vector<float> window, ring, re, im, mag;
    int pos = 0, count = 0;
    std::array<float, 12> shortC {}, longC {};
};

//==============================================================================
// Определение высоты голоса (YIN)
//==============================================================================
class PitchTracker
{
public:
    static constexpr int kW = 512;        // окно анализа (после децимации)
    static constexpr int kHopDec = 128;   // шаг анализа (после децимации)
    static constexpr int kRing = 2048;
    static constexpr int kMaxTau = 400;

    bool  voiced = false;
    float midi = 0.0f;       // высота ноты (MIDI, дробная)
    float confidence = 0.0f; // 0..1
    float rms = 0.0f;

    void prepare (double sr)
    {
        sr = sr > 1000.0 ? sr : 44100.0;
        factor = std::max (1, (int) std::lround (sr / 12000.0));
        fsDec = sr / factor;
        tauMin = std::max (2, (int) (fsDec / 1000.0));
        tauMax = std::min (kMaxTau, (int) (fsDec / 70.0));
        ring.assign ((size_t) kRing, 0.0f);
        lin.assign ((size_t) (kW + kMaxTau + 4), 0.0f);
        reset();
    }

    void reset()
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        pos = 0; acc = 0.0f; accCount = 0; sinceHop = 0;
        voiced = false; midi = 0.0f; confidence = 0.0f; rms = 0.0f;
    }

    // true - когда появилась новая оценка (voiced/midi обновлены)
    bool pushSample (float x)
    {
        if (ring.empty()) return false;
        acc += x;
        if (++accCount < factor) return false;
        const float d = acc / (float) factor;
        acc = 0.0f; accCount = 0;
        ring[(size_t) pos] = d;
        pos = (pos + 1) & (kRing - 1);
        if (++sinceHop < kHopDec) return false;
        sinceHop = 0;
        analyse();
        return true;
    }

private:
    void analyse()
    {
        const int total = kW + tauMax + 1;
        for (int i = 0; i < total; ++i)
            lin[(size_t) i] = ring[(size_t) ((pos - total + i + kRing * 2) & (kRing - 1))];

        float e = 0.0f;
        for (int i = total - kW; i < total; ++i) e += lin[(size_t) i] * lin[(size_t) i];
        rms = std::sqrt (e / kW);
        voiced = false;
        confidence = 0.0f;
        if (rms < 0.002f) return;

        std::array<float, kMaxTau + 2> cmnd {};
        float running = 0.0f;
        cmnd[0] = 1.0f;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            float s = 0.0f;
            for (int j = 0; j < kW; ++j)
            {
                const float d = lin[(size_t) j] - lin[(size_t) (j + tau)];
                s += d * d;
            }
            running += s;
            cmnd[(size_t) tau] = running > 1.0e-12f ? s * (float) tau / running : 1.0f;
        }

        int best = -1;
        for (int tau = tauMin; tau < tauMax; ++tau)
        {
            if (cmnd[(size_t) tau] < 0.15f)
            {
                while (tau + 1 < tauMax && cmnd[(size_t) (tau + 1)] < cmnd[(size_t) tau]) ++tau;
                best = tau;
                break;
            }
        }
        if (best < 0)
        {
            int mi = tauMin;
            for (int tau = tauMin; tau < tauMax; ++tau) if (cmnd[(size_t) tau] < cmnd[(size_t) mi]) mi = tau;
            if (cmnd[(size_t) mi] < 0.30f) best = mi;
        }
        if (best < 0) return;

        float tauF = (float) best;
        if (best > 1 && best < tauMax - 1)
        {
            const float s0 = cmnd[(size_t) (best - 1)], s1 = cmnd[(size_t) best], s2 = cmnd[(size_t) (best + 1)];
            const float den = 2.0f * (2.0f * s1 - s2 - s0);
            if (std::fabs (den) > 1.0e-9f) tauF += clampf ((s2 - s0) / den, -1.0f, 1.0f);
        }
        const double f0 = fsDec / tauF;
        if (f0 < 70.0 || f0 > 1000.0) return;

        voiced = true;
        confidence = clampf (1.0f - cmnd[(size_t) best], 0.0f, 1.0f);
        midi = (float) (69.0 + 12.0 * std::log2 (f0 / 440.0));
    }

    int factor = 4, tauMin = 11, tauMax = 150;
    double fsDec = 11025.0;
    std::vector<float> ring, lin;
    int pos = 0, accCount = 0, sinceHop = 0;
    float acc = 0.0f;
};

//==============================================================================
// Сдвиг высоты (две перекрывающиеся линии задержки). До +-12 полутонов.
//==============================================================================
class PitchShifter
{
public:
    static constexpr int kWindow = 2048;
    static constexpr int kBuf = 8192;                 // степень двойки
    static constexpr int kLatency = kWindow / 2 + 1;  // задержка при "чистом" проходе

    void reset()
    {
        for (auto& b : buf) b.assign ((size_t) kBuf, 0.0f);
        w = 0; phase = 0.0;
    }

    // in/out: по nch каналов (1 или 2). wet: 0 = чистая задержанная копия, 1 = полностью сдвинутый звук.
    void process (const float* in, float* out, int nch, float ratio, float wet)
    {
        for (int c = 0; c < nch; ++c) buf[(size_t) c][(size_t) w] = in[c];

        double ph2 = phase + 0.5;
        if (ph2 >= 1.0) ph2 -= 1.0;
        const float d1 = (float) (phase * kWindow) + 1.0f;
        const float d2 = (float) (ph2 * kWindow) + 1.0f;
        const float g1 = (float) (0.5 - 0.5 * std::cos (kTwoPi * phase));
        const float g2 = 1.0f - g1;

        for (int c = 0; c < nch; ++c)
        {
            const float shifted = g1 * readAt (c, d1) + g2 * readAt (c, d2);
            const float dry = readAt (c, (float) kLatency);
            out[c] = dry + (shifted - dry) * wet;
        }

        phase += (1.0 - (double) ratio) / kWindow;
        phase -= std::floor (phase);
        w = (w + 1) & (kBuf - 1);
    }

private:
    float readAt (int c, float delay) const
    {
        const float rp = (float) w - delay;
        const int i0 = (int) std::floor (rp);
        const float fr = rp - (float) i0;
        const auto& b = buf[(size_t) c];
        const float a0 = b[(size_t) (i0 & (kBuf - 1))];
        const float a1 = b[(size_t) ((i0 + 1) & (kBuf - 1))];
        return a0 + (a1 - a0) * fr;
    }

    std::array<std::vector<float>, 2> buf { std::vector<float> ((size_t) kBuf, 0.0f), std::vector<float> ((size_t) kBuf, 0.0f) };
    int w = 0;
    double phase = 0.0;
};

} // namespace mv
