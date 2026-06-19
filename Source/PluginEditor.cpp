#include "PluginEditor.h"
#include "PluginProcessor.h"
#include <cmath>

static constexpr double Fmin=18.0, Fmax=22000.0;
static constexpr float  Dmin=-20.f, Dmax=20.f;

//==============================================================================
NeveLAF::NeveLAF()
{
    setColour(juce::PopupMenu::backgroundColourId,            NP::bg1);
    setColour(juce::PopupMenu::textColourId,                  NP::text0);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, NP::bg3);
    setColour(juce::PopupMenu::highlightedTextColourId,       NP::text0);
    setColour(juce::Slider::textBoxTextColourId,              NP::text0);
    setColour(juce::Slider::textBoxBackgroundColourId,        juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxOutlineColourId,           juce::Colours::transparentBlack);
    setColour(juce::Label::textColourId,                      NP::text0);
}

void NeveLAF::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h,
                                float pos, float sA, float eA, juce::Slider&)
{
    float cx=x+w*.5f, cy=y+h*.5f, R=juce::jmin(w,h)*.5f-3.f;
    float angle=sA+pos*(eA-sA);
    { juce::Path arc; arc.addCentredArc(cx,cy,R,R,0,sA,eA,true);
      g.setColour(NP::bg0); g.strokePath(arc,juce::PathStrokeType(3.5f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded)); }
    g.setColour(NP::border); g.drawEllipse(cx-R,cy-R,R*2,R*2,.7f);
    float br=R*.72f;
    g.setColour(NP::bg3); g.fillEllipse(cx-br,cy-br,br*2,br*2);
    g.setColour(NP::bg2); g.drawEllipse(cx-br,cy-br,br*2,br*2,.6f);
    { juce::Path p; p.addRectangle(-1.5f,-(br-3.f),3.f,br*.55f);
      p.applyTransform(juce::AffineTransform::rotation(angle).translated(cx,cy));
      g.setColour(juce::Colour(0xffc8d7e4).withAlpha(.65f)); g.fillPath(p); }
}

void NeveLAF::drawPopupMenuBackground(juce::Graphics& g, int w, int h)
{ g.setColour(NP::bg1); g.fillRoundedRectangle(0,0,w,h,6.f);
  g.setColour(NP::border); g.drawRoundedRectangle(.5f,.5f,w-1.f,h-1.f,6.f,.6f); }

void NeveLAF::drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area,
    bool sep,bool,bool hl,bool ticked,bool,const juce::String& text,const juce::String&,
    const juce::Drawable*,const juce::Colour*)
{
    if(sep){g.setColour(NP::border);g.fillRect(area.getX()+4,area.getCentreY(),area.getWidth()-8,1);return;}
    if(hl){g.setColour(NP::bg3);g.fillRoundedRectangle(area.reduced(2,1).toFloat(),4.f);}
    g.setColour(ticked?NP::blue:NP::text0);
    g.setFont(juce::Font(juce::FontOptions(12.f)));
    g.drawText(text,area.reduced(10,0),juce::Justification::centredLeft);
}

//==============================================================================
// SpectrumAnalyser
//==============================================================================
SpectrumAnalyser::SpectrumAnalyser() { startTimerHz(30); }

void SpectrumAnalyser::pushBuffer(const juce::AudioBuffer<float>& buf)
{
    auto* d=buf.getReadPointer(0);
    for(int i=0;i<buf.getNumSamples();++i){
        fifo[fifoIdx++]=d[i];
        if(fifoIdx==kSize){fifoIdx=0;runFFT();}
    }
}

void SpectrumAnalyser::runFFT()
{
    std::copy(fifo.begin(),fifo.end(),fftBuf.begin());
    std::fill(fftBuf.begin()+kSize,fftBuf.end(),0.f);
    window.multiplyWithWindowingTable(fftBuf.data(),kSize);
    fft.performFrequencyOnlyForwardTransform(fftBuf.data());
    for(int i=0;i<kSize/2;++i){
        float v=juce::jmap(juce::Decibels::gainToDecibels(fftBuf[i]/(float)kSize),
                           -80.f,0.f,0.f,1.f);
        scope[i]=juce::jlimit(0.f,1.f,v);
    }
    ready=true;
}

