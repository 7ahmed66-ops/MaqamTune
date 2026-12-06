#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

// كاشف درجة بخوارزمية YIN.
// بيقلّل الـ sample rate لحوالي 12kHz عشان الأداء، وبيطلع تقدير كل ~10ms.
class PitchTracker
{
public:
    struct Result
    {
        float freq = 0.0f;        // Hz (0 = مفيش درجة)
        float confidence = 0.0f;  // 0..1
    };

    void prepare(double sampleRate)
    {
        decim = std::max(1, (int) std::lround(sampleRate / 12000.0));
        dsr = sampleRate / (double) decim;

        tauMin = std::max(2, (int) (dsr / 1000.0));        // أعلى تردد ~1000Hz
        tauMax = std::min(kWindow, (int) (dsr / 60.0) + 1); // أقل تردد ~60Hz

        ring.assign((size_t) kRing, 0.0f);
        frame.assign((size_t) (kWindow + tauMax + 2), 0.0f);
        diff.assign((size_t) (tauMax + 2), 0.0f);
        cmnd.assign((size_t) (tauMax + 2), 0.0f);

        writePos = 0; accum = 0.0f; accumCount = 0; sinceDetect = 0;
    }

    double hopSeconds() const { return (double) (kHop * decim) / (dsr * decim); }

    // بنغذّيه sample sample. بيرجّع true لما يكون فيه تقدير جديد في `out`.
    bool push(float x, Result& out)
    {
        accum += x;
        if (++accumCount < decim)
            return false;

        const float s = accum / (float) decim;
        accum = 0.0f; accumCount = 0;

        ring[(size_t) writePos] = s;
        writePos = (writePos + 1) & (kRing - 1);

        if (++sinceDetect < kHop)
            return false;

        sinceDetect = 0;
        out = detect();
        return true;
    }

private:
    static constexpr int kWindow = 512;
    static constexpr int kRing = 2048;
    static constexpr int kHop = 128;

    Result detect()
    {
        const int n = kWindow + tauMax;
        // آخر n عينة بالترتيب
        for (int i = 0; i < n; ++i)
            frame[(size_t) i] = ring[(size_t) ((writePos - n + i) & (kRing - 1))];

        // بوابة المستوى
        float energy = 0.0f;
        for (int i = 0; i < kWindow; ++i)
            energy += frame[(size_t) i] * frame[(size_t) i];
        if (energy / (float) kWindow < 1.0e-5f)
            return {};

        // difference function
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            float sum = 0.0f;
            for (int j = 0; j < kWindow; ++j)
            {
                const float d = frame[(size_t) j] - frame[(size_t) (j + tau)];
                sum += d * d;
            }
            diff[(size_t) tau] = sum;
        }

        // cumulative mean normalised difference
        cmnd[0] = 1.0f;
        float running = 0.0f;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            running += diff[(size_t) tau];
            cmnd[(size_t) tau] = running > 0.0f ? diff[(size_t) tau] * (float) tau / running : 1.0f;
        }

        // أول نزول تحت العتبة
        constexpr float threshold = 0.15f;
        int best = -1;
        for (int tau = tauMin; tau < tauMax; ++tau)
        {
            if (cmnd[(size_t) tau] < threshold)
            {
                while (tau + 1 < tauMax && cmnd[(size_t) (tau + 1)] < cmnd[(size_t) tau])
                    ++tau;
                best = tau;
                break;
            }
        }

        if (best < 0) // مفيش حاجة تحت العتبة: خد أقل قيمة لو معقولة
        {
            float m = 1.0f;
            for (int tau = tauMin; tau < tauMax; ++tau)
                if (cmnd[(size_t) tau] < m) { m = cmnd[(size_t) tau]; best = tau; }
            if (best < 0 || m > 0.4f)
                return {};
        }

        // parabolic interpolation
        float tauF = (float) best;
        if (best > 1 && best < tauMax)
        {
            const float s0 = cmnd[(size_t) (best - 1)];
            const float s1 = cmnd[(size_t) best];
            const float s2 = cmnd[(size_t) (best + 1)];
            const float denom = s0 - 2.0f * s1 + s2;
            if (std::abs(denom) > 1.0e-9f)
                tauF += 0.5f * (s0 - s2) / denom;
        }

        Result r;
        r.freq = (float) (dsr / (double) tauF);
        r.confidence = std::clamp(1.0f - cmnd[(size_t) best], 0.0f, 1.0f);
        return r;
    }

    int decim = 4, tauMin = 12, tauMax = 200;
    double dsr = 12000.0;
    int writePos = 0, accumCount = 0, sinceDetect = 0;
    float accum = 0.0f;
    std::vector<float> ring, frame, diff, cmnd;
};
