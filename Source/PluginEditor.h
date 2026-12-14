#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "ui/Assets.h"
#include "ui/Led.h"
#include "ui/ViewRect.h"
#include <unordered_map>

class KnightcatEditor;

// ------------------------------------------------------------------ LED-style drop-down menus
class LedMenu : public juce::Component
{
public:
    explicit LedMenu (KnightcatEditor& e) : ed (e) { setWantsKeyboardFocus (true); }
    virtual int cells() const = 0;
    virtual int rows() const = 0;
    virtual float menuScale() const { return 1.15f; }        // dot size relative to the screens
    float pitchPx() const;                                   // dot pitch on screen
    float padPx() const;
    juce::Rectangle<float> glassRect() const;
    juce::Rectangle<float> cellRect (int c0, int c1, int row) const;   // cells [c0, c1) of a text row
    void paint (juce::Graphics&) override;
    virtual void rowsToDraw (std::vector<juce::String>& text, std::vector<std::vector<float>>& levels) = 0;
    int shiftRow = -1, shiftFrom = 0, shiftDots = 0;          // one row's tail drawn a few dots to the right
    virtual void decorate (juce::Graphics&) {}               // boxes, bars, scroll bar (drawn under the text)
    int rowAt (juce::Point<float> p) const;
    int cellAt (juce::Point<float> p) const;
    juce::Point<int> preferredSize() const;
    void box (juce::Graphics&, juce::Rectangle<float>, bool filled, float level = 1.0f) const;
    void scrollBar (juce::Graphics&, int cell, int row0, int nRows, int first, int total) const;
protected:
    KnightcatEditor& ed;
    int first = 0;          // first visible list entry
};

class PresetMenu : public LedMenu
{
public:
    using LedMenu::LedMenu;
    // three columns (TAPE FX | DELAY | COMBO), each 20 cells: margin, 13-cell name, gap, 4-cell speed, scroll bar
    static constexpr int kColW = 22, kListRow = 6, kVisible = 12;   // row 0 current preset, 2 actions, 4 headers
    int cells() const override { return 3 * kColW; }
    int rows() const override { return kListRow + kVisible; }
    void rowsToDraw (std::vector<juce::String>& text, std::vector<std::vector<float>>& levels) override;
    void decorate (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void openAt (int category);
    bool userView = false;
    bool naming = false;
    juce::String nameText;
    int current() const;                // index into kMenuPresets, -1 when a user preset is active
private:
    struct Line { int group = -1, preset = -1; };
    std::vector<Line> column (int c) const;
    int colFirst[3] = { 0, 0, 0 };
    int userFirst = 0;
    void scrollToCurrent();
    void step (int dir);
    juce::StringArray user;
    std::unique_ptr<juce::FileChooser> chooser;
};

class ReverbMenu : public LedMenu
{
public:
    using LedMenu::LedMenu;
    static constexpr int kListRow = 4, kVisible = 12, kStyleW = 12;
    int cells() const override { return 32; }
    int rows() const override { return kListRow + kVisible; }
    void rowsToDraw (std::vector<juce::String>& text, std::vector<std::vector<float>>& levels) override;
    void decorate (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void showCurrent();
    static constexpr int kOnA = 10, kOnB = 14, kOffA = 15, kOffB = 20;   // ON / OFF switches on row 0
private:
    std::vector<int> inStyle() const;
    int style = 0;
};

// ------------------------------------------------------------------ resize grip with a % readout
class ResizeGrip : public juce::ResizableCornerComponent
{
public:
    ResizeGrip (juce::Component* c, juce::ComponentBoundsConstrainer* k) : juce::ResizableCornerComponent (c, k) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { dragging = true; juce::ResizableCornerComponent::mouseDown (e); }
    void mouseUp (const juce::MouseEvent& e) override { dragging = false; juce::ResizableCornerComponent::mouseUp (e); if (onRelease) onRelease(); }
    bool dragging = false;
    std::function<void()> onRelease;
};

class KnightcatEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit KnightcatEditor (KnightcatProcessor&);
    ~KnightcatEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    KnightcatProcessor& proc;
    // design px (3840 x 2162 render) -> window px; the window shows only the case (kView*)
    float sc() const { return (float) getWidth() / (float) kcui::kViewW; }
    float X (float x) const { return (x - (float) kcui::kViewX) * sc(); }
    float Y (float y) const { return (y - (float) kcui::kViewY) * sc(); }
    juce::Point<float> toScreen (float x, float y) const { return { X (x), Y (y) }; }
    juce::Rectangle<float> toScreen (juce::Rectangle<float> r) const { return { X (r.getX()), Y (r.getY()), r.getWidth() * sc(), r.getHeight() * sc() }; }

