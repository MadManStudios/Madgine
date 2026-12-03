#pragma once

// Streaming windowed-sinc (Kaiser) resampler for interleaved float audio. Header only, C++17.
//
// Phase addressing is hybrid. For the rate pair in:out, with L = out/gcd and M = in/gcd:
//   Passthrough   in == out
//   Grid          L divides gridPhases (1, 2, 4 ... 256): fixed fractional grid of gridPhases phases, exact
//   Rational      otherwise, if L <= maxRationalPhases: a bank with exactly L phases, exact and drift free
//   Interpolated  otherwise (e.g. 44100 -> 47999) or for setStep(): grid bank + linear interpolation
//                 between neighbouring phases, 32 bit fractional position
// Banks are cached and shared between instances (thread safe). process() does not allocate.
//
// Alignment: output frame m is the input signal at position m * in/out (zero phase). The first
// latencyFrames() input frames after the last real sample must be fed (zeros) to get the tail.
//
// Not thread safe per instance. Quality: see SincOptions; halfWidth/beta define the transition band.

#include "../concepts.h"

#include "Meta/math/pi.h"

namespace Engine {
namespace Audio {

    struct SincOptions {
        int halfWidth = 32; // kernel half width in input frames at fc = 1 (taps = 2 * ceil(halfWidth / fc))
        double beta = 9.0; // Kaiser beta, about 90 dB stop band
        double cutoff = 0.97; // fraction of the lower Nyquist frequency
        int gridPhases = 256; // power of two
        int maxRationalPhases = 1024; // largest L that still gets its own exact bank
        int maxChunk = 2048; // input frames staged per internal step
    };

    template <SampledSource Source>
    struct SincResampler {
        static constexpr int sMaxChannels = 8;

        enum class Mode { Passthrough,
            Grid,
            Rational,
            Interpolated };

        struct Variable { }; // tag: continuously variable step, see setStep

        SincResampler(Source source, uint32_t inRate, uint32_t outRate, int channels, const SincOptions &opt = {})
            : mSource(std::forward<Source>(source))
            , mOpt(sanitize(opt))
            , mCh(channels)
        {
            assert(inRate > 0 && outRate > 0 && channels >= 1 && channels <= sMaxChannels);
            const uint64_t g = std::gcd(inRate, outRate);
            const uint64_t M = inRate / g, L = outRate / g, P = uint64_t(mOpt.gridPhases);
            const double step = double(M) / double(L);

            if (M == 1 && L == 1) {
                mMode = Mode::Passthrough;
                return;
            }
            const double fc = cutoffFor(step);
            if (P % L == 0) {
                mMode = Mode::Grid;
                mBank = getBank(int(P), 0, fc);
                const uint64_t incr = M * (P / L); // input advance per output, in 1/P frames
                mDen = P;
                mWhole = incr / P;
                mRem = incr % P;
            } else if (L <= uint64_t(mOpt.maxRationalPhases)) {
                mMode = Mode::Rational;
                mBank = getBank(int(L), 0, fc);
                mDen = L;
                mWhole = M / L;
                mRem = M % L;
            } else {
                setupInterpolated(step, fc);
            }
            finish();
        }

        // Always Interpolated. The cutoff (and with it the kernel length) is fixed from `step` here, so pass
        // the largest step you intend to use; setStep() later only changes the speed.
        SincResampler(Source source, Variable, double step, int channels, const SincOptions &opt = {})
            : mSource(std::forward<Source>(source))
            , mOpt(sanitize(opt))
            , mCh(channels)
        {
            assert(step > 0.0 && channels >= 1 && channels <= sMaxChannels);
            setupInterpolated(step, cutoffFor(step));
            finish();
        }

        Mode mode() const { return mMode; }
        int channels() const { return mCh; }
        int taps() const { return mTaps; }

        // Input frames that must follow the last real sample to flush the tail
        size_t latencyFrames() const { return mMode == Mode::Passthrough ? 0 : size_t(mH); }

        // Interpolated mode only: input frames per output frame
        void setStep(double step)
        {
            assert(mMode == Mode::Interpolated && step > 0.0);
            mStepQ = uint64_t(std::llround(step * 4294967296.0));
        }

        void reset()
        {
            std::fill(mBuf.begin(), mBuf.end(), 0.0f);
            mIp = mHist;
            mPhase = 0;
            mFrac = 0;
        }

