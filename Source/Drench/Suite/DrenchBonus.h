// Included inside namespace drench. Independent, original DSP approximations.
class ClaMixModule
{
    double sr=48000;
    std::array<dsp::Biquad,2> low, high;
    float env=0, gain=1;
    std::array<float,2> vu {};
    std::array<std::atomic<float>,2> display;
public:
    void prepare(double rate,int) { sr=rate; reset(); }
    void reset() { for(auto& f:low) f.reset(); for(auto& f:high) f.reset(); env=0; gain=1; vu.fill(0); for(auto& v:display) v.store(-100); }
    float meter(int ch) const noexcept { return display[(size_t)ch].load(); }
    void process(juce::AudioBuffer<float>& b,const ClaMixParams& p)
    {
        for(int c=0;c<2;++c) { low[c].setLowShelf(sr,110,p.bass); high[c].setHighShelf(sr,7000,p.treble); }
        const float in=dsp::dbToGain(p.input), out=dsp::dbToGain(p.output-(p.link?p.input:0));
        const float att=(float)std::exp(-1/(sr*(p.glueType ? .008 : .025)));
        const float rel=(float)std::exp(-1/(sr*(p.glueType ? .09 : .22)));
        const int nc=juce::jmin(2,b.getNumChannels());
        for(int i=0;i<b.getNumSamples();++i)
        {
            float x[2]={}, peak=0;
            for(int c=0;c<nc;++c) {
                x[c]=b.getSample(c,i)*in;
                if(p.bassOn) x[c]=low[c].process(c,x[c]);
                if(p.trebleOn) x[c]=high[c].process(c,x[c]);
                peak=juce::jmax(peak,std::abs(x[c]));
            }
            env=(peak>env ? att : rel)*env+(1-(peak>env ? att : rel))*peak;
            const float db=dsp::gainToDb(juce::jmax(env,1.0e-8f));
            const float reduction=p.glueOn ? juce::jmax(0.0f,db+18.0f+p.glue)*0.67f : 0;
            const float target=dsp::dbToGain(-reduction);
            gain += (target-gain)*(target<gain ? .02f : .001f);
            for(int c=0;c<nc;++c) {
                float y=x[c]*gain;
                if(p.driveOn && std::abs(p.drive)>0.001f) {
                    const float drive=dsp::dbToGain(p.drive);
                    y=std::tanh(y*drive)/drive;
                }
                const float output=y*out;
                const float level=p.meter==0 ? x[c] : p.meter==1 ? output : gain;
                vu[c]+=.0008f*(level*level-vu[c]);
                b.setSample(c,i,output);
            }
        }
        for(int c=0;c<nc;++c) display[c].store(10*std::log10(juce::jmax(1.0e-10f,vu[c]))-(c?p.calR:p.calL));
    }
};

class GodParticleModule
{
    double sr=48000;
    std::array<dsp::Biquad,2> lo,mid,hi;
    float env=0, limit=1;
public:
    void prepare(double rate,int) { sr=rate; reset(); }
    void reset() { for(auto* bank:{&lo,&mid,&hi}) for(auto& f:*bank) f.reset(); env=0; limit=1; }
    void process(juce::AudioBuffer<float>& b,const GodParticleParams& p)
    {
        for(int c=0;c<2;++c) {
            lo[c].setLowShelf(sr,100,p.low); hi[c].setHighShelf(sr,8000,p.high);
            auto& f=mid[c]; const double a=std::pow(10.0,p.mid/40.0), w=2*juce::MathConstants<double>::pi*1000/sr;
            const double alpha=std::sin(w)/1.4, d=1+alpha/a;
            f.b0=(1+alpha*a)/d; f.b1=-2*std::cos(w)/d; f.b2=(1-alpha*a)/d;
            f.a1=f.b1; f.a2=(1-alpha/a)/d;
        }
        const float in=dsp::dbToGain(p.input), out=dsp::dbToGain(p.output), lg=dsp::dbToGain(p.limitGain);
        const float release=(float)std::exp(-1/(sr*.08));
        const int nc=juce::jmin(2,b.getNumChannels());
        for(int i=0;i<b.getNumSamples();++i) {
            float x[2]={}, peak=0;
            for(int c=0;c<nc;++c) {
                float y=b.getSample(c,i)*in;
                if(p.eqOn) y=hi[c].process(c,mid[c].process(c,lo[c].process(c,y)));
                if(p.characterOn) {
                    const float drive=0.5f+p.character*.025f;
                    y=std::tanh(y*drive)/std::tanh(drive);
                }
                x[c]=y*(p.limitOn?lg:1); peak=juce::jmax(peak,std::abs(x[c]));
            }
            env=juce::jmax(peak,env*release);
            const float wanted=p.limitOn ? juce::jmin(1.0f,.98f/juce::jmax(env,1.0e-8f)) : 1;
            limit=juce::jmin(wanted,limit*release+1-release);
            for(int c=0;c<nc;++c) b.setSample(c,i,x[c]*limit*out);
        }
    }
};

