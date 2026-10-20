#pragma once
// Equinox Dynamic EQ — VST3 processor (JUCE AudioProcessor).
// Thin wrapper: owns the pure-C++ BandBank + an AudioProcessorValueTreeState
// for sample-accurate automation, and drains parameter changes at block start.

#include "DSP/BandBank.h"
#include "DSP/Analyzer.h"
#include "JuceHeader.h"

class EquinoxProcessor : public juce::AudioProcessor
{
public:
    EquinoxProcessor();
    ~EquinoxProcessor() override;

    // --- juce::AudioProcessor ---
    void prepareToPlay(double sampleRate, int maxBlockSize) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    // JUCE 9 flattens all buses into one processBlock buffer: main channels
    // first, then the side-chain bus channels (getBusBuffer locates them).
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Equinox Dynamic EQ"; }
    bool acceptsMidi() const override { return true; }   // MIDI note-ons drive track=2 bands
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    // Programs (abstract in JUCE 9)
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}
    double getTailLengthSeconds() const override { return 0.0; }

    // --- state ---
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // --- parameters (exposed to the editor + host automation) ---
    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Per-band parameter id helpers: "freq0", "gain0", ... "dyn0" etc.
    static juce::String bandParamId(int band, const char* name);

    // Every parameter id in createParameterLayout(), in layout order.
    static const std::vector<juce::String>& allParamIds();

    // Called by the editor when the user adds/removes a band.
    void setBandEnabled(int band, bool enabled);

    // UI-visible state
    eqx::BandBank& getBank() { return bank_; }
    const eqx::BandBank& getBank() const { return bank_; }
    double getSampleRateHz() const { return sampleRateHz; }
    const eqx::Analyzer& getAnalyzer() const { return analyzer_; }

    // Latest band engagement levels (0..1) for the UI, from the last block.
    const float* getEngagementLevels() const { return engagementUi; }

    // Tracked pitch (Hz, 0 = unvoiced) per band for the UI.
    float* getTrackedPitchUi() { return trackedUi; }

    // Latency reporting is DYNAMIC (P-2 / decision D-b): processBlock() calls
    // juce::AudioProcessor::setLatencySamples() with the spectral engine's
    // 768-sample delay while its path is active and 0 while BandBank bypasses
    // it. The host/wrapper reads the base (non-virtual) getLatencySamples();
    // do NOT shadow it here with a static value — such a shadow was half of
    // the P-2 bug. For the engine's nominal delay regardless of activity use
    // getBank().getSpectral().latencySamples().

private:
    void drainParams();
    // Shared processing path (main + optional side-chain pointers).
    void processMain(double* L, double* R, int numSamples, int numChans,
                     juce::MidiBuffer& midi,
                     const double* scLp, const double* scRp);
    eqx::BandBank bank_;
    eqx::Analyzer analyzer_;
    juce::AudioProcessorValueTreeState apvts;

    // Scratch stereo buffers (double precision internal path)
    std::vector<double> bufL_, bufR_;
    std::vector<double> scL_, scR_;      // side-chain copy
    float engagementUi[eqx::kMaxBands] = {};
    float trackedUi[eqx::kMaxBands] = {};
    double sampleRateHz = 48000.0;
    // P-2 (decision D-b): last latency value reported to the host, so the
    // activity-aware recompute in processBlock() only re-reports on change.
    int lastReportedLatency = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EquinoxProcessor)
};