        // Input frames needed to produce exactly outFrames outputs from the current state
        size_t inputFramesFor(size_t outFrames) const
        {
            if (outFrames == 0)
                return 0;
            if (mMode == Mode::Passthrough)
                return outFrames;
            const uint64_t k = outFrames - 1; // advances up to the last wanted output
            int64_t ipLast;
            if (mMode == Mode::Interpolated)
                ipLast = mIp + int64_t((uint64_t(mFrac) + k * mStepQ) >> 32);
            else
                ipLast = mIp + int64_t(k * mWhole + (mPhase + k * mRem) / mDen);
            const int64_t need = ipLast - (mH - 1) + mTaps - mHist;
            return need > 0 ? size_t(need) : 0;
        }

        // Consumes input and writes output until one runs out. Unconsumed input must be passed again.
        std::pair<size_t, bool> render(float *output, size_t frameCount)
        {
            if (mMode == Mode::Passthrough) {
                return mSource.render(output, frameCount);
            }
            bool done = false;
            size_t produced = 0;
            while (produced < frameCount) {                
                const size_t n = std::min(mBuf.size() / mCh - size_t(mHist), inputFramesFor(frameCount - produced));

                auto [renderedSamples, innerDone] = mSource.render(mBuf.data() + size_t(mHist) * mCh, n);
                size_t rendered = renderedSamples / size_t(mCh);
                done = innerDone;

                const int64_t avail = mHist + rendered;

                float *o = output + produced * mCh;
                const size_t cap = frameCount - produced;
                produced += mCh == 1 ? generate<1>(o, cap, avail) : mCh == 2 ? generate<2>(o, cap, avail)
                                                                             : generate<0>(o, cap, avail);

                const int64_t ws = mIp - (mH - 1);
                const bool starved = ws + mTaps > avail;
                
                const size_t shift = size_t(avail - mHist);
                std::memmove(mBuf.data(), mBuf.data() + shift * size_t(mCh), size_t(mHist) * mCh * sizeof(float));
                mIp -= int64_t(shift);
                
                if (!starved)
                    break; // output full
                if (done) {                    
                    break; // input exhausted
                }
            }
            return { produced * mCh, done };
        }

    private:
        struct Bank {
            int taps = 0;
            int phases = 0;
            std::vector<float> c; // phases * taps
        };

        static SincOptions sanitize(SincOptions o)
        {
            int p = 1;
            while (p < o.gridPhases)
                p <<= 1;
            o.gridPhases = std::max(p, 2);
            o.halfWidth = std::max(o.halfWidth, 2);
            o.maxChunk = std::max(o.maxChunk, 1);
            return o;
        }

        double cutoffFor(double step) const { return mOpt.cutoff * std::min(1.0, 1.0 / step); }

        void setupInterpolated(double step, double fc)
        {
            mMode = Mode::Interpolated;
            mBank = getBank(mOpt.gridPhases, 1, fc); // one guard phase for the upper neighbour
            int lg = 0;
            while ((1 << lg) < mOpt.gridPhases)
                ++lg;
            mShift = 32 - lg;
            mMask = (1u << mShift) - 1;
            mInvScale = 1.0f / float(1u << mShift);
            mStepQ = uint64_t(std::llround(step * 4294967296.0));
        }

        void finish()
        {
            mTaps = mBank->taps;
            mH = mTaps / 2;
            mHist = mTaps;
            mBuf.assign((size_t(mHist) + size_t(mOpt.maxChunk)) * size_t(mCh), 0.0f);
            mTmp.assign(size_t(mTaps), 0.0f);
            mIp = mHist;
        }

