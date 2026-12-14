#include "EquinoxProcessor.h"
#include "Editor.h"

using namespace juce;

// Parameter ids: per-band "freq{i}", "gain{i}", "q{i}", "type{i}", "mode{i}",
// "slope{i}", "dyn{i}", "thr{i}", "range{i}", "atk{i}", "rel{i}", "pmix{i}",
// "en{i}", "track{i}", "gate{i}", "asym{i}", "grange{i}", "sc{i}"
//  + globals "outGain", "autoGain", "phaseInvert".

juce::String EquinoxProcessor::bandParamId(int band, const char* name) {
    return juce::String(name) + juce::String(band);
}

const std::vector<juce::String>& EquinoxProcessor::allParamIds() {
    static const std::vector<juce::String> ids = [] {
        std::vector<juce::String> v;
        for (int i = 0; i < eqx::kMaxBands; ++i)
            for (const char* n : { "freq", "gain", "q", "slope", "thr", "range",
                                   "atk", "rel", "pmix", "type", "mode", "dyn", "en",
                                   "track", "gate", "asym", "grange", "sc", "bellshape" })
                v.push_back(bandParamId(i, n));
        for (const char* n : { "outGain", "autoGain", "phaseInvert", "lowLatency" })
            v.push_back(juce::String(n));
        return v;
    }();
    return ids;
}