float SpectrumAnalyser::binToX(int bin, int W) const
{
    double f=bin*44100.0/kSize;
    if(f<Fmin)return -1.f;
    if(f>Fmax)return (float)W+1.f;
    return (float)(std::log(f/Fmin)/std::log(Fmax/Fmin)*W);
}

void SpectrumAnalyser::paint(juce::Graphics& g)
{
    if(!ready) return;
    const int W=getWidth(), H=getHeight(), N=kSize/2;
    for(int i=0;i<N;++i) smooth[i]+=(scope[i]-smooth[i])*.2f;

    juce::Path fill, line;
    bool started=false;
    for(int i=2;i<N;++i){
        float x=binToX(i,W);
        if(x<0||x>W) continue;
        float y=H-(smooth[i]*(float)H*.88f);
        if(!started){
            fill.startNewSubPath(0.f,(float)H);
            fill.lineTo(x,y);
            line.startNewSubPath(x,y);
            started=true;
        } else {
            fill.lineTo(x,y);
            line.lineTo(x,y);
        }
    }
    if(started){
        fill.lineTo((float)W,(float)H);
        fill.closeSubPath();
        g.setColour(juce::Colour(0xff1c2a38).withAlpha(.88f));
        g.fillPath(fill);
        g.setColour(juce::Colour(0xff253f55).withAlpha(.95f));
        g.strokePath(line,juce::PathStrokeType(.8f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
    }
}

//==============================================================================
// EQDisplay
//==============================================================================
EQDisplay::EQDisplay(Neve1073EQAudioProcessor& p, SpectrumAnalyser& sa)
    : proc(p), analyser(sa) { startTimerHz(30); }

float EQDisplay::fx(double f) const { return (float)(std::log(f/Fmin)/std::log(Fmax/Fmin)*getWidth()); }
float EQDisplay::fy(float db) const { return (float)((1.f-(db-Dmin)/(Dmax-Dmin))*getHeight()); }

float EQDisplay::getDB(double freq) const
{
    const double sr=44100.0;
    auto bqM=[&](const Biquad& b,double f)->double{
        double w=2.0*M_PI*f/sr,c1=cos(w),c2=cos(2*w),s1=sin(w),s2=sin(2*w);
        double nR=b.b0+b.b1*c1+b.b2*c2,nI=-(b.b1*s1+b.b2*s2);
        double dR=1+b.a1*c1+b.a2*c2,dI=-(b.a1*s1+b.a2*s2);
        double d2=dR*dR+dI*dI; if(d2<1e-30)return 0.0;
        return 10.0*log10((nR*nR+nI*nI)/d2);
    };
    const auto& eq=proc.eqProcs[0];
    if(!eq.eqEnabled) return 0.f;
    double db=0;
    db+=bqM(eq.hp1,freq); db+=bqM(eq.hp2,freq);
    db+=bqM(eq.lf,freq);  db+=bqM(eq.mf,freq); db+=bqM(eq.hf,freq);
    return (float)db;
}

void EQDisplay::paint(juce::Graphics& g)
{
    const int W=getWidth(), H=getHeight();
    const auto& eq=proc.eqProcs[0];

    g.setColour(NP::eqBg); g.fillRect(getLocalBounds());

    // Spectrum behind everything
    analyser.setBounds(getLocalBounds());
    analyser.paint(g);

    // Grid horizontal
    g.setFont(juce::Font(juce::FontOptions(7.5f)));
    for(int db:{-15,-10,-5,0,5,10,15}){
        float y=fy((float)db);
        g.setColour(db==0?juce::Colour(0xff1e4060):NP::eqGrid);
        g.fillRect(0.f,y,(float)W,db==0?.7f:.35f);
        if(db!=0){g.setColour(NP::text2.withAlpha(.4f));g.drawText(juce::String(db),3,(int)y-8,22,14,juce::Justification::centredLeft);}
    }
    // Grid vertical
    g.setFont(juce::Font(juce::FontOptions(7.f)));
    for(double f:{30.,50.,100.,200.,500.,1000.,2000.,5000.,10000.,20000.}){
        float x=fx(f);
        g.setColour(NP::eqGrid); g.fillRect(x,0.f,.35f,(float)H);
        juce::String lbl=f>=1000?juce::String(f/1000,0)+"k":juce::String((int)f);
        g.setColour(NP::text2.withAlpha(.35f));
        g.drawText(lbl,(int)x-10,H-12,24,10,juce::Justification::centred);
    }

    // HF glow
    if(fabs(eq.hfGainDb)>.3){
        float a=juce::jlimit(0.f,1.f,(float)fabs(eq.hfGainDb)/16.f);
        auto col=eq.hfGainDb>0?NP::blue:NP::accent;
        juce::ColourGradient gr(col.withAlpha(0.f),fx(5000),0,col.withAlpha(a*.26f),(float)W,0,false);
        g.setGradientFill(gr); g.fillRect(fx(5000),0.f,(float)W-fx(5000),(float)H);
        g.setGradientFill(juce::ColourGradient());
    }
    // LF glow
    if(eq.lfIndex>=0&&fabs(eq.lfGainDb)>.5){
        float x=fx(Neve1073EQProcessor::kLFFreqs[eq.lfIndex]);
        float a=juce::jlimit(0.f,1.f,(float)fabs(eq.lfGainDb)/16.f)*.16f;
        juce::ColourGradient g1(NP::accent.withAlpha(0.f),x-50,0,NP::accent.withAlpha(a),x,0,false);
        g.setGradientFill(g1); g.fillRect(x-50.f,0.f,50.f,(float)H);
        juce::ColourGradient g2(NP::accent.withAlpha(a),x,0,NP::accent.withAlpha(0.f),x+60,0,false);
        g.setGradientFill(g2); g.fillRect(x,0.f,60.f,(float)H);
        g.setGradientFill(juce::ColourGradient());
    }
    // MF glow
    if(eq.mfIndex>=0&&fabs(eq.mfGainDb)>.5){
        float x=fx(Neve1073EQProcessor::kMFFreqs[eq.mfIndex]);
        float a=juce::jlimit(0.f,1.f,(float)fabs(eq.mfGainDb)/18.f)*.16f;
        juce::ColourGradient g1(NP::blue.withAlpha(0.f),x-55,0,NP::blue.withAlpha(a),x,0,false);
        g.setGradientFill(g1); g.fillRect(x-55.f,0.f,55.f,(float)H);
        juce::ColourGradient g2(NP::blue.withAlpha(a),x,0,NP::blue.withAlpha(0.f),x+55,0,false);
        g.setGradientFill(g2); g.fillRect(x,0.f,55.f,(float)H);
        g.setGradientFill(juce::ColourGradient());
    }

    // EQ curve
    juce::Path curve;
    for(int px=0;px<W;px++){
        double f=Fmin*pow(Fmax/Fmin,(double)px/W);
        float y=fy(juce::jlimit(Dmin,Dmax,getDB(f)));
        if(px==0) curve.startNewSubPath(px,y); else curve.lineTo(px,y);
    }
    juce::Path fill=curve;
    fill.lineTo((float)W,fy(0.f)); fill.lineTo(0.f,fy(0.f)); fill.closeSubPath();
    g.setColour(juce::Colour(0x08ffffff)); g.fillPath(fill);
    g.setColour(juce::Colour(0xe5e8eee0));
    g.strokePath(curve,juce::PathStrokeType(1.5f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));

    // MF dot
    if(eq.mfIndex>=0&&fabs(eq.mfGainDb)>.3f&&eq.eqEnabled){
        float xp=fx(Neve1073EQProcessor::kMFFreqs[eq.mfIndex]);
        float yp=fy(juce::jlimit(Dmin,Dmax,getDB(Neve1073EQProcessor::kMFFreqs[eq.mfIndex])));
        g.setColour(NP::eqBg); g.fillEllipse(xp-4.f,yp-4.f,8.f,8.f);
        g.setColour(NP::blue); g.fillEllipse(xp-2.5f,yp-2.5f,5.f,5.f);
    }
    // HPF dot
    if(eq.hpfIndex>=0&&eq.eqEnabled){
        float xp=fx(Neve1073EQProcessor::kHPFreqs[eq.hpfIndex]);
        float yp=fy(juce::jlimit(Dmin,Dmax,getDB(Neve1073EQProcessor::kHPFreqs[eq.hpfIndex])));
        g.setColour(NP::eqBg); g.fillEllipse(xp-4.f,yp-4.f,8.f,8.f);
        g.setColour(NP::text1); g.fillEllipse(xp-2.5f,yp-2.5f,5.f,5.f);
    }
    g.setColour(NP::border.withAlpha(.5f)); g.drawRect(getLocalBounds().toFloat(),.5f);
}

//==============================================================================
// VUMeter
//==============================================================================
VUMeter::VUMeter(Neve1073EQAudioProcessor& p) : proc(p) { startTimerHz(30); }

void VUMeter::paint(juce::Graphics& g)
{
    const int W=getWidth(), H=getHeight();
    g.setColour(NP::bg0); g.fillRect(0,0,W,H);
    g.setColour(NP::border); g.drawRect(0,0,W,H,1);

    float pL=proc.peakL.load(), pR=proc.peakR.load();

    // dB scale
    g.setFont(juce::Font(juce::FontOptions(6.f)));
    for(float db:{0.f,-6.f,-12.f,-18.f,-24.f,-36.f}){
        float norm=juce::jlimit(0.f,1.f,(db+42.f)/42.f);
        float y=2.f+(1.f-norm)*(H-4.f);
        g.setColour(NP::text2.withAlpha(.4f));
        g.fillRect(0.f,y,(float)W,.4f);
    }

    auto drawBar=[&](float peak, int x, int bw){
        float dbVal=juce::Decibels::gainToDecibels(peak+1e-9f);
        float norm=juce::jlimit(0.f,1.f,(dbVal+42.f)/42.f);
        int barH=(int)(norm*(H-4));
        int barY=H-2-barH;
        for(int py=barY;py<H-2;py++){
            float frac=(float)(py-barY)/(float)std::max(1,barH);
            juce::Colour col = frac>.85f ? NP::accentH
                             : frac>.65f ? juce::Colour(0xffe67e22)
                                         : NP::blue;
            g.setColour(col.withAlpha(.85f));
            g.fillRect(x+1,py,bw-2,1);
        }
    };
    int bw=(W-2)/2;
    drawBar(pL,0,bw+1);
    drawBar(pR,bw+1,W-bw-1);
}

//==============================================================================
// VeloKnob
//==============================================================================
VeloKnob::VeloKnob(const juce::String& name,
                    juce::AudioProcessorValueTreeState& apvts,
                    const juce::String& pid, NeveLAF& laf)
{
    knob.setLookAndFeel(&laf);
    knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    knob.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
    knob.setDoubleClickReturnValue(true,0.0);
    addAndMakeVisible(knob);

    valLbl.setFont(juce::Font(juce::FontOptions(9.f,juce::Font::bold)));
    valLbl.setColour(juce::Label::backgroundColourId,NP::bg0);
    valLbl.setColour(juce::Label::textColourId,NP::accent);
    valLbl.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(valLbl);

    nameLbl.setText(name,juce::dontSendNotification);
    nameLbl.setFont(juce::Font(juce::FontOptions(8.f)));
    nameLbl.setColour(juce::Label::textColourId,NP::text1);
    nameLbl.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(nameLbl);

    attach=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,pid,knob);
    knob.onValueChange=[this](){
        double v=knob.getValue();
        int now=(int)juce::Time::getMillisecondCounter();
        float dt=std::max(1.f,(float)(now-lastMs));
        vel+=(std::min(1.f,fabs((float)(v-lastVal))/dt*6000.f)-vel)*.5f;
        lastVal=(float)v; lastMs=now;
        valLbl.setText((v>=0?"+":"")+juce::String(v,1)+" dB",juce::dontSendNotification);
        valLbl.setColour(juce::Label::textColourId,vel>.05f?NP::accentH:NP::accent);
        repaint();
    };
    startTimerHz(30);
    knob.onValueChange();
}

void VeloKnob::timerCallback()
{
    if(vel>.005f){vel*=.85f;repaint();}
    else if(vel>0.f){vel=0.f;repaint();}
}

void VeloKnob::paint(juce::Graphics& g)
{
    if(vel<.005f) return;
    auto kb=knob.getBounds().toFloat();
    float cx=kb.getCentreX(),cy=kb.getCentreY();
    float R=juce::jmin(kb.getWidth(),kb.getHeight())*.5f-3.f;
    float sA=juce::MathConstants<float>::pi*.75f;
    float eA=juce::MathConstants<float>::pi*2.25f;
    float norm=(float)((knob.getValue()-knob.getMinimum())/(knob.getMaximum()-knob.getMinimum()));
    float angle=sA+norm*(eA-sA);
    g.setColour(NP::accent.withAlpha(vel*.22f));
    g.fillEllipse(cx-R-4,cy-R-4,(R+4)*2,(R+4)*2);
    juce::Path arc; arc.addCentredArc(cx,cy,R,R,0,sA,angle,true);
    g.setColour(NP::accent.withAlpha(.2f+vel*.28f));
    g.strokePath(arc,juce::PathStrokeType(2.5f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
}

void VeloKnob::resized()
{
    auto b=getLocalBounds();
    nameLbl.setBounds(b.removeFromBottom(14));
    valLbl.setBounds(b.removeFromBottom(15));
    knob.setBounds(b.reduced(1));
}

//==============================================================================
// FreqCycler
//==============================================================================
FreqCycler::FreqCycler(const juce::StringArray& ls, int start)
    : labels(ls), index(start) {}

void FreqCycler::paint(juce::Graphics& g)
{
    bool fixed=(onChange==nullptr);
    g.setColour(NP::eqBg); g.fillRoundedRectangle(getLocalBounds().toFloat(),3.f);
    g.setColour(fixed?NP::border:NP::border.brighter(.2f));
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(.5f),3.f,.6f);
    g.setFont(juce::Font(juce::FontOptions(8.5f,juce::Font::bold)));
    g.setColour(fixed?NP::text2:NP::blue);
    g.drawText(labels[index],getLocalBounds(),juce::Justification::centred);
}

void FreqCycler::mouseDown(const juce::MouseEvent&)
{
    if(!onChange) return;
    index=(index+1)%labels.size();
    repaint();
    onChange(index);
}

//==============================================================================
// LEDButton — pure custom, no ToggleButton rendering
//==============================================================================
LEDButton::LEDButton(const juce::String& name)
{
    hidden.setVisible(false);
    addChildComponent(hidden);

    label.setText(name,juce::dontSendNotification);
    label.setFont(juce::Font(juce::FontOptions(8.f)));
    label.setColour(juce::Label::textColourId,NP::text2);
    label.setJustificationType(juce::Justification::centred);
    label.setInterceptsMouseClicks(false,false);
    addAndMakeVisible(label);

    hidden.onStateChange=[this](){
        state=hidden.getToggleState();
        repaint();
    };
}

void LEDButton::connectToAPVTS(juce::AudioProcessorValueTreeState& apvts, const juce::String& pid)
{
    attach=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts,pid,hidden);
    state=hidden.getToggleState();
}

void LEDButton::paint(juce::Graphics& g)
{
    // Clickable area = everything except label
    auto b=getLocalBounds().toFloat();
    b.removeFromBottom(18.f);
    b=b.reduced(4.f,2.f);

    if(state){
        g.setColour(NP::accent.withAlpha(.18f));
        g.fillRoundedRectangle(b.expanded(3.f),7.f);
    }
    g.setColour(state?NP::accent:NP::bg1);
    g.fillRoundedRectangle(b,5.f);
    g.setColour(state?NP::accentH.withAlpha(.35f):NP::border);
    g.drawRoundedRectangle(b,5.f,.7f);
}

void LEDButton::resized()
{
    label.setBounds(getLocalBounds().removeFromBottom(18));
    hidden.setBounds(0,0,1,1);
}

void LEDButton::mouseDown(const juce::MouseEvent&)
{
    hidden.setToggleState(!hidden.getToggleState(),juce::sendNotification);
}

//==============================================================================
// Main Editor
//==============================================================================
Neve1073EQAudioProcessorEditor::Neve1073EQAudioProcessorEditor(Neve1073EQAudioProcessor& p)
    : AudioProcessorEditor(&p), proc(p),
      eqDisplay(p,spectrumAnalyser), vuMeter(p),
      gainKnob ("Input Gain", p.apvts, ParamID::inputGain,  laf),
      phaseBtn ("Phase"),
      eqInBtn  ("EQ In"),
      hpfCycler({"Off","50 Hz","80 Hz","160 Hz","300 Hz"},0),
      lfCycler ({"35 Hz","60 Hz","110 Hz","220 Hz"},3),
      mfCycler ({"360 Hz","700 Hz","1.6 kHz","3.2 kHz","4.8 kHz","7.2 kHz"},1),
      hpfKnob  ("HPF",        p.apvts, ParamID::hpfIndex,   laf),
      lfGain   ("Low Shelf",  p.apvts, ParamID::lfGain,     laf),
      mfGain   ("Mid Gain",   p.apvts, ParamID::mfGain,     laf),
      hfGain   ("Hi Shelf",   p.apvts, ParamID::hfGain,     laf),
      outGain  ("Output",     p.apvts, ParamID::outputGain, laf)
{
    setLookAndFeel(&laf);

    phaseBtn.connectToAPVTS(p.apvts, ParamID::phaseInvert);
    eqInBtn.connectToAPVTS (p.apvts, ParamID::eqEnabled);

    // HPF cycler
    hpfBox.addItemList({"Off","50 Hz","80 Hz","160 Hz","300 Hz"},1);
    hpfBox.setSelectedItemIndex(0);
    hpfA=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.apvts,ParamID::hpfIndex,hpfBox);
    hpfCycler.onChange=[this](int i){
        hpfBox.setSelectedItemIndex(i);  // 0=Off maps to APVTS index 0 = Off
        hpfKnob.setAlpha(i>0?1.f:.35f);
    };

    // LF cycler
    lfBox.addItemList({"Off","35 Hz","60 Hz","110 Hz","220 Hz"},1);
    lfBox.setSelectedItemIndex(4);
    lfA=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.apvts,ParamID::lfIndex,lfBox);
    lfCycler.onChange=[this](int i){ lfBox.setSelectedItemIndex(i+1); };

    // MF cycler
    mfBox.addItemList({"Off","360 Hz","700 Hz","1.6 kHz","3.2 kHz","4.8 kHz","7.2 kHz"},1);
    mfBox.setSelectedItemIndex(2);
    mfA=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.apvts,ParamID::mfIndex,mfBox);
    mfCycler.onChange=[this](int i){ mfBox.setSelectedItemIndex(i+1); };

    // Sync cyclers to APVTS on startup
    hpfCycler.onChange(hpfCycler.index);
    lfCycler.onChange(lfCycler.index);
    mfCycler.onChange(mfCycler.index);

    addAndMakeVisible(eqDisplay);
    addAndMakeVisible(vuMeter);
    addAndMakeVisible(gainKnob);
    addAndMakeVisible(phaseBtn);
    addAndMakeVisible(eqInBtn);
    addAndMakeVisible(hpfCycler);
    hpfKnob.setVisible(false);  // HPF controlled by cycler only, no gain knob needed
    addAndMakeVisible(lfCycler);
    addAndMakeVisible(lfGain);
    addAndMakeVisible(mfCycler);
    addAndMakeVisible(mfGain);
    addAndMakeVisible(hfGain);
    addAndMakeVisible(outGain);

    setSize(kW, kH);
    setResizable(false,false);
}