        template <int CH>
        size_t generate(float *out, size_t cap, int64_t avail)
        {
            const int ch = CH ? CH : mCh;
            const int taps = mTaps;
            size_t p = 0;
            while (p < cap) {
                const int64_t ws = mIp - (mH - 1);
                if (ws + taps > avail)
                    break;

                const float *coef;
                if (mMode == Mode::Interpolated) {
                    const float *c0 = mBank->c.data() + size_t(mFrac >> mShift) * size_t(taps);
                    const float *c1 = c0 + taps;
                    const float t = float(mFrac & mMask) * mInvScale;
                    float *tmp = mTmp.data();
                    for (int k = 0; k < taps; ++k)
                        tmp[k] = c0[k] + t * (c1[k] - c0[k]);
                    coef = tmp;
                } else {
                    coef = mBank->c.data() + size_t(mPhase) * size_t(taps);
                }

                const float *src = mBuf.data() + size_t(ws) * size_t(ch);
                float acc[sMaxChannels] = {};
                for (int k = 0; k < taps; ++k) {
                    const float w = coef[k];
                    const float *s = src + size_t(k) * size_t(ch);
                    for (int c = 0; c < ch; ++c)
                        acc[c] += s[c] * w;
                }
                float *o = out + p * size_t(ch);
                for (int c = 0; c < ch; ++c)
                    o[c] = acc[c];

                if (mMode == Mode::Interpolated) {
                    const uint64_t a = uint64_t(mFrac) + mStepQ;
                    mIp += int64_t(a >> 32);
                    mFrac = uint32_t(a);
                } else {
                    mPhase += mRem;
                    mIp += int64_t(mWhole);
                    if (mPhase >= mDen) {
                        mPhase -= mDen;
                        ++mIp;
                    }
                }
                ++p;
            }
            return p;
        }

        // ---- filter bank ----

        static double bessel0(double x)
        {
            double sum = 1.0, term = 1.0;
            const double q = x * x * 0.25;
            for (int k = 1; k < 64; ++k) {
                term *= q / (double(k) * double(k));
                sum += term;
                if (term < sum * 1e-17)
                    break;
            }
            return sum;
        }

        static std::shared_ptr<const Bank> buildBank(int den, int guard, int halfWidth, double beta, double fc)
        {
            const double R = double(halfWidth) / fc;
            const int h = int(std::ceil(R));
            auto bank = std::make_shared<Bank>();
            bank->taps = 2 * h;
            bank->phases = den + guard;
            bank->c.resize(size_t(bank->phases) * size_t(bank->taps));
            const double i0b = bessel0(beta);
            std::vector<double> row(size_t(bank->taps));
            for (int j = 0; j < bank->phases; ++j) {
                const double f = double(j) / double(den);
                double sum = 0.0;
                for (int k = 0; k < bank->taps; ++k) {
                    const double d = double(k - (h - 1)) - f; // distance from the output position
                    const double x = d / R;
                    double v = 0.0;
                    if (std::fabs(x) < 1.0) {
                        const double a = fc * d;
                        const double s = std::fabs(a) < 1e-12 ? 1.0 : std::sin(Math::PI * a) / (Math::PI * a);
                        v = fc * s * bessel0(beta * std::sqrt(1.0 - x * x)) / i0b;
                    }
                    row[size_t(k)] = v;
                    sum += v;
                }
                for (int k = 0; k < bank->taps; ++k) // unity DC gain in every phase
                    bank->c[size_t(j) * size_t(bank->taps) + size_t(k)] = float(row[size_t(k)] / sum);
            }
            return bank;
        }

        std::shared_ptr<const Bank> getBank(int den, int guard, double fc) const
        {
            using Key = std::tuple<int, int, int, double, double>;
            static std::mutex mutex;
            static std::map<Key, std::weak_ptr<const Bank>> cache;
            const Key key { den, guard, mOpt.halfWidth, mOpt.beta, fc };
            std::lock_guard<std::mutex> lock(mutex);
            auto &slot = cache[key];
            if (auto b = slot.lock())
                return b;
            auto b = buildBank(den, guard, mOpt.halfWidth, mOpt.beta, fc);
            slot = b;
            return b;
        }

        SincOptions mOpt;
        int mCh;
        Mode mMode = Mode::Passthrough;
        std::shared_ptr<const Bank> mBank;
        int mTaps = 0, mH = 0, mHist = 0;

        // Grid / Rational: integer phase counter
        uint64_t mDen = 1, mWhole = 0, mRem = 0, mPhase = 0;
        // Interpolated: Q32 fractional position
        uint64_t mStepQ = 0;
        uint32_t mFrac = 0, mMask = 0;
        int mShift = 0;
        float mInvScale = 0.0f;

        Source mSource;

        int64_t mIp = 0; // integer input position of the next output, in mBuf coordinates
        std::vector<float> mBuf; // [history (taps - 1 frames) | staged input]
        std::vector<float> mTmp;
    };

}
}