juce::AudioProcessorValueTreeState::ParameterLayout EquinoxProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<RangedAudioParameter>> params;

    for (int i = 0; i < eqx::kMaxBands; ++i) {
        params.push_back(std::make_unique<AudioParameterFloat>(
            bandParamId(i, "freq"),  "Frequency",
            NormalisableRange<float>(20.0f, 24000.0f, 0.0f, 0.3f), 1000.0f));
        params.push_back(std::make_unique<AudioParameterFloat>(
            bandParamId(i, "gain"),  "Gain",
            NormalisableRange<float>(-36.0f, 36.0f), 0.0f));
        params.push_back(std::make_unique<AudioParameterFloat>(
            bandParamId(i, "q"),     "Q",
            NormalisableRange<float>(0.05f, 36.0f, 0.0f, 0.4f), 1.0f));
        params.push_back(std::make_unique<AudioParameterFloat>(
            bandParamId(i, "slope"), "Slope",
            NormalisableRange<float>(6.0f, 96.0f), 12.0f));
        params.push_back(std::make_unique<AudioParameterFloat>(
            bandParamId(i, "thr"),   "Threshold",
            NormalisableRange<float>(-80.0f, 0.0f), -30.0f));
        // B1b fix (t_3c4111c8; B1a verdict 'both'; docs/b1-dpeq-range-diagnosis.md
        // §(c) bullet 2): raise the default so threshold+range covers the detector
        // level of program material at default settings. B1a S2: a full-scale band
        // sat at lvl -1 dB above the old thr+range=-6 column top -> level tick
        // never drawn at any zoom; S3: bass detector levels -17..-11 dB near the
        // window edge. New default covers -30..+18 dB (the max of the range param).
        // No suite consumes this APVTS default (all tests set range0 explicitly).
        params.push_back(std::make_unique<AudioParameterFloat>(
            bandParamId(i, "range"), "Range",
            NormalisableRange<float>(0.0f, 48.0f), 48.0f));
        params.push_back(std::make_unique<AudioParameterFloat>(
            bandParamId(i, "atk"),   "Attack",
            NormalisableRange<float>(0.1f, 500.0f, 0.0f, 0.3f), 10.0f));
        params.push_back(std::make_unique<AudioParameterFloat>(
            bandParamId(i, "rel"),   "Release",
            NormalisableRange<float>(1.0f, 2000.0f, 0.0f, 0.3f), 100.0f));
        params.push_back(std::make_unique<AudioParameterFloat>(
            bandParamId(i, "pmix"),  "Peak/RMS",
            NormalisableRange<float>(0.0f, 1.0f), 0.5f));
        // Choice params for type/mode; bool params for dynamic/enabled.
        params.push_back(std::make_unique<AudioParameterChoice>(
            bandParamId(i, "type"),  "Type",
            juce::StringArray{ "Bell", "Notch", "LowShelf", "HighShelf", "LowCut",
                               "HighCut", "BandPass", "TiltShelf", "FlatTilt", "AllPass",
                               "SpectralBell" }, 0));
        // Bell shape: Asymmetric selects the spectral morphing bell (SurferEQ-
        // style) when Type == Bell — kept out of the Type list so existing
        // preset indices stay valid.
        params.push_back(std::make_unique<AudioParameterChoice>(
            bandParamId(i, "bellshape"), "Bell Shape",
            juce::StringArray{ "Symmetric", "Asymmetric" }, 0));
        params.push_back(std::make_unique<AudioParameterChoice>(
            bandParamId(i, "mode"),  "Mode",
            juce::StringArray{ "Stereo", "Mid", "Side", "Left", "Right" }, 0));
        params.push_back(std::make_unique<AudioParameterBool>(
            bandParamId(i, "dyn"),   "Dynamic", false));
        params.push_back(std::make_unique<AudioParameterBool>(
            bandParamId(i, "en"),    "Enabled", false));
        // Pitch tracking (AsymBell): 0 off / 1 auto / 2 MIDI.
        params.push_back(std::make_unique<AudioParameterChoice>(
            bandParamId(i, "track"), "Pitch Track",
            juce::StringArray{ "Off", "Auto", "MIDI" }, 0));
        // Spectral gate: 0 off / 1 normal (on f0) / 2 reversed (away from f0).
        params.push_back(std::make_unique<AudioParameterChoice>(
            bandParamId(i, "gate"),  "Spectral Gate",
            juce::StringArray{ "Off", "Normal", "Reversed" }, 0));
        params.push_back(std::make_unique<AudioParameterFloat>(
            bandParamId(i, "asym"),  "Asymmetry",
            NormalisableRange<float>(0.25f, 4.0f, 0.0f, 0.4f), 1.0f));
        params.push_back(std::make_unique<AudioParameterFloat>(
            bandParamId(i, "grange"), "Gate Range",
            NormalisableRange<float>(0.5f, 48.0f), 12.0f));
        params.push_back(std::make_unique<AudioParameterChoice>(
            bandParamId(i, "sc"),    "Track Source",
            juce::StringArray{ "Main Input", "Side Chain" }, 0));
    }

    // outGain carries its own text formatter: SliderParameterAttachment
    // installs textFromValueFunction = param.getText(n, 0), which shadows any
    // Slider-level setNumDecimalPlacesToDisplay/setTextValueSuffix. The
    // Attributes stringFromValue callback receives the RAW dB value (see
    // AudioParameterFloat::getText -> stringFromValueFunction (convertFrom0to1(v), len)),
    // so the value box reads "0.00 dB" everywhere — editor slider, generic
    // editor, automation labels.
    params.push_back(std::make_unique<AudioParameterFloat>(
        "outGain", "Output Gain",
        NormalisableRange<float>(-36.0f, 36.0f),
        0.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction(
            [](float v, int) { return String(v, 2) + " dB"; })
            .withValueFromStringFunction(
                [](const String& t) {           // suffix-tolerant plain-number parse
                    double intPart = 0.0, frac = 0.0, scale = 0.1;
                    bool negative = false, seenDot = false;
                    for (auto c : t.trim()) {
                        if (c == '-' && intPart == 0.0 && !seenDot) negative = true;
                        else if (c >= '0' && c <= '9') { if (seenDot) { frac += (c - '0') * scale; scale *= 0.1; } else intPart = intPart * 10.0 + (c - '0'); }
                        else if (c == '.' && !seenDot) seenDot = true;
                    }
                    float num = (float) (intPart + frac);
                    return negative ? -num : num; })));
    params.push_back(std::make_unique<AudioParameterBool>(
        "autoGain", "Auto Gain", false));
    params.push_back(std::make_unique<AudioParameterBool>(
        "phaseInvert", "Phase Invert", false));
    params.push_back(std::make_unique<AudioParameterBool>(
        "lowLatency", "Low Latency", false));

    return { params.begin(), params.end() };
}

EquinoxProcessor::EquinoxProcessor()
  : AudioProcessor(BusesProperties()
                       .withInput ("Input",  juce::AudioChannelSet::stereo(), true)
                       .withInput ("Side Chain", juce::AudioChannelSet::stereo(), false)
                       .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
    apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    bank_.init(48000.0);
}

