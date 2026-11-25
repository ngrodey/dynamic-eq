// _unslop_dbg_sampler.cpp — THROWAWAY diagnostic (scratch card t_fd347276):
// replicates the u4 gammaGuard render + the DO-6 panelImage and dumps the
// sampled pixels so we can see what the unslop pass actually painted.
#include "Plugin/EQDisplay.h"
#include "Plugin/BandControls.h"

#include <cstdio>
#include <memory>

static constexpr int PW = 660, PH = 204;

static void setRaw (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, double v) {
    auto* p = apvts.getParameter (id);
    p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (float (v)));
}

int main() {
    juce::ScopedJuceInitialiser_GUI gui;
    auto proc = std::make_unique<EquinoxProcessor>();
    proc->setRateAndBufferSizeDetails (48000.0, 512);
    proc->prepareToPlay (48000.0, 512);
    auto& apvts = proc->getAPVTS();

    // DO-6 setup: 4 enabled bands, anchors 1k/4k/8k/12k, band0 at 30 Hz then 15k.
    const double anchorFreq[4] = { 1000.0, 4000.0, 8000.0, 12000.0 };
    for (int b = 1; b < 4; ++b) { setRaw (apvts, "en" + juce::String (b), 1.0);
                                  setRaw (apvts, "freq" + juce::String (b), anchorFreq[b - 1]); }
    setRaw (apvts, "en0", 1.0);
    setRaw (apvts, "freq0", 30.0);
    setRaw (apvts, "type0", 0.0);

    BandControls controls (*proc);
    controls.setBounds (0, 0, PW, PH);
    controls.showBand (0);
    controls.setVisible (true);

    auto panelImage = [] (BandControls& c) {
        juce::Image img (juce::Image::ARGB, c.getWidth(), c.getHeight(), true);
        { juce::Graphics g (img);
          g.fillAll (juce::Colour (0xff12161cu));
          c.paint (g);
          for (int ci = 0; ci < c.getNumChildComponents(); ++ci) {
              juce::Component* ch = c.getChildComponent (ci);
              if (ch == nullptr || ! ch->isVisible()) continue;
              g.saveState(); g.reduceClipRegion (ch->getBoundsInParent());
              g.setOrigin (ch->getX(), ch->getY());
              ch->paint (g); g.restoreState();
          } }
        return img;
    };

    juce::Image low = panelImage (controls);
    const juce::Colour accLow = controls.accentColour();
    setRaw (apvts, "freq0", 15000.0);
    juce::Image high = panelImage (controls);
    const juce::Colour accHigh = controls.accentColour();

    std::printf ("accentLow=%08x accentHigh=%08x\n", accLow.getARGB(), accHigh.getARGB());
    const juce::Point<int> sites[] = { {6,150}, {7,150}, {8,150}, {9,150}, {10,150},
                                       {400,12}, {400,63}, {30,150}, {30,156}, {320,56} };
    for (auto pt : sites)
        std::printf ("site (%3d,%3d) low=%08x high=%08x\n", pt.x, pt.y,
                     low.getPixelAt (pt.x, pt.y).getARGB(), high.getPixelAt (pt.x, pt.y).getARGB());

    // u4-style gammaGuard scene (bg 0xff0b0e12) with u4 corpus state:
    // all dials at norm 0.5, 31 timer drains, per-state replica of the full
    // 30-row corpus loop; dump any pixel deviating from 0xff171c23.
    struct St { const char* tag; int type; bool dyn; double slope; };
    const St sts[] = {
        { "bell_static",           0,  false, -1.0 },
        { "bell_dynamic",          0,  true,  -1.0 },
        { "lowcut_static",         4,  false, -1.0 },
        { "lowcut_dynamic",        4,  true,  -1.0 },
        { "lowcut_static_6oct",    4,  false, 6.0 },
        { "lowcut_dynamic_6oct",   4,  true,  6.0 },
        { "spectral_bell_static",  10, false, -1.0 },
        { "spectral_bell_dynamic", 10, true,  -1.0 },
        { "notch_static",          1,  false, -1.0 },
        { "notch_dynamic",         1,  true,  -1.0 },
        { "lowshelf_static",       2,  false, 48.0 },
        { "lowshelf_static_6oct",  2,  false, 6.0 },
        { "lowshelf_dynamic",      2,  true,  48.0 },
        { "lowshelf_dynamic_6oct", 2,  true,  6.0 },
        { "highshelf_static",      3,  false, 48.0 },
        { "highshelf_dynamic",     3,  true,  48.0 },
        { "highshelf_static_6oct", 3,  false, 6.0 },
        { "highshelf_dynamic_6oct",3,  true,  6.0 },
        { "highcut_static",        5,  false, 48.0 },
        { "highcut_dynamic",       5,  true,  48.0 },
        { "highcut_static_6oct",   5,  false, 6.0 },
        { "highcut_dynamic_6oct",  5,  true,  6.0 },
        { "tiltshelf_static",      7,  false, 48.0 },
        { "tiltshelf_dynamic",     7,  true,  48.0 },
        { "flattilt_static",       8,  false, -1.0 },
        { "flattilt_dynamic",      8,  true,  -1.0 },
        { "bandpass_static",       6,  false, -1.0 },
        { "bandpass_dynamic",      6,  true,  -1.0 },
        { "allpass_static",        9,  false, -1.0 },
        { "allpass_dynamic",       9,  true,  -1.0 },
    };
    auto setRawV = [] (juce::AudioProcessorValueTreeState& a, const juce::String& id, double v) {
        auto* p = a.getParameter (id);
        p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (float (v)));
    };
    for (auto st : sts) {
        for (const char* id : { "freq", "gain", "q", "slope", "thr", "range", "atk", "rel", "pmix", "asym", "grange" }) {
            juce::String pid = juce::String (id) + "0";
            if (auto* p = apvts.getParameter (pid)) p->setValueNotifyingHost (0.5f);
        }
        setRawV (apvts, "type0", st.type);
        setRawV (apvts, "dyn0", st.dyn ? 1.0 : 0.0);
        if (st.slope >= 0.0) setRawV (apvts, "slope0", st.slope);
        controls.showBand (0);
        controls.updateGroupStates();
        for (int i = 0; i < 31; ++i) controls.timerCallback();
        juce::Image img (juce::Image::ARGB, PW, PH, true);
        { juce::Graphics g (img);
          g.fillAll (juce::Colour (0xff0b0e12u));
          controls.paint (g);
          for (int ci = 0; ci < controls.getNumChildComponents(); ++ci) {
              juce::Component* ch = controls.getChildComponent (ci);
              if (ch == nullptr || ! ch->isVisible()) continue;
              g.saveState(); g.reduceClipRegion (ch->getBoundsInParent());
              g.setOrigin (ch->getX(), ch->getY());
              ch->paint (g); g.restoreState();
          }
          controls.paintOverChildren (g); }
        for (auto pt : { juce::Point<int>(30,156), juce::Point<int>(320,56) }) {
            const juce::uint32 argb = img.getPixelAt (pt.x, pt.y).getARGB();
            if (argb != 0xff171c23u)
                std::printf ("GUARDFAIL [%s] (%3d,%3d) = %08x\n", st.tag, pt.x, pt.y, argb);
        }
    }
    std::printf ("corpus scan done\n");
    return 0;
}
