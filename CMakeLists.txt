cmake_minimum_required(VERSION 3.16)
project(equinox-dpeq VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    URL https://github.com/juce-framework/JUCE/archive/refs/tags/9.0.4.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(JUCE)

# ---------------------------------------------------------------------------
# eqx_dsp: pure-C++ DSP core (no JUCE dependency) — shared by plugin + tests
# ---------------------------------------------------------------------------
add_library(eqx_dsp INTERFACE)
target_include_directories(eqx_dsp INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(eqx_dsp INTERFACE cxx_std_17)

# ---------------------------------------------------------------------------
# VST3 plugin target + T-A compile gate (review/02-analysis/gui-verification-strategy.md,
# V1 card t_2783c2af / open UI issue #3): the Standalone target must COMPILE.
# Policy: never launched interactively; no Reaper. T-A is its own gate.
# ---------------------------------------------------------------------------
if(APPLE)
    set(EQX_PLUGIN_FORMATS VST3 AU StandaloneApp)
else()
    set(EQX_PLUGIN_FORMATS VST3 StandaloneApp)
endif()

juce_add_plugin(equinox-dpeq-plugin
    COMPANY_NAME "FreqThings"
    PLUGIN_NAME "Dynamic EQ"
    DEFAULT_PROCESSOR_NAME "EquinoxProcessor"
    DEFAULT_EDITOR_NAME "EquinoxEditor"
    PLUGIN_MANUFACTURER_CODE FrqT
    PLUGIN_CODE DynQ
    FORMATS ${EQX_PLUGIN_FORMATS}
    VST3_CATEGORY "Fx"
    PLUGIN_DESCRIPTION "Dynamic / spectral parametric EQ with mid-side per band"
    PLUGIN_VERSION "0.1.0"
    BUNDLE_ID "com.freqthings.dynamic-eq"
)

target_sources(equinox-dpeq-plugin PRIVATE
    src/Plugin/EquinoxProcessor.h
    src/Plugin/EquinoxProcessor.cpp
    src/Plugin/EQDisplay.h
    src/Plugin/EQDisplay.cpp
    src/Plugin/Editor.h
    src/Plugin/Editor.cpp
    src/Plugin/Dial.h
    src/Plugin/Dial.cpp
    src/Plugin/BandControls.h
    src/Plugin/BandControls.cpp
    src/Plugin/BandTabStrip.h
    src/Plugin/BandTabStrip.cpp
    src/Plugin/UiGeometry.h
    src/Plugin/UiTokens.h
    src/Plugin/JuceHeader.h
)

target_link_libraries(equinox-dpeq-plugin PRIVATE
    eqx_dsp
    juce::juce_audio_processors
    juce::juce_gui_basics
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

# VST3-only release: no VST2 automation compatibility needed
target_compile_definitions(equinox-dpeq-plugin PRIVATE JUCE_VST3_CAN_REPLACE_VST2=0)

# ---------------------------------------------------------------------------
# Console DSP tests (no JUCE — fast build)
# ---------------------------------------------------------------------------
add_executable(eqx-tests tests/FilterTests.cpp)
target_link_libraries(eqx-tests PRIVATE eqx_dsp)

add_executable(eqx-analyzer-tests tests/AnalyzerTests.cpp)
target_link_libraries(eqx-analyzer-tests PRIVATE eqx_dsp)

# ---------------------------------------------------------------------------
# Processor wrapper tests (links the plugin SharedCode static lib)
# ---------------------------------------------------------------------------
add_executable(eqx-processor-tests tests/ProcessorTests.cpp)
target_include_directories(eqx-processor-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(eqx-processor-tests PRIVATE
    equinox-dpeq-plugin
    juce::juce_audio_processors
    juce::juce_gui_basics
    juce::juce_gui_extra
)

# U3 evidence probe (card t_5af51227 -> V1 card t_2783c2af): off-screen
# synthetic-mouse machine-check of the P-5/P-6 EQDisplay fixes. Exit code == failure count.
add_executable(eqx-u3-probe tests/u3_synthetic_probe.cpp)
target_include_directories(eqx-u3-probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(eqx-u3-probe PRIVATE
    equinox-dpeq-plugin
    juce::juce_audio_processors
    juce::juce_gui_basics
    juce::juce_gui_extra
)

# U3b evidence probe (card t_2a68e451, merged R8 + R6): off-screen synthetic-mouse
# machine-check of the R8 affordance geometry (24 px node hit pad, ±12 px threshold
# strip, node->threshold->ring priority) and the R6 automation brackets (exactly one
# beginChangeGesture/endChangeGesture pair per canvas drag / dial drag / wheel tick,
# zero pairs for a stray mouseUp). Exit code == failure count.
add_executable(eqx-u3b-probe tests/u3b_gesture_probe.cpp)
target_include_directories(eqx-u3b-probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(eqx-u3b-probe PRIVATE
    equinox-dpeq-plugin
    juce::juce_audio_processors
    juce::juce_gui_basics
    juce::juce_gui_extra
)

# U2 evidence probe (card t_4edf8461 -> V1 card t_2783c2af): off-screen
# synthetic-mouse machine-check of the P-3 panel layout/drag fixes
# (child-free title strip, shifted grid 176x660 -> 198x660, dragArmed flag).
# Exit code == failure count.
add_executable(eqx-u2-probe tests/u2_panel_drag_probe.cpp)
target_include_directories(eqx-u2-probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(eqx-u2-probe PRIVATE
    equinox-dpeq-plugin
    juce::juce_audio_processors
    juce::juce_gui_basics
    juce::juce_gui_extra
)

# U2b evidence probe (card t_d2176f61 -> V1 card t_2783c2af): off-screen
# machine-check of the R3b true-float detach — DocumentWindow reparenting,
# native title-strip inertness in detached mode, display clamping, and
# dock/float + rect persistence through the value-tree save/load path.
# Exit code == failure count.
add_executable(eqx-u2b-probe tests/u2b_detach_probe.cpp)
target_include_directories(eqx-u2b-probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(eqx-u2b-probe PRIVATE
    equinox-dpeq-plugin
    juce::juce_audio_processors
    juce::juce_gui_basics
    juce::juce_gui_extra
)

add_executable(eqx-spectral-probe tests/SpectralProbe.cpp)
target_link_libraries(eqx-spectral-probe PRIVATE eqx_dsp)

# D1 repro/verification probe (kanban t_30706543): spectral partial-engagement
# engagement->gain linearity, centre-grid comb, swept ripple, GUI-vs-audio.
# Exit code == failure count. Target hunk was left uncommitted by 3cf4fdf
# lane_hygiene while the probe source was tracked — wired here (dvqfix).
add_executable(eqx-d1-probe tests/D1ReproProbe.cpp)
target_link_libraries(eqx-d1-probe PRIVATE eqx_dsp)

# AG-on drag gate probe (kanban t_d43dcf30 / FX-A, evidence DQ1 t_1731c249):
# closes the gate gap DVQ attempt-17 left open — Auto-Gain-ON parameter drags
# were never exercised. Drives BandBank with a live stream + AG ON + per-block
# slider drags and asserts the DQ1 metrics: block-boundary click ratio, per-block
# auto-gain trim step, engagement flip count on impulse material, idle offset.
# Exit code == number of failed checks.
add_executable(eqx-ag-drag-probe tests/ag_drag_probe.cpp)
target_link_libraries(eqx-ag-drag-probe PRIVATE eqx_dsp)

# V1 GUI evidence harness (card t_2783c2af, open UI issue #3 / P-10): tiered
# T-B geometry + T-C synthetic-mouse + T-D paint-contract pixel probes for
# U1/U2/U3, with PASS/FAIL lines and PNG artifacts under review/evidence/.
# Exit code == number of failed checks.
add_executable(eqx-gui-tests tests/gui_evidence_harness.cpp)
target_include_directories(eqx-gui-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(eqx-gui-tests PRIVATE
    equinox-dpeq-plugin
    juce::juce_audio_processors
    juce::juce_gui_basics
    juce::juce_gui_extra
)
# JUCE's Windows Direct2D backend gamma-blends and corrupts off-screen image
# contexts (U1 dialprobe precedent: 3d4450 -> 3d424b). The T-D pixel contract
# needs JUCE's classic software renderer.
target_compile_definitions(eqx-gui-tests PRIVATE JUCE_USE_DIRECT2D=0)

# U4 context-sensitive control-group probe (card t_31b249e7, R4 /
# review/ui-redesign.md §3 item 4): rule matrix + geometry lock + input
# gating + UI-state-only param invariance + off-screen paint-evidence PNGs
# under review/evidence/. Exit code == number of failed checks.
# Same software-renderer requirement as eqx-gui-tests (pixel contracts).
add_executable(eqx-u4-probe tests/u4_context_groups_probe.cpp)
target_include_directories(eqx-u4-probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(eqx-u4-probe PRIVATE
    equinox-dpeq-plugin
    juce::juce_audio_processors
    juce::juce_gui_basics
    juce::juce_gui_extra
)
target_compile_definitions(eqx-u4-probe PRIVATE JUCE_USE_DIRECT2D=0)

# CA8 copy-frozen gate (t_73048665): frozen copy contains em/en dashes. Without
# an explicit /utf-8, MSVC interprets the UTF-8 source bytes through the ANSI
# codepage AND re-encodes literals through it, so every dash in narrow string
# literals becomes 3-char mojibake in BOTH the plugin copy and the probe table
# (they only matched each other by sharing the same mangling). Pin the execution
# charset to UTF-8 on the two targets that carry the frozen copy so the binary
# copy is byte-for-byte identical to 03-grounding.md / 02-copy-matrix.md.
if(MSVC)
    target_compile_options(equinox-dpeq-plugin PRIVATE /utf-8)
    target_compile_options(eqx-u4-probe PRIVATE /utf-8)
endif()

# CANVAS-WRITE PARITY acceptance probe (card t_8af305da, AC-CD1..AC-CD8):
# synthetic-mouse machine-check of the EQDisplay gesture gates (CD-1..CD-9),
# the CD-5 hover/cue surfaces and the CD-8 placement rule. Exit code ==
# failure count. /utf-8 required for byte-exact comparison against the
# shipped frozen copy (same reason as the two targets above).
add_executable(eqx-cd-probe tests/canvas_write_parity_probe.cpp)
target_include_directories(eqx-cd-probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(eqx-cd-probe PRIVATE
    equinox-dpeq-plugin
    juce::juce_audio_processors
    juce::juce_gui_basics
    juce::juce_gui_extra
)
target_compile_definitions(eqx-cd-probe PRIVATE JUCE_USE_DIRECT2D=0)
if(MSVC)
    target_compile_options(eqx-cd-probe PRIVATE /utf-8)
endif()

# Shelf-Q acceptance probe (card t_9f12de9c, Option B): full response sweeps
# of Q-consuming Low/High Shelf in static (e=1.0) + dynamic blend (e=0.5)
# mode, Q=1 preset guard vs the legacy 1-pole cascade, plateau and fcHint
# fixed-pole invariants, tilt/flat Q-inert guard, stability scan. Pure
# header-only DSP (eqx_dsp, no JUCE). Exit code == failed criteria count.
add_executable(eqx-shelf-q-probe tests/shelf_q_probe.cpp)
target_link_libraries(eqx-shelf-q-probe PRIVATE eqx_dsp)

# U5/R5 band-list overview + three-view selection-sync round trip (card
# t_c17993bc). Synthetic-peer editor harness (u2b recipe); pixel contracts need
# the software renderer like eqx-gui-tests. Exit code == number of failed checks.
add_executable(eqx-u5-probe tests/u5_selection_sync_probe.cpp)
target_include_directories(eqx-u5-probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(eqx-u5-probe PRIVATE
    equinox-dpeq-plugin
    juce::juce_audio_processors
    juce::juce_gui_basics
    juce::juce_gui_extra
)
target_compile_definitions(eqx-u5-probe PRIVATE JUCE_USE_DIRECT2D=0)

# FIX-NOTCH-SNAP regression probe (card t_1afaf455, verdict t_77c89dbc):
# inverted-assertion promotion of the throwaway repro — combo selectedId
# stays index-consistent through syncFromParams() (type/mode/shape) and the
# EQDisplay double-click gain gate reads the raw index.
add_executable(eqx-notch-snap-probe tests/notch_snap_probe.cpp)
target_include_directories(eqx-notch-snap-probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(eqx-notch-snap-probe PRIVATE
    equinox-dpeq-plugin
    juce::juce_audio_processors
    juce::juce_gui_basics
    juce::juce_gui_extra
)
target_compile_definitions(eqx-notch-snap-probe PRIVATE JUCE_USE_DIRECT2D=0)
if(MSVC)
    target_compile_options(eqx-notch-snap-probe PRIVATE /utf-8)
endif()

# UX1 display-truth probe (card t_0d5fc29f, AC-TP1..AC-TP8): off-screen evidence
# for the tracking-aware EQDisplay — M1C/M1A/T0/DRAG scenarios via SyntheticPeer +
# detail::MouseInputSourceImpl synthetic drags + direct paint() pixel captures.
# Exit code == failed-check count. Run with review/tracked-pitch-display/figs as argv[1].
add_executable(eqx-display-truth-probe tests/display_truth_probe.cpp)
target_include_directories(eqx-display-truth-probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(eqx-display-truth-probe PRIVATE
    equinox-dpeq-plugin
    juce::juce_audio_processors
    juce::juce_gui_basics
    juce::juce_gui_extra
)
target_compile_definitions(eqx-display-truth-probe PRIVATE JUCE_USE_DIRECT2D=0)
if(MSVC)
    target_compile_options(eqx-display-truth-probe PRIVATE /utf-8)
endif()

# UX2 (t_df5cb334): Track/Gate/Src combo-veil acceptance probe —
# review/track-combo-applicability/04-acceptance-spec.md AC-PT1..AC-PT9.
# Exit code == number of failed checks. Software renderer (veil/copy contracts,
# same requirement as eqx-u4-probe) + /utf-8 (byte-exact canonical copy, same
# reason as the CA8 targets above).
add_executable(eqx-track-combo-probe tests/track_combo_veil_probe.cpp)
target_include_directories(eqx-track-combo-probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(eqx-track-combo-probe PRIVATE
    equinox-dpeq-plugin
    juce::juce_audio_processors
    juce::juce_gui_basics
    juce::juce_gui_extra
)
target_compile_definitions(eqx-track-combo-probe PRIVATE JUCE_USE_DIRECT2D=0)
if(MSVC)
    target_compile_options(eqx-track-combo-probe PRIVATE /utf-8)
endif()