Neve1073EQAudioProcessorEditor::~Neve1073EQAudioProcessorEditor()
{
    setLookAndFeel(nullptr);
}

void Neve1073EQAudioProcessorEditor::applyScale(float s)
{
    uiScale=s;
    setTransform(juce::AffineTransform());  // reset transform
    setSize((int)(kW*s),(int)(kH*s));
    resized();
}

void Neve1073EQAudioProcessorEditor::showScaleMenu()
{
    juce::PopupMenu m;
    m.setLookAndFeel(&laf);
    m.addItem(1,"75%",  true, uiScale==.75f);
    m.addItem(2,"100%", true, uiScale==1.0f);
    m.addItem(3,"150%", true, uiScale==1.5f);
    m.addItem(4,"200%", true, uiScale==2.0f);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this),
        [this](int r){ const float s[]={0,0.75f,1.f,1.5f,2.f}; if(r>0&&r<5) applyScale(s[r]); });
}

void Neve1073EQAudioProcessorEditor::mouseDown(const juce::MouseEvent& e)
{
    float s=uiScale;
    auto pos=e.getPosition();
    if(juce::Rectangle<int>((int)((kW-32)*s),0,(int)(32*s),(int)(30*s)).contains(pos))
        showScaleMenu();
}

void Neve1073EQAudioProcessorEditor::paint(juce::Graphics& g)
{
    const float s=uiScale;
    const int W=getWidth(), H=getHeight();
    g.setColour(NP::bg1); g.fillRect(0,0,W,H);
    g.setColour(NP::bg2); g.fillRect(0,0,(int)(138*s),H);
    g.setColour(NP::border); g.fillRect((int)(138*s),0,1,H);
    g.setColour(NP::bg0); g.fillRect(0,0,W,(int)(30*s));
    g.setColour(NP::border.withAlpha(.7f)); g.fillRect(0,(int)(30*s),W,1);

    g.setFont(juce::Font(juce::FontOptions("Helvetica Neue",11.f,juce::Font::bold)));
    g.setColour(NP::text1); g.drawText("NEVE 1073",148,0,95,30,juce::Justification::centredLeft);
    g.setFont(juce::Font(juce::FontOptions(10.f)));
    g.setColour(NP::text2); g.drawText("MODERN CLASSIC SERIES",243,0,210,30,juce::Justification::centredLeft);

    // Logo triangle (clickable)
    { float lx=W-26.f*s,ly=8.f*s; juce::Path logo;
      logo.startNewSubPath(lx,ly+13*s); logo.lineTo(lx+6*s,ly); logo.lineTo(lx+12*s,ly+13*s);
      g.setColour(NP::accent);
      g.strokePath(logo,juce::PathStrokeType(1.8f*s,juce::PathStrokeType::curved,juce::PathStrokeType::rounded)); }

    g.setFont(juce::Font(juce::FontOptions(7.f*s))); g.setColour(NP::text2);
    g.drawText("EQ", (int)(490*s),(int)(31*s),(int)(130*s),(int)(12*s),juce::Justification::centred);
    g.drawText("OUT",(int)(622*s),(int)(31*s),(int)(56*s),(int)(12*s),juce::Justification::centred);

    g.setColour(NP::border.withAlpha(.4f)); g.fillRect((int)(139*s),(int)(220*s),W-(int)(139*s),1);
    const int sw2=(kW-139)/5;
    int dx=139+sw2;
    for(int i=0;i<4;i++,dx+=sw2)
    { g.setColour(NP::border.withAlpha(.3f)); g.fillRect((int)(dx*s),(int)(224*s),1,H-(int)(228*s)); }

    g.setColour(NP::bg0); g.fillRect(0,H-(int)(16*s),W,(int)(16*s));
    g.setColour(NP::border.withAlpha(.3f)); g.fillRect(0,H-(int)(16*s),W,1);
    g.setFont(juce::Font(juce::FontOptions(7.f*s))); g.setColour(NP::text2.withAlpha(.4f));
    g.drawText("© Sorin Audio  —  Neve 1073 EQ Emulation  —  v1.0",(int)(8*s),H-(int)(14*s),(int)(300*s),(int)(12*s),juce::Justification::centredLeft);
}