// Transient-triggered body synthesis, saturation and a short stereo ambience.
class DrumButterModule
{
    double sr=48000;
    std::array<dsp::Biquad,2> low;
    std::array<std::vector<float>,2> delay;
    int pos=0; float fast=0,slow=0,body=0,attack=0,phase=0,compGain=1;
public:
    void prepare(double rate,int) {
        sr=rate; for(auto& d:delay) d.assign((size_t)juce::jmax(2,(int)(sr*.15)),0); reset();
    }
    void reset() { for(auto& d:delay) std::fill(d.begin(),d.end(),0); for(auto& f:low) f.reset();
        pos=0; fast=slow=body=attack=phase=0; compGain=1; }
    void process(juce::AudioBuffer<float>& b,const DrumButterParams& p) {
        if(delay[0].empty()) return;
        for(auto& f:low) f.setLowPass(sr,180);
        const float af=(float)std::exp(-1/(sr*.001)), as=(float)std::exp(-1/(sr*.035));
        const float bd=(float)std::exp(-6.9/(sr*p.boomDecay*.001));
        const float ad=(float)std::exp(-6.9/(sr*p.shackDecay*.001));
        const int len=(int)delay[0].size(), pre=juce::jlimit(1,len-1,(int)(p.preDelay*.001*sr)+1);
        const int nc=juce::jmin(2,b.getNumChannels());
        for(int i=0;i<b.getNumSamples();++i) {
            float x[2]={}, peak=0;
            for(int c=0;c<nc;++c) { x[c]=b.getSample(c,i); peak=juce::jmax(peak,std::abs(x[c])); }
            fast=af*fast+(1-af)*peak; slow=as*slow+(1-as)*peak;
            const float transient=juce::jmax(0.0f,fast-slow);
            if(transient>p.boomThresh*.001f && body<.08f) { body=juce::jmin(1.0f,transient*4); phase=0; }
            if(transient>p.shackThresh*.001f) attack=juce::jmin(1.0f,transient*3);
            const float modeFactor=0.6f+0.18f*p.compMode;
            const float th=1.0f/(1+slow*(p.comp*.045f)*modeFactor);
            compGain+=.003f*(th-compGain);
            phase+=(float)(2*juce::MathConstants<double>::pi*p.boomPitch/sr);
            if(phase>6.283186f) phase-=6.283186f;
            const float bass=std::sin(phase)*body*p.boom*.007f;
            body*=bd; attack*=ad;
            for(int c=0;c<nc;++c) {
                float y=x[c]; const float lo=low[c].process(c,y);
                y += bass + (y-lo)*attack*p.shack*.012f;
                y += (y-lo)*p.shift*.0015f;
                y*=compGain;
                const float drive=1+p.sat*.04f;
                if(p.sat>0) {
                    const float d=drive*(.75f+p.satFlavor*.005f)*(0.75f+.12f*p.satMode);
                    y=p.satMode%2 ? std::tanh(y*d)/std::tanh(d)
                                  : (2.0f/juce::MathConstants<float>::pi)*std::atan(y*d);
                }
                y+=p.more*(.0015f+.0015f*p.moreMode)*(y-x[c]);
                auto& d=delay[c]; const int read=(pos+len-pre-(c?17:0)+len)%len;
                const float wet=d[(size_t)read]; d[(size_t)pos]=y;
                y+=wet*p.space*.006f*(c ? .5f+p.spaceWidth*.005f : 1);
                b.setSample(c,i,x[c]+(y-x[c])*p.magnitude*.01f);
            }
            if(++pos>=len) pos=0;
        }
    }
};

class WlmModule
{
    dsp::LoudnessMeter meter;
    std::array<dsp::Biquad,2> hp,lp;
    juce::AudioBuffer<float> scratch;
    double sr=48000; bool resetState=false;
public:
    void prepare(double rate,int block) { sr=rate; meter.prepare(rate,block); scratch.setSize(2,block); reset(); }
    void reset() { meter.reset(); for(auto& f:hp) f.reset(); for(auto& f:lp) f.reset(); resetState=false; }
    void process(juce::AudioBuffer<float>& b,const WlmParams& p,const TransportState& t) {
        if(p.reset!=resetState) { meter.requestHistoryReset(); resetState=p.reset; }
        if(!p.running) return;
        // Host stopped transport is not a measurement gate unless position is available.
        juce::ignoreUnused(t);
        if(!p.highPass && !p.lowPass) { meter.process(b); return; }
        const int nc=juce::jmin(2,b.getNumChannels()), n=b.getNumSamples();
        if(n>scratch.getNumSamples()) return;
        juce::AudioBuffer<float> view(scratch.getArrayOfWritePointers(),nc,n);
        for(int c=0;c<nc;++c) {
            hp[c].setHighPass(sr,p.hpFreq); lp[c].setLowPass(sr,p.lpFreq);
            for(int i=0;i<n;++i) {
                float x=b.getSample(c,i);
                if(p.highPass) x=hp[c].process(c,x);
                if(p.lowPass) x=lp[c].process(c,x);
                view.setSample(c,i,x);
            }
        }
        meter.process(view);
    }
    float momentary() const { return meter.momentaryLufs.load(); }
    float shortTerm() const { return meter.shortTermLufs.load(); }
    float integrated() const { return meter.integratedLufs.load(); }
    float range() const { return meter.loudnessRange.load(); }
    float peak() const { return meter.truePeakDb.load(); }
};