EquinoxProcessor::~EquinoxProcessor() = default;

void EquinoxProcessor::prepareToPlay(double sampleRate, int maxBlockSize) {
    sampleRateHz = sampleRate;
    bank_.setSampleRate(sampleRate);
    analyzer_.init(sampleRate);
    bufL_.resize(size_t(maxBlockSize));
    bufR_.resize(size_t(maxBlockSize));
    scL_.resize(size_t(maxBlockSize));
    scR_.resize(size_t(maxBlockSize));
    bank_.prepareScratch(maxBlockSize);
    // P-2 (decision D-b): the spectral engine's 768-sample OLA group delay is
    // only incurred while the engine actually processes the bus — BandBank::
    // processStereo bypasses it entirely when anyActive() is false. Seed the
    // report from current activity instead of statically, and let
    // processBlock() re-evaluate after every drainParams().
    lastReportedLatency = bank_.getSpectral().anyActive()
                        ? bank_.getSpectral().latencySamples() : 0;
    setLatencySamples(lastReportedLatency);
}

void EquinoxProcessor::releaseResources() {}

bool EquinoxProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    // mono & stereo in/out; main input must match main output.
    // Optional side-chain input bus (index 1) may be mono or stereo.
    const auto mainIn  = layouts.getMainInputChannelSet();
    const auto mainOut = layouts.getMainOutputChannelSet();
    if (mainIn != mainOut) return false;
    if (!(mainOut == AudioChannelSet::mono()
       || mainOut == AudioChannelSet::stereo())) return false;
    if (layouts.inputBuses.size() > 1) {
        const auto sc = layouts.inputBuses[1];
        if (!sc.isDisabled() && sc != AudioChannelSet::mono()
                               && sc != AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void EquinoxProcessor::drainParams() {
    for (int i = 0; i < eqx::kMaxBands; ++i) {
        auto* enP = dynamic_cast<AudioParameterBool*>(apvts.getParameter(bandParamId(i, "en")));
        if (!enP || !enP->get()) {
            // P-1 fix: route through BandBank::disableBand so the spectral
            // engine's band config is updated (cfg.enabled=false). The old
            // direct bands[i].params.enabled = false never reached
            // SpectralEngine::setBandConfig, leaving AsymBell bands applied
            // and the bus stuck on the 768-sample spectral path.
            bank_.disableBand(i);
            continue;
        }
        eqx::BandParams bp = bank_.bands[i].params;
        bp.enabled     = true;
        int typeIdx    = dynamic_cast<AudioParameterChoice*>(apvts.getParameter(bandParamId(i, "type")))->getIndex();
        const int bellShape = dynamic_cast<AudioParameterChoice*>(apvts.getParameter(bandParamId(i, "bellshape")))->getIndex();
        // Bell + Asymmetric shape -> spectral morphing bell (AsymBell).
        bp.type        = static_cast<eqx::BandType>(
            (typeIdx == int(eqx::BandType::Bell) && bellShape == 1)
                ? int(eqx::BandType::AsymBell) : typeIdx);
        bp.mode        = static_cast<eqx::BandMode>(
            dynamic_cast<AudioParameterChoice*>(apvts.getParameter(bandParamId(i, "mode")))->getIndex());
        bp.freq        = apvts.getRawParameterValue(bandParamId(i, "freq"))->load();
        bp.gainDb      = apvts.getRawParameterValue(bandParamId(i, "gain"))->load();
        bp.q           = apvts.getRawParameterValue(bandParamId(i, "q"))->load();
        bp.slopeDbOct  = apvts.getRawParameterValue(bandParamId(i, "slope"))->load();
        bp.dynamic     = dynamic_cast<AudioParameterBool*>(apvts.getParameter(bandParamId(i, "dyn")))->get();
        bp.thresholdDb = apvts.getRawParameterValue(bandParamId(i, "thr"))->load();
        bp.rangeDb     = apvts.getRawParameterValue(bandParamId(i, "range"))->load();
        bp.attackMs    = apvts.getRawParameterValue(bandParamId(i, "atk"))->load();
        bp.releaseMs   = apvts.getRawParameterValue(bandParamId(i, "rel"))->load();
        bp.peakRmsMix  = apvts.getRawParameterValue(bandParamId(i, "pmix"))->load();
        bp.track       = dynamic_cast<AudioParameterChoice*>(apvts.getParameter(bandParamId(i, "track")))->getIndex();
        bp.gate        = dynamic_cast<AudioParameterChoice*>(apvts.getParameter(bandParamId(i, "gate")))->getIndex();
        bp.asym        = apvts.getRawParameterValue(bandParamId(i, "asym"))->load();
        bp.gateRangeSemis = apvts.getRawParameterValue(bandParamId(i, "grange"))->load();
        bp.sc          = dynamic_cast<AudioParameterChoice*>(apvts.getParameter(bandParamId(i, "sc")))->getIndex();
        bank_.setBandParams(i, bp);
    }
    bank_.outputGainDb = apvts.getRawParameterValue("outGain")->load();
    bank_.autoGain     = dynamic_cast<AudioParameterBool*>(apvts.getParameter("autoGain"))->get();
    bank_.phaseInvert  = dynamic_cast<AudioParameterBool*>(apvts.getParameter("phaseInvert"))->get();
    bank_.setLowLatency(apvts.getRawParameterValue("lowLatency")->load() > 0.5f);
    bank_.updateAutoGain();
}

void EquinoxProcessor::processBlock(AudioBuffer<float>& buffer, MidiBuffer& midi) {
    // 1. Drain host automation / UI changes into the DSP bank at block start.
    drainParams();

    // 1b. P-2 (decision D-b): reported latency must follow spectral-path
    // activity — BandBank::processStereo takes the zero-latency biquad path
    // whenever anyActive() is false. Recompute after drainParams() and report
    // only on change (no per-block host spam). In JUCE 9, setLatencySamples()
    // IS the latency-change report: it updates the base-class value the host
    // reads via getLatencySamples() and fires
    // updateHostDisplay(ChangeDetails().withLatencyChanged(true)) — JUCE 9 has
    // no separate reportLatencyChange() method.
    const int wantLatency = bank_.getSpectral().anyActive()
                          ? bank_.getSpectral().latencySamples() : 0;
    if (wantLatency != lastReportedLatency) {
        setLatencySamples(wantLatency);
        lastReportedLatency = wantLatency;
    }

    const int numSamples = buffer.getNumSamples();

    // 2. Main bus channels (JUCE 9 flattens all buses into this one buffer;
    //    main is always first). Clamp to the buffer's real channel count —
    //    hosts/tests may hand us fewer channels than the layout declares.
    AudioBuffer<float> main = getBusBuffer(buffer, true, 0);
    const int numChans = std::min(main.getNumChannels(), buffer.getNumChannels());
    if (numSamples <= 0 || numChans <= 0) return;

    // Guard against hosts that occasionally pass a block larger than
    // prepareToPlay's maxBlockSize (no-op in normal operation).
    if (numSamples > static_cast<int>(bufL_.size())) {
        bufL_.resize(size_t(numSamples));
        bufR_.resize(size_t(numSamples));
        scL_.resize(size_t(numSamples));
        scR_.resize(size_t(numSamples));
        bank_.prepareScratch(numSamples);
    }

    double* L = bufL_.data();
    double* R = bufR_.data();
    if (numChans >= 2) {
        const float* srcL = main.getReadPointer(0);
        const float* srcR = main.getReadPointer(1);
        for (int i = 0; i < numSamples; ++i) { L[i] = srcL[i]; R[i] = srcR[i]; }
    } else {
        const float* srcL = main.getReadPointer(0);
        for (int i = 0; i < numSamples; ++i) { L[i] = srcL[i]; R[i] = srcL[i]; }
    }

    // 3. Side-chain input bus (index 1, when enabled) feeds pitch tracking
    //    for bands with sc=1.
    const double* scLp = nullptr;
    const double* scRp = nullptr;
    if (getChannelCountOfBus(true, 1) > 0) {
        AudioBuffer<float> sc = getBusBuffer(buffer, true, 1);
        if (sc.getNumSamples() >= numSamples) {
            const float* s0 = sc.getReadPointer(0);
            const float* s1 = sc.getNumChannels() >= 2 ? sc.getReadPointer(1) : s0;
            for (int i = 0; i < numSamples; ++i) { scL_[size_t(i)] = s0[i]; scR_[size_t(i)] = s1[i]; }
            scLp = scL_.data();
            scRp = scR_.data();
        }
    }

    processMain(L, R, numSamples, numChans, midi, scLp, scRp);

    // 6. Write back to the main bus channels only.
    if (numChans >= 2) {
        float* dstL = main.getWritePointer(0);
        float* dstR = main.getWritePointer(1);
        for (int i = 0; i < numSamples; ++i) { dstL[i] = float(L[i]); dstR[i] = float(R[i]); }
    } else {
        float* dstL = main.getWritePointer(0);
        for (int i = 0; i < numSamples; ++i) dstL[i] = float(L[i]);
    }
}

// Shared processing core: MIDI tracking, analyzer, band bank, UI snapshot.
void EquinoxProcessor::processMain(double* L, double* R, int numSamples, int /*numChans*/,
                                   MidiBuffer& midi,
                                   const double* scLp, const double* scRp) {
    // MIDI note-ons -> bands in MIDI track mode (no pitch detection needed).
    if (midi.getNumEvents() > 0) {
        for (const auto md : midi) {
            const juce::MidiMessage& m = md.getMessage();
            if (m.isNoteOn()) {
                const double hz = MidiMessage::getMidiNoteInHertz(m.getNoteNumber());
                for (int i = 0; i < eqx::kMaxBands; ++i)
                    if (bank_.bands[i].params.enabled && bank_.bands[i].params.track == 2)
                        bank_.injectMidiPitch(i, hz);
            }
        }
        midi.clear();
    }

    // Analyzer sees the INPUT signal (Pro-Q analyzer shows the incoming
    // spectrum behind the EQ curve). Bands with sc=1 track the side-chain.
    analyzer_.process(L, R, numSamples);
    bank_.processStereo(L, R, numSamples, scLp, scRp);

    // UI snapshot (read on the message thread).
    for (int i = 0; i < eqx::kMaxBands; ++i) {
        engagementUi[i] = float(bank_.bandEngagement(i));
        trackedUi[i]    = float(bank_.trackedPitch(i));
    }
}

juce::AudioProcessorEditor* EquinoxProcessor::createEditor() {
    return new EquinoxEditor(*this);
}

void EquinoxProcessor::setBandEnabled(int band, bool enabled) {
    if (band < 0 || band >= eqx::kMaxBands) return;
    if (auto* p = apvts.getParameter(bandParamId(band, "en")))
        p->setValueNotifyingHost(enabled ? 1.0f : 0.0f);
    // P-1 fix: route through the bank so SpectralEngine::setBandConfig sees
    // the change. Direct mutation of params.enabled here also poisoned the
    // enable direction: a directly-set true made the next drainParams()
    // compute bp == bands[i].params and no-op via the params-equality early
    // return, leaving a re-enabled AsymBell with cfg.enabled stuck false.
    if (enabled) {
        eqx::BandParams bp = bank_.bands[band].params;
        bp.enabled = true;
        bank_.setBandParams(band, bp);
    } else {
        bank_.disableBand(band);
    }
    bank_.updateAutoGain();
}

void EquinoxProcessor::getStateInformation(MemoryBlock& destData) {
    // APVTS does not write host-side setValueNotifyingHost changes back into
    // the ValueTree, so sync the tree from the live parameter values first.
    auto& tree = apvts.state;
    for (const auto& id : allParamIds())
        if (auto* raw = apvts.getRawParameterValue(id))
            tree.setProperty(id, juce::var(raw->load()), nullptr);
    MemoryOutputStream out(destData, false);
    tree.writeToStream(out);
}

void EquinoxProcessor::setStateInformation(const void* data, int sizeInBytes) {
    auto tree = ValueTree::readFromData(data, size_t(sizeInBytes));
    if (tree.isValid()) {
        apvts.replaceState(tree);
        // replaceState does not fire per-property callbacks for pre-existing
        // properties, so push tree values into the raw atomics explicitly.
        for (const auto& id : allParamIds()) {
            const var v = tree.getProperty(id);
            if (v.isDouble() || v.isInt() || v.isBool())
                if (auto* param = apvts.getParameter(id))
                    param->setValueNotifyingHost(param->getNormalisableRange().convertTo0to1(float(double(v))));
        }
    }
}

// VST3 entry point (JUCE wires this via DEFAULT_PROCESSOR_NAME)
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new EquinoxProcessor();
}