void Neve1073EQAudioProcessorEditor::resized()
{
    const float s=uiScale;
    auto sc=[&](int x,int y,int w,int h){return juce::Rectangle<int>{(int)(x*s),(int)(y*s),(int)(w*s),(int)(h*s)};};

    gainKnob.setBounds(sc(10,38,118,118));
    phaseBtn.setBounds(sc(10,165,56,46));
    eqInBtn.setBounds (sc(74,165,56,46));

    eqDisplay.setBounds(sc(139,32,519,186));
    vuMeter.setBounds  (sc(660,32,18,186));

    const int cy=224, ch=kH-cy-18;
    const int sw=(kW-139)/5;
    int cx=140;

    hpfCycler.setBounds(sc(cx+3,cy+3,sw-8,15)); cx+=sw;
    lfCycler.setBounds (sc(cx+3,cy+3,sw-8,15)); lfGain.setBounds (sc(cx,cy+20,sw,ch-20)); cx+=sw;
    mfCycler.setBounds (sc(cx+3,cy+3,sw-8,15)); mfGain.setBounds (sc(cx,cy+20,sw,ch-20)); cx+=sw;
    hfGain.setBounds(sc(cx,cy,sw,ch)); cx+=sw;
    outGain.setBounds(sc(cx,cy,kW-cx-2,ch));
}