class WavesTuneModule
{
    double sr=48000;
    std::array<std::vector<float>,2> delay;
    std::array<float,1024> history {};
    int write=0, hist=0, counter=0, stable=0; float pending=1;
    float phase=0, ratio=1, goal=1, confidence=0, vibratoPhase=0;
    void detect(const WavesTuneParams& p) {
        // Normalized autocorrelation on the decimated mono history.
        const double fs=sr/4;
        const int minLag=juce::jmax(2,(int)(fs/1000)), maxLag=juce::jmin(420,(int)(fs/65));
        float best=0; int lagBest=0;
        for(int lag=minLag;lag<=maxLag;++lag) {
            float xy=0,xx=0,yy=0;
            for(int k=0;k<480;++k) {
                float x=history[(hist-1-k+2048)&1023], y=history[(hist-1-k-lag+2048)&1023];
                xy+=x*y; xx+=x*x; yy+=y*y;
            }
            const float v=xy/std::sqrt(1.0e-12f+xx*yy);
            if(v>best*1.015f) { best=v; lagBest=lag; }
        }
        confidence=best;
        if(best<.7f || lagBest==0) { goal=1; return; }
        const double hz=fs/lagBest, midi=69+12*std::log2(hz/p.reference);
        static constexpr int scales[6][12]={{1,1,1,1,1,1,1,1,1,1,1,1},
            {1,0,1,0,1,1,0,1,0,1,0,1},{1,0,1,1,0,1,0,1,1,0,1,0},
            {1,0,1,1,0,1,0,1,0,1,1,0},{1,0,1,0,1,1,0,1,0,1,1,0},
            {1,0,1,0,1,0,0,1,0,1,0,0}};
        int nearest=(int)std::round(midi); double dist=100;
        for(int n=(int)std::floor(midi)-2;n<=(int)std::ceil(midi)+2;++n)
            if(scales[juce::jlimit(0,5,p.scale)][(n-p.root+120)%12] && std::abs(n-midi)<dist)
                { nearest=n; dist=std::abs(n-midi); }
        const double delta=(nearest-midi);
        const float next=std::abs(delta)*100<=p.toleranceCents ? 1.0f : (float)std::pow(2.0,delta*p.amount*.01/12);
        if(std::abs(next-pending)>.003f) { pending=next; stable=0; }
        else stable+=1024;
        if(stable>=p.toleranceTime*.001*sr) goal=pending;
    }
public:
    void prepare(double rate,int) { sr=rate; for(auto& d:delay) d.assign((size_t)juce::jmax(4096,(int)(sr*.12)),0); reset(); }
    void reset() { for(auto& d:delay) std::fill(d.begin(),d.end(),0); history.fill(0); write=hist=counter=0; phase=vibratoPhase=0; ratio=goal=pending=1; confidence=0; stable=0; }
    void process(juce::AudioBuffer<float>& b,const WavesTuneParams& p) {
        if(delay[0].empty()) return;
        const int len=(int)delay[0].size(), nc=juce::jmin(2,b.getNumChannels());
        const float window=(float)(sr*.04), base=(float)(sr*.01);
        const float smooth=1-(float)std::exp(-1/(sr*juce::jmax(.001,(p.speed+p.transition*.25)*.001)));
        for(int i=0;i<b.getNumSamples();++i) {
            float x[2]={}, mono=0;
            for(int c=0;c<nc;++c) { x[c]=b.getSample(c,i); mono+=x[c]/juce::jmax(1,nc); delay[c][(size_t)write]=x[c]; }
            if((counter&3)==0) { history[(size_t)hist]=mono; hist=(hist+1)&1023; }
            if(++counter>=1024) { counter=0; detect(p); }
            ratio+=smooth*(goal-ratio);
            vibratoPhase+=(float)(2*juce::MathConstants<double>::pi*5.5/sr);
            if(vibratoPhase>6.283186f) vibratoPhase-=6.283186f;
            const float vibrato=p.vibratoOn ? 1.0f+std::sin(vibratoPhase)*p.vibratoDepth*.0004f : 1.0f;
            const float r=p.correctionOn ? ratio*vibrato : 1;

            if(!p.correctionOn) { if(++write>=len) write=0; continue; }
            const float p1=phase, p2=phase<.5f ? phase+.5f : phase-.5f;
            const float w1=.5f-.5f*std::cos(2*juce::MathConstants<float>::pi*p1), w2=1-w1;
            for(int c=0;c<nc;++c) {
                auto read=[&](float ph) { float at=write-base-ph*window; while(at<0) at+=len;
                    int a=(int)at; float f=at-a; return delay[c][(size_t)a]*(1-f)+delay[c][(size_t)((a+1)%len)]*f; };
                b.setSample(c,i,w1*read(p1)+w2*read(p2));
            }
            phase+=(1-r)/window; phase-=std::floor(phase);
            if(++write>=len) write=0;
        }
    }
};
