// Included inside namespace drench after the parameter declarations.
// Passive-style EQ curves are approximations pending reference measurements.
class PassiveEqBank
{
public:
    void reset()
    {
        for (auto& channel : filters) for (auto& f : channel) f.reset();
        valid = false;
    }

protected:
    double rate = 48000.0;
    std::array<std::array<dsp::Biquad, 3>, 2> filters;
    bool valid = false;

    void prepareBank (double sr) { rate = sr > 0 ? sr : 48000.0; reset(); }

    void bell (dsp::Biquad& f, double hz, double gain, double q)
    {
        const double a = std::pow (10.0, gain / 40.0);
        const double w = 2.0 * juce::MathConstants<double>::pi
                         * juce::jlimit (10.0, rate * 0.49, hz) / rate;
        const double alpha = std::sin (w) / (2.0 * q), c = -2.0 * std::cos (w);
        const double a0 = 1.0 + alpha / a;
        f.b0 = (1.0 + alpha * a) / a0; f.b1 = c / a0;
        f.b2 = (1.0 - alpha * a) / a0; f.a1 = c / a0; f.a2 = (1.0 - alpha / a) / a0;
    }

    float run (int ch, float x)
    {
        for (auto& f : filters[(size_t) ch]) x = f.process (ch, x);
        return x;
    }
};

class Rs56Module : private PassiveEqBank
{
    struct Band { bool on; int freq, shape; float gain; };
    static std::array<Band, 3> bands (const Rs56Params& p, bool b)
    {
        if (b) return {{{p.BBassOn,p.BBassFreq,p.BBassShape,p.BBassGain},
                        {p.BTrebleOn,p.BTrebleFreq,p.BTrebleShape,p.BTrebleGain},
                        {p.BTopOn,p.BTopFreq,p.BTopShape,p.BTopGain}}};
        return {{{p.ABassOn,p.ABassFreq,p.ABassShape,p.ABassGain},
                 {p.ATrebleOn,p.ATrebleFreq,p.ATrebleShape,p.ATrebleGain},
                 {p.ATopOn,p.ATopFreq,p.ATopShape,p.ATopGain}}};
    }
public:
    void prepare (double sr, int) { prepareBank (sr); }
    using PassiveEqBank::reset;
    void process (juce::AudioBuffer<float>& buffer, const Rs56Params& p)
    {
        const bool independent = p.mode != 0;
        const auto a = bands (p, false), b = bands (p, independent);
        static constexpr double hz[3][4] {{32,64,128,256},{512,1024,2048,4096},{5800,8192,11600,16400}};
        static constexpr double q[6] {0.45,0.5,0.7,1.1,2.2,4.0};
        for (int ch=0; ch<2; ++ch)
        {
            const auto& bs = ch == 0 ? a : b;
            for (int k=0; k<3; ++k)
            {
                const auto& v=bs[(size_t) k]; auto& f=filters[(size_t) ch][(size_t) k];
                if (!v.on) { f = dsp::Biquad(); continue; }
                const auto freq=hz[k][juce::jlimit(0,3,v.freq)];
                const int shape=juce::jlimit(0,5,v.shape);
                if (shape == 0) f.setLowShelf (rate, freq, v.gain);
                else if (shape == 5) f.setHighShelf (rate, freq, v.gain);
                else bell (f, freq, v.gain, q[shape]);
            }
        }
        const int channels=juce::jmin(2,buffer.getNumChannels());
        if (channels == 0) return;
        const float ga=dsp::dbToGain(p.outA), gb=dsp::dbToGain(p.outB);
        for (int i=0; i<buffer.getNumSamples(); ++i)
        {
            const float l=buffer.getSample(0,i), r=channels>1 ? buffer.getSample(1,i) : l;
            float x=l, y=r;
            if (p.mode == 2) { x=(l+r)*0.5f; y=(l-r)*0.5f; }
            x=run(0,x)*ga; y=run(1,y)*gb;
            if (p.mode == 2) { const float m=x; x=m+y; y=m-y; }
            if (p.monitor == 1) x=y=(x+y)*0.5f;
            else if (p.monitor == 0) y=x;
            else if (p.monitor == 3) x=y;
            const float sign=p.phase ? -1.0f : 1.0f;
            buffer.setSample(0,i,sign*x);
            if (channels>1) buffer.setSample(1,i,sign*y);
        }
    }
};

class Meq5Module : private PassiveEqBank
{
public:
    void prepare (double sr, int) { prepareBank (sr); }
    using PassiveEqBank::reset;
    void process (juce::AudioBuffer<float>& buffer, const Meq5Params& p)
    {
        static constexpr double lo[] {200,300,500,700,1000};
        static constexpr double dip[] {200,300,500,700,1000,1500,2000,3000,4000,5000,7000};
        static constexpr double hi[] {1500,2000,3000,4000,5000};
        for (auto& ch : filters)
        {
            bell(ch[0],lo[juce::jlimit(0,4,p.lowFreq)], p.lowBoost, 0.8);
            bell(ch[1],dip[juce::jlimit(0,10,p.dipFreq)], -p.dip, 1.15);
            bell(ch[2],hi[juce::jlimit(0,4,p.highFreq)], p.highBoost, 0.85);
        }
        const float gain=dsp::dbToGain(p.gain);
        for (int ch=0; ch<juce::jmin(2,buffer.getNumChannels()); ++ch)
        {
            auto* x=buffer.getWritePointer(ch);
            for (int i=0; i<buffer.getNumSamples(); ++i)
                x[i]=(p.eqOn ? run(ch,x[i]) : x[i])*gain;
        }
    }
};