    // menus
    void closeMenus();
    void toggleMenu (int which);       // 0 preset menu, 1 reverb menu
    PresetMenu presetMenu { *this };
    ReverbMenu reverbMenu { *this };
    void flashPresetScreen (const juce::String& msg, double secs = 1.6);
    float paramValue (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    void setParam (const char* id, float plain);

private:
    void timerCallback() override;
    void drawTape (juce::Graphics&);
    void renderTapeCombo (int which, juce::Image& dst, float tapeMM, float blurMM);
    void drawLed (juce::Graphics&, int which);
    juce::String ledText (int which) const;
    float headPos (int j, double now) const;
    int dominantCombo (double now) const;
    const juce::Image& shadedHead (int j, int k, int combo);   // head overlay with the tape's shadow multiplied in
    std::unordered_map<int, juce::Image> shadedHeads;
    void repaintDesign (juce::Rectangle<float> r);
    // sprites pre-scaled to the screen's physical size, drawn 1:1 (fast)
    const juce::Image& scaledImg (const std::string& key, const juce::Image& src, juce::Rectangle<int> srcRect);
    void drawCached (juce::Graphics& g, const std::string& key, const juce::Image& src, juce::Rectangle<int> srcRect,
                     float x0, float y0, float opacity = 1.0f, bool mask = false);
    std::vector<float> blurRGB, blurSpec; float blurFor = -1.0f;
    std::unordered_map<std::string, juce::Image> scaled; float scaledF = 0.0f, phys = 1.0f; int tapeLevel = -1;

    juce::SharedResourcePointer<kcui::Assets> assets;

    struct Knob
    {
        const char* id; float cx, cy, ks; int type;        // type 0 main, 1 speed, 2 reverb
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::SliderParameterAttachment> att;
        float shown = 0.0f, target = 0.0f;                 // displayed angle (deg) eases to the target
    };
    std::vector<Knob> knobs;
    std::unique_ptr<juce::ToggleButton> keyBtn[3], powerBtn;
    std::unique_ptr<juce::ButtonParameterAttachment> keyAtt[3], powerAtt;
    float angleFor (const Knob& k) const;

    juce::Image baseCache; float baseCacheScale = 0.0f; int bakedShadow = -1;
    juce::Image tapeImg[2]; int tapeImgWhich[2] { -1, -1 };
    float lastTapeMM = -1.0e9f; double tapeRendered[2] { -1.0e12, -1.0e12 };
    double lastTick = 0.0, visOffset = 0.0, visSpin = 0.0; bool lastKey[3] {};
    bool animPaused = false;                   // window hidden, minimised or covered: the animation rests
    bool isOnScreenNow() const;
    void visibilityChanged() override;
    void parentHierarchyChanged() override;

    // animation state
    double tapeMM = 0.0, lastPosM = 0.0; double lastPosTime = 0.0; float shownSpeed = 1.0f;
    double energisedAt[3] { -10, -10, -10 }; bool energised[3] {}; bool everChanged[3] {};
    float lamp = 0.0f; bool powerWas = false; double powerOnAt = -10.0;
    int lastPresetCounter = -1;
    juce::String flashText; double flashUntil = 0.0;
    juce::String revFlash; double revFlashUntil = 0.0;
    float arrowBoost[2][2] {};
    juce::String lastLed[2], lastRaw[2]; double marqueeStart[2] {};

    juce::ComponentBoundsConstrainer constrainer;
    std::unique_ptr<ResizeGrip> grip;
    double readoutUntil = 0.0; float readoutAlpha = 0.0f; int lastWidth = 0;
    double pitchShowUntil = 0.0; float pitchAlpha = 0.0f;   // the small semitone display by the PITCH dial
    juce::Rectangle<float> pitchReadoutRect (int chars = 0) const;
    juce::String pitchText() const;
public:
   #if KC_PROFILE
    juce::Rectangle<int> tapeAreaForBench() const;
    void tickForBench() { timerCallback(); }
   #endif
    void showPitchReadout (double secs) { pitchShowUntil = juce::Time::getMillisecondCounterHiRes() * 0.001 + secs; pitchAlpha = 1.0f; repaint(); }
private:

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnightcatEditor)
};
