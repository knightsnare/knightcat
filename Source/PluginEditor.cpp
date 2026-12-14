#include "PluginEditor.h"

using namespace kcui;

namespace
{
constexpr float kRefW = 1671.0f * (float) kViewW / (float) kDesignW;   // 100 % editor width (logical px)
constexpr float kAspect = (float) kViewW / (float) kViewH;
constexpr float kMenuPitch = 1.83f * (float) kDesignW / 1671.0f;   // LED dot pitch in design px
double nowSec() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }

juce::AffineTransform place (float x0, float y0, float s) { return juce::AffineTransform::translation (x0, y0).scaled (s); }

struct Invisible : public juce::LookAndFeel_V4
{
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {}
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override {}
};
Invisible& invisibleLnf() { static Invisible l; return l; }

const char* knobLabel (const juce::String& id)
{
    if (id == pid::swell) return "SWELL";
    if (id == pid::feedback) return "FEEDBACK";
    if (id == pid::input) return "INPUT";
    if (id == pid::output) return "OUTPUT";
    if (id == pid::speed) return "SPEED";
    if (id == pid::pitch) return "PITCH";
    if (id == pid::revTime) return "TIME";
    if (id == pid::revSize) return "SIZE";
    return "DRY/WET";
}
juce::String intervalName (int st)
{
    static const char* const n[25] = { "", "MIN2", "2ND", "MIN3", "3RD", "4TH", "TRI", "5TH", "MIN6", "6TH", "MIN7", "MAJ7", "OCT",
                                       "MIN9", "9TH", "MIN10", "10TH", "11TH", "#11", "12TH", "MIN13", "13TH", "MIN14", "MAJ14", "2OCT" };
    return n[juce::jlimit (0, 24, std::abs (st))];
}
} // namespace

// ============================================================================ menus
namespace
{
constexpr float kRowDots = 10.0f;         // 7 dots of text + 3 of spacing
}

float LedMenu::pitchPx() const { return kMenuPitch * menuScale() * ed.sc(); }
float LedMenu::padPx() const { return 9.0f * pitchPx(); }

juce::Point<int> LedMenu::preferredSize() const
{
    const float p = pitchPx(), pad = padPx(), bz = 4.0f * pitchPx();
    return { (int) std::ceil (((float) cells() * 6.0f - 1.0f) * p + 2 * pad + 2 * bz),
             (int) std::ceil (((float) rows() * kRowDots - 3.0f) * p + 2 * pad + 2 * bz + 3.0f * p) };
}

juce::Rectangle<float> LedMenu::glassRect() const
{
    const float bz = 4.0f * pitchPx();
    return getLocalBounds().toFloat().reduced (bz).withTrimmedBottom (3.0f * pitchPx());
}

juce::Rectangle<float> LedMenu::cellRect (int c0, int c1, int row) const
{
    const auto r = glassRect();
    const float p = pitchPx(), pad = padPx();
    const float x0 = r.getX() + pad + ((float) c0 * 6.0f - 1.6f) * p;
    const float x1 = r.getX() + pad + ((float) c1 * 6.0f - 1.0f + 0.6f) * p - p;
    const float y0 = r.getY() + pad + ((float) row * kRowDots - 1.6f) * p;
    return { x0, y0, x1 - x0, 9.2f * p };
}

int LedMenu::rowAt (juce::Point<float> pt) const
{
    const auto r = glassRect();
    const float p = pitchPx(), pad = padPx();
    return juce::jlimit (-1, rows(), (int) std::floor ((pt.y - r.getY() - pad + 1.6f * p) / (kRowDots * p)));
}

int LedMenu::cellAt (juce::Point<float> pt) const
{
    const auto r = glassRect();
    const float p = pitchPx(), pad = padPx();
    return (int) std::floor ((pt.x - r.getX() - pad + 0.5f * p) / (6.0f * p));
}

void LedMenu::box (juce::Graphics& g, juce::Rectangle<float> r, bool filled, float level) const
{
    const juce::Colour red = kcui::ledAccent();
    if (filled)
    {
        g.setColour (red.withAlpha (0.20f * level));
        g.fillRoundedRectangle (r, pitchPx() * 0.8f);
    }
    g.setColour (red.withAlpha ((filled ? 0.75f : 0.45f) * level));
    g.drawRoundedRectangle (r, pitchPx() * 0.8f, juce::jmax (1.0f, pitchPx() * 0.35f));
}

void LedMenu::scrollBar (juce::Graphics& g, int cell, int row0, int nRows, int firstVis, int total) const
{
    auto track = cellRect (cell, cell + 1, row0).withBottom (cellRect (cell, cell + 1, row0 + nRows - 1).getBottom());
    track = track.withSizeKeepingCentre (pitchPx() * 1.4f, track.getHeight());
    g.setColour (kcui::ledAccent().withAlpha (0.16f));
    g.fillRoundedRectangle (track, pitchPx() * 0.7f);
    if (total <= nRows) return;
    const float f0 = (float) firstVis / (float) total, f1 = (float) juce::jmin (total, firstVis + nRows) / (float) total;
    auto thumb = track.withTop (track.getY() + f0 * track.getHeight()).withBottom (track.getY() + f1 * track.getHeight());
    g.setColour (kcui::ledAccentHi().withAlpha (0.9f));
    g.fillRoundedRectangle (thumb, pitchPx() * 0.7f);
}

void LedMenu::paint (juce::Graphics& g)
{
    const auto r = glassRect();
    drawLedPanel (g, r, pitchPx() * 0.55f);
    std::vector<juce::String> text; std::vector<std::vector<float>> lv;
    rowsToDraw (text, lv);
    const float pad = padPx(), pitch = pitchPx();
    g.saveState();
    g.reduceClipRegion (r.toNearestInt());
    decorate (g);
    for (size_t i = 0; i < text.size(); ++i)
    {
        const float y = r.getY() + pad + (float) i * kRowDots * pitch;
        if ((int) i == shiftRow && shiftFrom < text[i].length())
        {   // the tail sits a whole number of dots to the right, so its lit dots stay on the unlit grid
            const auto tail = text[i].substring (shiftFrom);
            drawLedText (g, text[i].substring (0, shiftFrom), cells(), r.getX() + pad, y, pitch, lv[i]);
            std::vector<float> tl (lv[i].begin() + juce::jmin ((int) lv[i].size(), shiftFrom), lv[i].end());
            drawLedText (g, tail, tail.length(), r.getX() + pad + (float) (shiftFrom * 6 + shiftDots) * pitch, y, pitch, tl, 1.0f, false);
        }
        else
            drawLedText (g, text[i], cells(), r.getX() + pad, y, pitch, lv[i]);
    }
    g.restoreState();
}

// ---- preset menu: three columns of 100, grouped by style, each preset with its tape speed
namespace
{
const int kBtnA[5] = { 1, 9, 17, 28, 44 }, kBtnB[5] = { 8, 16, 27, 43, 50 };
const juce::Colour kLedRed = kcui::ledAccent();

juce::String speedTag (float s)
{
    if (std::abs (s - std::round (s)) < 0.01f) return juce::String ((int) std::round (s)) + "X";
    juce::String t (s, 1);
    if (t.startsWith ("0")) t = t.substring (1);
    return t + "X";
}

void put (juce::String& line, int at, const juce::String& t)
{
    while (line.length() < at + t.length()) line += " ";
    line = line.substring (0, at) + t + line.substring (at + t.length());
}
}

int PresetMenu::current() const
{
    if (ed.proc.userPresetName.isNotEmpty() || ed.proc.initActive) return -1;
    return juce::jlimit (0, kNumFactoryPresets - 1, ed.proc.currentProgram.load());
}

std::vector<PresetMenu::Line> PresetMenu::column (int c) const
{
    std::vector<Line> v;
    int g = -1;
    for (int i = 0; i < kNumFactoryPresets; ++i)
    {
        if (kFactoryPresets[i].category != c) continue;
        if (kFactoryPresets[i].group != g) { g = kFactoryPresets[i].group; if (! v.empty()) v.push_back ({}); v.push_back ({ g, -1 }); }
        v.push_back ({ -1, i });
    }
    return v;
}

void PresetMenu::scrollToCurrent()
{
    const int cur = current();
    for (int c = 0; c < 3; ++c)
    {
        const auto v = column (c);
        int pos = 0;
        if (cur >= 0 && kFactoryPresets[cur].category == c)
            for (size_t i = 0; i < v.size(); ++i) if (v[i].preset == cur) pos = (int) i - kVisible / 2;
        colFirst[c] = juce::jlimit (0, juce::jmax (0, (int) v.size() - kVisible), pos);
    }
}

void PresetMenu::openAt (int)
{
    user = UserPresets::list();
    naming = false;
    userView = ed.proc.userPresetName.isNotEmpty();
    userFirst = 0;
    scrollToCurrent();
}

void PresetMenu::rowsToDraw (std::vector<juce::String>& text, std::vector<std::vector<float>>& levels)
{
    const int W = cells();
    shiftRow = -1;
    auto blank = [&] (float lv) { text.push_back (juce::String()); levels.push_back (std::vector<float> ((size_t) W, lv)); };
    auto setLv = [&] (int c0, int c1, float lv) { for (int c = juce::jmax (0, c0); c < juce::jmin (W, c1); ++c) levels.back()[(size_t) c] = lv; };
    const int cur = current();

    // row 0: the current preset, with arrows to step back / forward
    blank (1.0f);
    {
        const juce::String nm = ed.proc.displayPresetName();
        put (text.back(), 1, "<");
        put (text.back(), W - 2, ">");
        put (text.back(), (W - nm.length()) / 2, nm);
    }
    blank (0.0f);

    // row 2: actions + where the preset sits
    blank (0.9f);
    if (naming)
    {
        const bool blink = std::fmod (nowSec(), 1.0) < 0.55;
        put (text.back(), 1, "NAME: " + nameText + (blink ? "_" : " "));
        setLv (0, W, 1.0f);
    }
    else
    {
        put (text.back(), 2, "LOAD"); put (text.back(), 10, "SAVE"); put (text.back(), 18, "SAVE AS"); put (text.back(), 29, "USER PRESETS"); put (text.back(), 45, "INIT");
        juce::String info;
        if (ed.proc.initActive) info = "INIT";
        else if (cur >= 0)
        {
            const auto& m = kFactoryPresets[cur];
            int n = 0; for (int i = 0; i <= cur; ++i) if (kFactoryPresets[i].category == m.category) ++n;
            info = juce::String (kCategoryNames[m.category]) + " " + juce::String (n).paddedLeft ('0', 3) + "/100";
        }
        else info = "USER";
        put (text.back(), W - 1 - info.length(), info);
        setLv (juce::jmin (51, W - 1 - info.length()), W, 0.5f);
        shiftRow = (int) text.size() - 1; shiftFrom = W - 1 - info.length(); shiftDots = 2;
    }
    blank (0.0f);

    // row 4: column headers
    blank (0.55f);
    if (userView)
    {
        put (text.back(), 2, "< FACTORY");
        const juce::String t = "USER PRESETS  " + juce::String (user.size()).paddedLeft ('0', 3);
        put (text.back(), (W - t.length()) / 2, t);
        setLv (12, W, 1.0f);
        setLv (0, 12, 0.8f);
    }
    else
        for (int c = 0; c < 3; ++c)
        {
            const juce::String t (kCategoryNames[c]);
            const int x = c * kColW + 1 + (kColW - 2 - t.length()) / 2;
            put (text.back(), x, t);
            const bool on = cur >= 0 && kFactoryPresets[cur].category == c;
            setLv (c * kColW, c * kColW + kColW, on ? 1.0f : 0.72f);
        }
    blank (0.0f);

    // list
    if (userView)
    {
        for (int r = 0; r < kVisible; ++r)
        {
            blank (0.66f);
            for (int c = 0; c < 3; ++c)
            {
                const int k = userFirst + c * kVisible + r;
                if (k < user.size())
                {
                    put (text.back(), c * kColW + 1, user[k].substring (0, kColW - 2));
                    if (user[k] == ed.proc.userPresetName) setLv (c * kColW, c * kColW + kColW, 1.0f);
                }
            }
            if (user.isEmpty() && r == 4) { text.back() = juce::String(); put (text.back(), (W - 20) / 2, "NO SAVED PRESETS YET"); setLv (0, W, 0.8f); }
            if (user.isEmpty() && r == 6) { text.back() = juce::String(); put (text.back(), (W - 27) / 2, "USE SAVE AS TO ADD YOUR OWN"); setLv (0, W, 0.45f); }
        }
        return;
    }
    std::vector<Line> cols[3] = { column (0), column (1), column (2) };
    for (int r = 0; r < kVisible; ++r)
    {
        blank (0.62f);
        for (int c = 0; c < 3; ++c)
        {
            const int k = colFirst[c] + r;
            if (k >= (int) cols[c].size()) continue;
            const auto& l = cols[c][(size_t) k];
            const int x0 = c * kColW;
            if (l.group >= 0)
            {
                put (text.back(), x0 + 1, juce::String (kGroupNames[c][l.group]));
                setLv (x0, x0 + kColW, 0.36f);
            }
            else if (l.preset >= 0)
            {
                const auto& m = kFactoryPresets[l.preset];
                put (text.back(), x0 + 1, m.name);
                const auto tag = speedTag (m.speed);
                put (text.back(), x0 + kColW - 1 - tag.length(), tag);
                const bool sel = l.preset == cur;
                setLv (x0, x0 + kColW - 6, sel ? 1.0f : 0.66f);
                setLv (x0 + kColW - 6, x0 + kColW, sel ? 0.9f : 0.34f);
            }
        }
    }
}

void PresetMenu::decorate (juce::Graphics& g)
{
    const int W = cells();
    const float lw = juce::jmax (1.0f, pitchPx() * 0.3f);
    box (g, cellRect (0, 3, 0), false);              // step arrows
    box (g, cellRect (W - 3, W, 0), false);
    if (naming) box (g, cellRect (0, 40, 2), true);
    else
        for (int b = 0; b < 5; ++b)
            box (g, cellRect (kBtnA[b], kBtnB[b], 2), (b == 3 && userView) || (b == 4 && ed.proc.initActive));
    g.setColour (kLedRed.withAlpha (0.28f));
    for (int r : { 1, 3, 5 })
    {
        auto c = cellRect (0, W, r);
        g.fillRect (c.withSizeKeepingCentre (c.getWidth(), lw));
    }
    if (userView)
    {
        box (g, cellRect (1, 11, kListRow - 2), false);
        g.setColour (kLedRed.withAlpha (0.22f));
        for (int c = 1; c < 3; ++c)
        {
            auto d = cellRect (c * kColW, c * kColW + 1, kListRow).withBottom (cellRect (0, 1, kListRow + kVisible - 1).getBottom());
            g.fillRect (juce::Rectangle<float> (d.getX() - 0.6f * pitchPx(), d.getY(), lw, d.getHeight()));
        }
        for (int c = 0; c < 3; ++c)
            for (int r = 0; r < kVisible; ++r)
            {
                const int k = userFirst + c * kVisible + r;
                if (k < user.size() && user[k] == ed.proc.userPresetName) box (g, cellRect (c * kColW, c * kColW + kColW - 1, kListRow + r), true, 0.9f);
            }
        scrollBar (g, W - 1, kListRow, kVisible, userFirst / 3, (user.size() + 2) / 3);
        return;
    }
    const int cur = current();
    for (int c = 0; c < 3; ++c)
    {
        const int x0 = c * kColW;
        const bool on = cur >= 0 && kFactoryPresets[cur].category == c;
        box (g, cellRect (x0 + 1, x0 + kColW - 1, kListRow - 2), on, on ? 1.0f : 0.7f);
        if (c > 0)
        {
            g.setColour (kLedRed.withAlpha (0.22f));
            auto d = cellRect (x0, x0 + 1, kListRow - 2).withBottom (cellRect (0, 1, kListRow + kVisible - 1).getBottom());
            g.fillRect (juce::Rectangle<float> (d.getX() - 0.6f * pitchPx(), d.getY(), lw, d.getHeight()));
        }
        const auto v = column (c);
        for (int r = 0; r < kVisible; ++r)
        {
            const int k = colFirst[c] + r;
            if (k >= (int) v.size()) break;
            if (v[(size_t) k].group >= 0)
            {   // faint rule after the group name
                const int len = (int) juce::String (kGroupNames[c][v[(size_t) k].group]).length();
                auto rr = cellRect (x0 + 2 + len, x0 + kColW - 1, kListRow + r);
                g.setColour (kLedRed.withAlpha (0.16f));
                g.fillRect (rr.withSizeKeepingCentre (rr.getWidth(), lw));
            }
            else if (v[(size_t) k].preset == cur && cur >= 0)
                box (g, cellRect (x0, x0 + kColW - 1, kListRow + r), true, 0.9f);
        }
        scrollBar (g, x0 + kColW - 1, kListRow, kVisible, colFirst[c], (int) v.size());
    }
}

void PresetMenu::mouseDown (const juce::MouseEvent& ev)
{
    const int r = rowAt (ev.position), c = cellAt (ev.position);
    if (r == 0)
    {
        if (c < 4) step (-1);
        else if (c >= cells() - 4) step (1);
        return;
    }
    if (r == 2 && ! naming)
    {
        if (c >= kBtnA[0] && c < kBtnB[0])
        {
            chooser = std::make_unique<juce::FileChooser> ("Load a Knightcat preset", UserPresets::folder(), "*.kcpreset");
            juce::Component::SafePointer<PresetMenu> safe (this);
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [safe] (const juce::FileChooser& fc)
                                  {
                                      if (safe == nullptr) return;
                                      auto f = fc.getResult();
                                      if (f.existsAsFile()) { safe->ed.proc.loadUserPreset (f); safe->user = UserPresets::list(); safe->repaint(); }
                                  });
        }
        else if (c >= kBtnA[1] && c < kBtnB[1])
        {
            if (ed.proc.userPresetName.isNotEmpty())
            {
                if (ed.proc.saveUserPreset (ed.proc.userPresetName)) ed.flashPresetScreen ("SAVED");
            }
            else { naming = true; nameText = {}; grabKeyboardFocus(); }
        }
        else if (c >= kBtnA[2] && c < kBtnB[2]) { naming = true; nameText = ed.proc.userPresetName; grabKeyboardFocus(); }
        else if (c >= kBtnA[3] && c < kBtnB[3]) { userView = ! userView; user = UserPresets::list(); userFirst = 0; }
        else if (c >= kBtnA[4] && c < kBtnB[4]) { ed.proc.loadInit(); ed.flashPresetScreen ("INIT"); }
        repaint();
        return;
    }
    if (r == kListRow - 2)
    {
        if (userView) { if (c < 12) userView = false; }
        else scrollToCurrent();
        repaint();
        return;
    }
    if (r < kListRow || r >= kListRow + kVisible) return;
    const int col = juce::jlimit (0, 2, c / kColW), inCol = c - col * kColW;
    if (userView)
    {
        if (c >= cells() - 1) return;
        const int k = userFirst + col * kVisible + (r - kListRow);
        if (k < user.size()) ed.proc.loadUserPreset (UserPresets::folder().getChildFile (user[k] + ".kcpreset"));
        repaint();
        return;
    }
    const auto v = column (col);
    if (inCol == kColW - 1)
    {   // scroll bar: jump
        const int n = (int) v.size();
        colFirst[col] = juce::jlimit (0, juce::jmax (0, n - kVisible), (int) ((float) (r - kListRow) / (float) kVisible * (float) n) - kVisible / 2);
        repaint();
        return;
    }
    const int k = colFirst[col] + r - kListRow;
    if (k < (int) v.size() && v[(size_t) k].preset >= 0)
    {
        ed.proc.setCurrentProgram (v[(size_t) k].preset);
        ed.proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withProgramChanged (true));
    }
    repaint();
}

void PresetMenu::step (int dir)
{
    int cur = ed.proc.currentProgram.load();
    cur = (cur + dir + kNumFactoryPresets) % kNumFactoryPresets;
    ed.proc.setCurrentProgram (cur);
    ed.proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withProgramChanged (true));
    userView = false;
    scrollToCurrent();
    repaint();
}

void PresetMenu::mouseWheelMove (const juce::MouseEvent& ev, const juce::MouseWheelDetails& w)
{
    const int step = (w.deltaY > 0 ? -1 : (w.deltaY < 0 ? 1 : 0)) * 2;
    if (userView)
    {
        userFirst = juce::jlimit (0, juce::jmax (0, ((user.size() + 2) / 3 - kVisible) * 3), userFirst + step * 3);
        repaint();
        return;
    }
    const int col = juce::jlimit (0, 2, cellAt (ev.position) / kColW);
    const int n = (int) column (col).size();
    colFirst[col] = juce::jlimit (0, juce::jmax (0, n - kVisible), colFirst[col] + step);
    repaint();
}

bool PresetMenu::keyPressed (const juce::KeyPress& k)
{
    if (! naming) return false;
    if (k == juce::KeyPress::escapeKey) { naming = false; repaint(); return true; }
    if (k == juce::KeyPress::returnKey)
    {
        if (UserPresets::cleanName (nameText).isNotEmpty() && ed.proc.saveUserPreset (nameText))
        { ed.flashPresetScreen ("SAVED"); openAt (0); userView = true; }
        naming = false; repaint(); return true;
    }
    if (k == juce::KeyPress::backspaceKey) { nameText = nameText.dropLastCharacters (1); repaint(); return true; }
    const auto ch = k.getTextCharacter();
    if (ch != 0 && nameText.length() < 18)
    {
        const auto s = UserPresets::cleanName (juce::String::charToString (ch));
        if (s.isNotEmpty() || ch == ' ') { nameText += juce::String::charToString (ch).toUpperCase(); repaint(); }
    }
    return true;
}

// ---- reverb menu: styles on the left, the reverbs of that style on the right
std::vector<int> ReverbMenu::inStyle() const
{
    std::vector<int> v;
    for (int i = 0; i < kNumReverbs; ++i) if (kReverbs[i].style == style) v.push_back (i);
    return v;
}

void ReverbMenu::showCurrent()
{
    const int cur = juce::jlimit (0, kNumReverbs - 1, (int) ed.paramValue (pid::revType));
    style = kReverbs[cur].style;
    const auto v = inStyle();
    int pos = 0; for (size_t i = 0; i < v.size(); ++i) if (v[i] == cur) pos = (int) i;
    first = juce::jlimit (0, juce::jmax (0, (int) v.size() - kVisible), pos - kVisible / 2);
}

void ReverbMenu::rowsToDraw (std::vector<juce::String>& text, std::vector<std::vector<float>>& levels)
{
    const int W = cells();
    const int cur = (int) ed.paramValue (pid::revType);
    const auto v = inStyle();
    auto blank = [&] (float lv) { text.push_back (juce::String()); levels.push_back (std::vector<float> ((size_t) W, lv)); };
    auto setLv = [&] (int c0, int c1, float lv) { for (int c = juce::jmax (0, c0); c < juce::jmin (W, c1); ++c) levels.back()[(size_t) c] = lv; };
    blank (0.9f);
    put (text.back(), 2, "REVERB");
    const bool on = ed.paramValue (pid::revOn) > 0.5f;
    put (text.back(), kOnA + 1, "ON"); put (text.back(), kOffA + 1, "OFF");
    setLv (kOnA, kOnB, on ? 1.0f : 0.5f); setLv (kOffA, kOffB, on ? 0.5f : 1.0f);
    const juce::String info = juce::String (cur + 1).paddedLeft ('0', 3) + "/" + juce::String (kNumReverbs);
    put (text.back(), W - 1 - info.length(), info);
    setLv (W - 1 - info.length(), W, 0.5f);
    blank (0.0f);
    blank (0.72f);
    put (text.back(), 1 + (kStyleW - 2 - 5) / 2, "STYLE");
    put (text.back(), kStyleW + 1 + (W - kStyleW - 2 - 6) / 2, "PRESET");
    setLv (kStyleW, W, 1.0f);
    blank (0.0f);
    for (int i = 0; i < kVisible; ++i)
    {
        blank (0.62f);
        if (i < kNumReverbStyles) { put (text.back(), 1, kReverbStyles[i]); setLv (0, kStyleW, i == style ? 1.0f : 0.62f); }
        const int k = first + i;
        if (k < (int) v.size())
        {
            put (text.back(), kStyleW + 1, juce::String (kReverbs[v[(size_t) k]].name).substring (0, W - kStyleW - 3));
            setLv (kStyleW, W, v[(size_t) k] == cur ? 1.0f : 0.66f);
        }
    }
}

void ReverbMenu::decorate (juce::Graphics& g)
{
    const int W = cells();
    const float lw = juce::jmax (1.0f, pitchPx() * 0.3f);
    g.setColour (kLedRed.withAlpha (0.28f));
    for (int r : { 1, 3 })
    {
        auto c = cellRect (0, W, r);
        g.fillRect (c.withSizeKeepingCentre (c.getWidth(), lw));
    }
    g.setColour (kLedRed.withAlpha (0.22f));
    auto d = cellRect (kStyleW, kStyleW + 1, 2).withBottom (cellRect (0, 1, kListRow + kVisible - 1).getBottom());
    g.fillRect (juce::Rectangle<float> (d.getX() - 0.6f * pitchPx(), d.getY(), lw, d.getHeight()));
    const bool on = ed.paramValue (pid::revOn) > 0.5f;
    box (g, cellRect (kOnA, kOnB, 0), on, on ? 1.0f : 0.6f);
    box (g, cellRect (kOffA, kOffB, 0), ! on, on ? 0.6f : 1.0f);
    box (g, cellRect (1, kStyleW - 1, 2), false, 0.7f);
    box (g, cellRect (kStyleW + 1, W - 1, 2), true);
    if (style < kVisible) box (g, cellRect (0, kStyleW - 1, kListRow + style), true, 0.9f);
    const int cur = (int) ed.paramValue (pid::revType);
    const auto v = inStyle();
    for (int i = 0; i < kVisible; ++i)
        if (first + i < (int) v.size() && v[(size_t) (first + i)] == cur) box (g, cellRect (kStyleW, W - 1, kListRow + i), true, 0.9f);
    scrollBar (g, W - 1, kListRow, kVisible, first, (int) v.size());
}

void ReverbMenu::mouseDown (const juce::MouseEvent& ev)
{
    const int r = rowAt (ev.position), c = cellAt (ev.position);
    if (r == 0)
    {
        if (c >= kOnA && c < kOnB) ed.setParam (pid::revOn, 1.0f);
        else if (c >= kOffA && c < kOffB) ed.setParam (pid::revOn, 0.0f);
        repaint();
        return;
    }
    if (r < kListRow || r >= kListRow + kVisible) return;
    if (c < kStyleW)
    {
        if (r - kListRow < kNumReverbStyles) { style = r - kListRow; first = 0; }
    }
    else if (c >= cells() - 1)
    {
        const int n = (int) inStyle().size();
        first = juce::jlimit (0, juce::jmax (0, n - kVisible), (int) ((float) (r - kListRow) / (float) kVisible * (float) n) - kVisible / 2);
    }
    else
    {
        const auto v = inStyle();
        const int k = first + r - kListRow;
        if (k < (int) v.size()) { ed.setParam (pid::revType, (float) v[(size_t) k]); ed.setParam (pid::revOn, 1.0f); }
    }
    repaint();
}

void ReverbMenu::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const int n = (int) inStyle().size();
    first = juce::jlimit (0, juce::jmax (0, n - kVisible), first - (w.deltaY > 0 ? 1 : (w.deltaY < 0 ? -1 : 0)) * 2);
    repaint();
}

// ============================================================================ resize grip
void ResizeGrip::paint (juce::Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight();
    for (int k = 0; k < 3; ++k)
    {
        const float o = w * (0.25f + 0.25f * (float) k);
        g.setColour (juce::Colour (40, 40, 44).withAlpha (0.75f));
        g.drawLine (w - 1.5f, h - o, w - o, h - 1.5f, juce::jmax (1.0f, w * 0.07f));
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.drawLine (w - 1.5f, h - o + w * 0.07f, w - o + w * 0.07f, h - 1.5f, juce::jmax (0.8f, w * 0.045f));
    }
}

// ============================================================================ editor
KnightcatEditor::KnightcatEditor (KnightcatProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setOpaque (true);
    for (const auto& kp : kKnobPos)
    {
        Knob k;
        k.id = kp.id; k.cx = kp.x; k.cy = kp.y; k.ks = kp.scale;
        const juce::String id (kp.id);
        k.type = id == pid::speed ? 1 : (id == pid::pitch ? 3 : (id.startsWith ("rev") ? 2 : 0));
        k.slider = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
        k.slider->setLookAndFeel (&invisibleLnf());
        k.slider->setRotaryParameters (juce::degreesToRadians (-135.0f) + juce::MathConstants<float>::twoPi, juce::degreesToRadians (135.0f) + juce::MathConstants<float>::twoPi, true);
        k.slider->setMouseDragSensitivity (220);
        k.slider->setVelocityBasedMode (false);
        k.slider->setScrollWheelEnabled (true);
        auto* prm = proc.apvts.getParameter (kp.id);
        k.att = std::make_unique<juce::SliderParameterAttachment> (*prm, *k.slider, nullptr);
        k.slider->setDoubleClickReturnValue (true, (double) prm->convertFrom0to1 (prm->getDefaultValue()));
        auto* sl = k.slider.get();
        const int kt = k.type;
        sl->onValueChange = [this, sl, id, kt]
        {
            if (! (sl->isMouseButtonDown() || sl->isMouseOver())) return;
            const float v = (float) sl->getValue();
            juce::String t = knobLabel (id);
            if (id == pid::speed) t << " " << juce::String (v, 2) << "X";
            else if (kt == 3) { pitchShowUntil = nowSec() + 1.6; return; }   // shown on its own display by the dial
            else if (kt == 2) t << " " << juce::String (juce::roundToInt (v * 100.0f)) << "%";
            else t << " " << juce::String (v, 1);
            if (kt == 2) { revFlash = t; revFlashUntil = nowSec() + 1.4; }
            else flashPresetScreen (t, 1.4);
        };
        addAndMakeVisible (*k.slider);
        knobs.push_back (std::move (k));
    }
    const char* keyIds[3] = { pid::headS, pid::headM, pid::headL };
    for (int j = 0; j < 3; ++j)
    {
        keyBtn[j] = std::make_unique<juce::ToggleButton>();
        keyBtn[j]->setLookAndFeel (&invisibleLnf());
        keyAtt[j] = std::make_unique<juce::ButtonParameterAttachment> (*proc.apvts.getParameter (keyIds[j]), *keyBtn[j], nullptr);
        addAndMakeVisible (*keyBtn[j]);
    }
    powerBtn = std::make_unique<juce::ToggleButton>();
    powerBtn->setLookAndFeel (&invisibleLnf());
    powerAtt = std::make_unique<juce::ButtonParameterAttachment> (*proc.apvts.getParameter (pid::power), *powerBtn, nullptr);
    addAndMakeVisible (*powerBtn);

    addChildComponent (presetMenu);
    addChildComponent (reverbMenu);

    // initial angles without animation
    for (auto& k : knobs) { k.target = angleFor (k); k.shown = k.target; }
    powerWas = paramValue (pid::power) > 0.5f;
    lamp = powerWas ? 1.0f : 0.0f;
    for (int j = 0; j < 3; ++j)
    {
        energised[j] = powerWas && paramValue (keyIds[j]) > 0.5f;
        everChanged[j] = energised[j];
        energisedAt[j] = -10.0;
    }

    constrainer.setFixedAspectRatio (kAspect);
    constrainer.setSizeLimits ((int) (kRefW * 0.4f), (int) (kRefW * 0.4f / kAspect), (int) (kRefW * 1.5f), (int) (kRefW * 1.5f / kAspect));
    setConstrainer (&constrainer);
    setResizable (true, false);
    grip = std::make_unique<ResizeGrip> (this, &constrainer);
    grip->onRelease = [this] { readoutUntil = nowSec() + 4.0; };
    addAndMakeVisible (*grip);
    const float pct = (float) proc.editorPercent.load() / 100.0f;
    setSize ((int) std::lround (kRefW * pct), (int) std::lround (kRefW * pct / kAspect));
    resized();
    startTimerHz (30);
}

KnightcatEditor::~KnightcatEditor()
{
    stopTimer();
    for (auto& k : knobs) k.slider->setLookAndFeel (nullptr);
    for (auto& b : keyBtn) b->setLookAndFeel (nullptr);
    powerBtn->setLookAndFeel (nullptr);
}

float KnightcatEditor::angleFor (const Knob& k) const
{
    auto* prm = proc.apvts.getParameter (k.id);
    const float norm = prm->getValue();     // 0..1 (speed: log-mapped, 1x at 0.5)
    return -135.0f + 270.0f * norm;
}

void KnightcatEditor::resized()
{
    if (grip == nullptr || knobs.empty()) return;      // called while the constructor is still setting up
    const float s = sc();
    for (auto& k : knobs)
    {
        const float r = 40.0f * k.ks * 2.298f * s;
        k.slider->setBounds (juce::Rectangle<float> (X (k.cx) - r, Y (k.cy) - r, 2 * r, 2 * r).toNearestInt());
    }
    for (int j = 0; j < 3; ++j)
        keyBtn[j]->setBounds (juce::Rectangle<float> (X (kKeyRect[j][0]), Y (kKeyRect[j][1]), (kKeyRect[j][2] - kKeyRect[j][0]) * s, (kKeyRect[j][3] - kKeyRect[j][1]) * s).toNearestInt());
    const float pr = 24.0f * 2.298f * s;
    powerBtn->setBounds (juce::Rectangle<float> (X (kSwitchPx[0]) - pr, Y (kSwitchPx[1]) - pr, 2 * pr, 2 * pr).toNearestInt());
    const int gs = juce::jmax (14, (int) (22.0f * 2.298f * s));
    grip->setBounds (getWidth() - gs, getHeight() - gs, gs, gs);
    if (presetMenu.isVisible() || reverbMenu.isVisible()) closeMenus();
    if (lastWidth != 0 && lastWidth != getWidth() && grip->dragging) readoutUntil = nowSec() + 4.0;
    lastWidth = getWidth();
    proc.editorPercent.store (juce::jlimit (40, 150, (int) std::lround ((float) getWidth() / kRefW * 100.0f)));
    baseCacheScale = 0.0f;
    repaint();
}

void KnightcatEditor::setParam (const char* id, float plain)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
        prm->endChangeGesture();
    }
}

const juce::Image& KnightcatEditor::scaledImg (const std::string& key, const juce::Image& src, juce::Rectangle<int> srcRect)
{
    const float f = sc() * phys;
    if (std::abs (f - scaledF) > 1.0e-5f) { scaled.clear(); scaledF = f; }
    auto it = scaled.find (key);
    if (it != scaled.end()) return it->second;
    const int w = juce::jmax (1, (int) std::ceil ((float) srcRect.getWidth() * f)), h = juce::jmax (1, (int) std::ceil ((float) srcRect.getHeight() * f));
    juce::Image dst (src.getFormat() == juce::Image::SingleChannel ? juce::Image::SingleChannel : juce::Image::ARGB, w, h, true);
    {
        juce::Graphics cg (dst);
        cg.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        if (src.getFormat() == juce::Image::SingleChannel) cg.setColour (juce::Colours::black);
        cg.drawImageTransformed (src.getClippedImage (srcRect), juce::AffineTransform::scale (f), src.getFormat() == juce::Image::SingleChannel);
    }
    if (src.getFormat() == juce::Image::SingleChannel)
    {   // keep it a mask
        juce::Image m (juce::Image::SingleChannel, w, h, true);
        juce::Image::BitmapData a (dst, juce::Image::BitmapData::readOnly), b (m, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) *b.getPixelPointer (x, y) = a.getPixelColour (x, y).getAlpha();
        dst = m;
    }
    return scaled.emplace (key, dst).first->second;
}

void KnightcatEditor::drawCached (juce::Graphics& g, const std::string& key, const juce::Image& src, juce::Rectangle<int> srcRect,
                                  float x0, float y0, float opacity, bool mask)
{
    const auto& img = scaledImg (key, src, srcRect);
    const float s = sc();
    juce::ignoreUnused (s);
    const float tx = std::round (X (x0) * phys) / phys, ty = std::round (Y (y0) * phys) / phys;
    const auto T = juce::AffineTransform::scale (1.0f / phys).translated (tx, ty);
    if (mask) { g.setColour (juce::Colours::black.withAlpha (opacity)); g.drawImageTransformed (img, T, true); return; }
    g.setOpacity (opacity);
    g.drawImageTransformed (img, T, false);
    g.setOpacity (1.0f);
}

void KnightcatEditor::flashPresetScreen (const juce::String& msg, double secs)
{
    flashText = msg; flashUntil = nowSec() + secs;
}

void KnightcatEditor::closeMenus()
{
    presetMenu.setVisible (false);
    reverbMenu.setVisible (false);
}

#if KC_PROFILE
juce::RectangleList<int> g_kcDirty;
#endif
void KnightcatEditor::repaintDesign (juce::Rectangle<float> r)
{
   #if KC_PROFILE
    g_kcDirty.add (toScreen (r).expanded (2.0f).getSmallestIntegerContainer());
   #endif
    repaint (toScreen (r).expanded (2.0f).getSmallestIntegerContainer());
}

// solenoid drops the head (fast snap with a small bounce); a spring lifts it
float KnightcatEditor::headPos (int j, double now) const
{
    const double dt = now - energisedAt[j];
    if (energised[j])
    {
        if (dt < 0.09) { const double x = dt / 0.09; return (float) (x * x); }
        const double b = dt - 0.09;
        return b < 0.15 ? (float) (1.0 - 0.07 * std::exp (-b / 0.03) * std::abs (std::sin (b * 70.0))) : 1.0f;
    }
    if (! everChanged[j]) return 0.0f;
    const double x = juce::jmin (1.0, dt / 0.16);
    return (float) (1.0 - (1.0 - (1.0 - x) * (1.0 - x)));
}

juce::String KnightcatEditor::ledText (int which) const
{
    const double now = nowSec();
    if (paramValue (pid::power) < 0.5f && lamp < 0.05f) return {};
    if (now - powerOnAt < 0.35) return which == 0 ? "----------------" : "------------";
    if (now - powerOnAt < 0.75) return "KNIGHTCAT";
    if (which == 0) return now < flashUntil ? flashText : proc.displayPresetName();
    if (now < revFlashUntil) return revFlash;
    if (paramValue (pid::revOn) < 0.5f) return "REVERB OFF";
    return kReverbs[juce::jlimit (0, kNumReverbs - 1, (int) paramValue (pid::revType))].name;
}

void KnightcatEditor::drawLed (juce::Graphics& g, int which)
{
    const float* L = which == 0 ? kLed_pre : kLed_rev;
    const int ncell = (int) L[3];
    const int inner = ncell - 2;
    auto full = ledText (which).toUpperCase();
    if (full.length() > inner)
    {   // long names scroll through the window, pausing at both ends
        const int extra = full.length() - inner;
        const double t = std::fmod (nowSec() - marqueeStart[which], 1.2 + extra * 0.28 + 1.2);
        const int off = t < 1.2 ? 0 : juce::jmin (extra, (int) ((t - 1.2) / 0.28));
        full = full.substring (off, off + inner);
    }
    auto body = full.substring (0, inner);
    if (kcui::ledLightScreen())
    {   // ivory screen face, a little duller when the machine is off
        const float s0 = sc();
        auto w0 = juce::Rectangle<float>::leftTopRightBottom (X (L[4]), Y (L[5]), X (L[6]), Y (L[7]));
        kcui::fillIvoryScreen (g, w0, 1.5f * s0, 0.86f + 0.14f * lamp);
    }
    if (body.isEmpty() && lamp < 0.05f) return;
    const int padl = (inner - body.length()) / 2;
    body = juce::String::repeatedString (" ", padl) + body;
    body = body.paddedRight (' ', inner);
    const juce::String cells = "<" + body + ">";
    std::vector<float> lv ((size_t) ncell, 1.0f);
    lv[0] = juce::jmin (1.0f, 0.75f + arrowBoost[which][0]);
    lv[(size_t) ncell - 1] = juce::jmin (1.0f, 0.75f + arrowBoost[which][1]);
    const float s = sc();
    auto win = juce::Rectangle<float>::leftTopRightBottom (X (L[4]), Y (L[5]), X (L[6]), Y (L[7]));
    g.saveState();
    g.reduceClipRegion (win.toNearestInt());
    if (! kcui::ledLightScreen())
    {
        g.setColour (juce::Colours::black.withAlpha ((which == 0 ? 0.42f : 0.18f) * lamp));   // lit display: the glass reads darker
        g.fillRect (win);
    }
    drawLedText (g, cells, ncell, X (L[0]), Y (L[1]), L[2] * s, lv, lamp);
    g.restoreState();
}

#if KC_PROFILE
double g_kcProfTape = 0.0; int g_kcProfTapeN = 0;
struct KcProfScope { double& acc; double t0 = juce::Time::getMillisecondCounterHiRes(); ~KcProfScope() { acc += juce::Time::getMillisecondCounterHiRes() - t0; } };
#endif
void KnightcatEditor::renderTapeCombo (int which, juce::Image& dst, float tmm, float blurMM)
{
   #if KC_PROFILE
    KcProfScope prof { g_kcProfTape }; ++g_kcProfTapeN;
   #endif
    auto& A = *assets;
    const auto& t = A.tape[which].lv[juce::jlimit (0, 2, tapeLevel)];
    const int tw = t.w;
    if (! dst.isValid() || dst.getWidth() != t.w || dst.getHeight() != t.h) dst = juce::Image (juce::Image::ARGB, t.w, t.h, true);
    const float res = kTapeTexRes;
    const int U = A.texU, V = A.texV;
    // motion blur: the texture is box-blurred along the tape once per speed, then sampled once per pixel
    const int nb = juce::jlimit (1, 64, (int) std::lround (blurMM / res));
    if (std::abs ((float) nb - blurFor) > 0.5f || blurRGB.empty())
    {
        blurFor = (float) nb;
        blurRGB.assign (A.texRGB.size(), 0.0f); blurSpec.assign (A.texSpec.size(), 0.0f);
        const float inv = 1.0f / (float) nb;
        for (int row = 0; row < A.texSides * V; ++row)
        {
            const float* src = &A.texRGB[(size_t) row * (size_t) U * 3]; const float* ss = &A.texSpec[(size_t) row * (size_t) U];
            float* dr = &blurRGB[(size_t) row * (size_t) U * 3]; float* ds = &blurSpec[(size_t) row * (size_t) U];
            float acc[4] {};
            for (int k = 0; k < nb; ++k) { const int u = (U - k) % U; acc[0] += src[u * 3]; acc[1] += src[u * 3 + 1]; acc[2] += src[u * 3 + 2]; acc[3] += ss[u]; }
            for (int u = 0; u < U; ++u)
            {
                dr[u * 3] = acc[0] * inv; dr[u * 3 + 1] = acc[1] * inv; dr[u * 3 + 2] = acc[2] * inv; ds[u] = acc[3] * inv;
                const int add = (u + 1) % U, rem = (u + 1 - nb + U * 4) % U;
                acc[0] += src[add * 3] - src[rem * 3]; acc[1] += src[add * 3 + 1] - src[rem * 3 + 1];
                acc[2] += src[add * 3 + 2] - src[rem * 3 + 2]; acc[3] += ss[add] - ss[rem];
            }
        }
    }
    juce::Image::BitmapData bd (dst, juce::Image::BitmapData::writeOnly);
    const float nU = (float) U;
    const float shift = (tmm - 0.5f * blurMM) / res;
    const uint8_t* lut = A.lin2srgb;
    for (size_t i = 0; i < t.idx.size(); ++i)
    {
        const uint32_t pi = t.idx[i];
        auto* px = reinterpret_cast<juce::PixelARGB*> (bd.getPixelPointer ((int) (pi % (uint32_t) tw), (int) (pi / (uint32_t) tw)));
        const float a = t.alpha[i];
        if (a < 0.002f) { px->setARGB (0, 0, 0, 0); continue; }
        float uu = t.u[i] / res - shift;
        uu -= std::floor (uu / nU) * nU;
        int u0 = (int) uu; if (u0 >= U) u0 = 0;
        const float f = uu - (float) u0;
        const int u1 = u0 + 1 < U ? u0 + 1 : 0;
        const size_t base = ((size_t) t.side[i] * (size_t) V + (size_t) t.v[i]) * (size_t) U;
        const float* c0 = &blurRGB[(base + (size_t) u0) * 3]; const float* c1 = &blurRGB[(base + (size_t) u1) * 3];
        const float sp = blurSpec[base + (size_t) u0] + f * (blurSpec[base + (size_t) u1] - blurSpec[base + (size_t) u0]);
        const float* dl = &t.dl[i * 3]; const float* gl = &t.gl[i * 3];
        const float ia = 1.0f / a;
        const float cr = ((c0[0] + f * (c1[0] - c0[0])) * dl[0] + sp * gl[0]) * ia;
        const float cg = ((c0[1] + f * (c1[1] - c0[1])) * dl[1] + sp * gl[1]) * ia;
        const float cb = ((c0[2] + f * (c1[2] - c0[2])) * dl[2] + sp * gl[2]) * ia;
        auto q = [lut] (float v) { return (int) lut[v <= 0.0f ? 0 : (v >= 1.0f ? 4096 : (int) (v * 4096.0f))]; };
        const int a8 = (int) (a * 255.0f + 0.5f);
        px->setARGB ((juce::uint8) a8, (juce::uint8) ((q (cr) * a8 + 127) / 255), (juce::uint8) ((q (cg) * a8 + 127) / 255), (juce::uint8) ((q (cb) * a8 + 127) / 255));
    }
}

const juce::Image& KnightcatEditor::shadedHead (int j, int k, int combo)
{
    const int key = (j * kHeadSteps + k) * 8 + combo;
    auto it = shadedHeads.find (key);
    if (it != shadedHeads.end()) return it->second;
    auto& A = *assets;
    const int* hb[3] = { kBox_phead0, kBox_phead1, kBox_phead2 };
    juce::Image out = A.heads[j][k].convertedToFormat (juce::Image::ARGB).createCopy();
    const auto& sh = A.tape[combo].shadow;
    {
        juce::Image::BitmapData d (out, juce::Image::BitmapData::readWrite);
        juce::Image::BitmapData m (sh, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < out.getHeight(); ++y)
            for (int x = 0; x < out.getWidth(); ++x)
            {
                const int sx = hb[j][0] + x - kTapeBox[0], sy = hb[j][1] + y - kTapeBox[1];
                if (sx < 0 || sy < 0 || sx >= sh.getWidth() || sy >= sh.getHeight()) continue;
                const float f = 1.0f - (float) *m.getPixelPointer (sx, sy) / 255.0f;
                auto* px = reinterpret_cast<juce::PixelARGB*> (d.getPixelPointer (x, y));
                px->setARGB (px->getAlpha(), (juce::uint8) (px->getRed() * f), (juce::uint8) (px->getGreen() * f), (juce::uint8) (px->getBlue() * f));
            }
    }
    return shadedHeads.emplace (key, out).first->second;
}

int KnightcatEditor::dominantCombo (double now) const
{
    int b = 0;
    for (int j = 0; j < 3; ++j)
        if (headPos (j, now) - kContactFrac > 0.5f * (1.0f - kContactFrac)) b |= 4 >> j;
    return b;
}

void KnightcatEditor::drawTape (juce::Graphics& g)
{
    auto& A = *assets;
    if (! A.ok) return;
    const double now = nowSec();
    float w[3];
    for (int j = 0; j < 3; ++j) w[j] = juce::jlimit (0.0f, 1.0f, (headPos (j, now) - kContactFrac) / (1.0f - kContactFrac));
    int best[2] = { 0, -1 }; float bw[2] = { -1, -1 };
    for (int c = 0; c < 8; ++c)
    {
        const float cw = ((c >> 2) & 1 ? w[0] : 1 - w[0]) * ((c >> 1) & 1 ? w[1] : 1 - w[1]) * (c & 1 ? w[2] : 1 - w[2]);
        if (cw > bw[0]) { bw[1] = bw[0]; best[1] = best[0]; bw[0] = cw; best[0] = c; }
        else if (cw > bw[1]) { bw[1] = cw; best[1] = c; }
    }
    const float blur = shownSpeed * 95.0f / 60.0f;       // mm travelled during half a 30 Hz frame
    const float f = sc() * phys;
    const int lvl = f >= 0.75f ? 0 : (f >= 0.38f ? 1 : 2);
    if (lvl != tapeLevel) { tapeLevel = lvl; tapeImgWhich[0] = tapeImgWhich[1] = -1; }
    const auto T = juce::AffineTransform::scale ((float) (1 << lvl)).translated ((float) (kTapeBox[0] - kViewX), (float) (kTapeBox[1] - kViewY)).scaled (sc());
    const int n = bw[1] > 0.02f ? 2 : 1;
    for (int k = 0; k < n; ++k)
    {
        if (tapeImgWhich[k] != best[k] || std::abs (tapeRendered[k] - tapeMM) > 0.0005)
        {
            tapeRendered[k] = tapeMM;
            if (tapeImgWhich[k] != best[k] && tapeImg[k].isValid()) tapeImg[k].clear (tapeImg[k].getBounds());
            renderTapeCombo (best[k], tapeImg[k], (float) tapeMM, blur);
            tapeImgWhich[k] = best[k];
        }
    }
    lastTapeMM = (float) tapeMM;
    const float tot = bw[0] + (n > 1 ? bw[1] : 0.0f);
    for (int k = 0; k < n; ++k)
    {
        const float op = k == 0 ? 1.0f : bw[1] / juce::jmax (1.0e-4f, tot);
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.setOpacity (op);
        g.drawImageTransformed (tapeImg[k], T, false);
        g.setOpacity (1.0f);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    }
}

#if KC_PROFILE
juce::Rectangle<int> KnightcatEditor::tapeAreaForBench() const
{
    return toScreen (juce::Rectangle<float>::leftTopRightBottom ((float) kTapeBox[0], (float) kTapeBox[1], (float) kTapeBox[2], (float) kTapeBox[3])).getSmallestIntegerContainer();
}
#endif
void KnightcatEditor::paint (juce::Graphics& g)
{
    auto& A = *assets;
    const float s = sc();
    const double now = nowSec();
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);

    // static panel (with the tape's shadow baked in), cached at the screen's physical resolution
    phys = juce::jmax (0.5f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const int dom = dominantCombo (now);
    if (std::abs (baseCacheScale - s * phys) > 1.0e-4f || ! baseCache.isValid())
    {
        baseCache = juce::Image (juce::Image::RGB, juce::jmax (1, (int) std::lround (getWidth() * phys)), juce::jmax (1, (int) std::lround (getHeight() * phys)), false);
        juce::Graphics cg (baseCache);
        cg.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        cg.drawImageTransformed (A.base, juce::AffineTransform::scale ((float) baseCache.getWidth() / (float) A.base.getWidth()));
        baseCacheScale = s * phys;
        bakedShadow = -1;
    }
    if (bakedShadow != dom && A.ok)
    {   // only the tape box is redrawn
        const float f = (float) baseCache.getWidth() / (float) A.base.getWidth();
        juce::Graphics cg (baseCache);
        cg.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        cg.reduceClipRegion (juce::Rectangle<float> ((float) (kTapeBox[0] - kViewX) * f, (float) (kTapeBox[1] - kViewY) * f, (float) (kTapeBox[2] - kTapeBox[0]) * f, (float) (kTapeBox[3] - kTapeBox[1]) * f).getSmallestIntegerContainer());
        cg.drawImageTransformed (A.base, juce::AffineTransform::scale (f));
        cg.setColour (juce::Colours::black);
        cg.drawImageTransformed (A.tape[dom].shadow, juce::AffineTransform::translation ((float) (kTapeBox[0] - kViewX), (float) (kTapeBox[1] - kViewY)).scaled (f), true);
        bakedShadow = dom;
    }
    g.drawImage (baseCache, getLocalBounds().toFloat());

    // lamp + power button
    if (lamp > 0.003f)
    {
        drawCached (g, "lamp", A.lampOn, A.lampOn.getBounds(), (float) kLampBox[0], (float) kLampBox[1], lamp);
    }
    // playback heads (solenoid position) and the S / M / L keys
    const int* hb[3] = { kBox_phead0, kBox_phead1, kBox_phead2 };
    const int* kb[3] = { kBox_key_S, kBox_key_M, kBox_key_L };
    const char* keyIds[3] = { pid::headS, pid::headM, pid::headL };
    for (int j = 0; j < 3; ++j)
    {
        const float hp = headPos (j, now);
        const std::string hn = "head" + std::to_string (j);
        // lifted -> dropped: 9 Blender renders of the head at real in-between positions;
        // neighbouring renders differ by ~3 px, so the blend between them shows no ghost image
        const float fpos = juce::jlimit (0.0f, 1.0f, hp) * (float) (kHeadSteps - 1);
        const int i0 = juce::jlimit (0, kHeadSteps - 1, (int) std::floor (fpos)), i1 = juce::jmin (kHeadSteps - 1, i0 + 1);
        const float fr = fpos - (float) i0;
        const std::string cs = "_" + std::to_string (dom);
        { const auto& im = shadedHead (j, i0, dom); drawCached (g, hn + "s" + std::to_string (i0) + cs, im, im.getBounds(), (float) hb[j][0], (float) hb[j][1]); }
        if (fr > 0.02f && i1 != i0) { const auto& im = shadedHead (j, i1, dom); drawCached (g, hn + "s" + std::to_string (i1) + cs, im, im.getBounds(), (float) hb[j][0], (float) hb[j][1], fr); }
        const int ks = paramValue (keyIds[j]) > 0.5f ? 1 : 0;
        drawCached (g, "key" + std::to_string (j) + std::to_string (ks), A.keys[j][ks], A.keys[j][ks].getBounds(), (float) kb[j][0], (float) kb[j][1]);
    }
    // knobs: the whole knurled body turns with the pointer
    for (auto& k : knobs)
    {
        const int* F = k.type == 0 ? kKnobFrame_main : (k.type == 1 ? kKnobFrame_speed : (k.type == 2 ? kKnobFrame_rev : kKnobFrame_pitch));
        const auto& img = A.knob[k.type];
        const float period = 360.0f / 64.0f;
        float ph = std::fmod (k.shown, period); if (ph < 0) ph += period;
        const float fpos = ph / period * (float) F[4];
        const int i0 = (int) fpos % F[4], i1 = (i0 + 1) % F[4];
        const float fr = fpos - std::floor (fpos);
        const float x0 = k.cx - (float) F[2] * 0.5f, y0 = k.cy - (float) F[3] * 0.5f;
        const std::string kn = "knob" + std::to_string (k.type) + "_";
        drawCached (g, kn + std::to_string (i0), img, { i0 * F[2], 0, F[2], F[3] }, x0, y0);
        if (fr > 0.01f) drawCached (g, kn + std::to_string (i1), img, { i1 * F[2], 0, F[2], F[3] }, x0, y0, fr);
        // the cap with its engraved, paint-filled tick (rendered in Blender at every 2 degrees)
        {
            const auto& cimg = A.cap[k.type];
            const int cw = F[2], ch = F[3];
            const float fp = juce::jlimit (0.0f, (float) (kCapFrames - 1), (k.shown - (float) kCapFirstDeg) / (float) kCapStepDeg);
            const int c0 = juce::jlimit (0, kCapFrames - 1, (int) std::floor (fp)), c1 = juce::jmin (kCapFrames - 1, c0 + 1);
            const float cf = fp - (float) c0;
            auto cell = [&] (int n) { return juce::Rectangle<int> ((n % kCapCols) * cw, (n / kCapCols) * ch, cw, ch); };
            const std::string cn = "cap" + std::to_string (k.type) + "_";
            drawCached (g, cn + std::to_string (c0), cimg, cell (c0), x0, y0);
            if (cf > 0.02f && c1 != c0) drawCached (g, cn + std::to_string (c1), cimg, cell (c1), x0, y0, cf);
        }
    }
    // rotating rollers, capstan and pinch roller follow the tape
    {
        const int* RB[4] = { kRot_roller_top, kRot_roller_bot, kRot_capstan, kRot_pinch };
        const float RR[4] = { kRotR_roller_top, kRotR_roller_bot, kRotR_capstan, -kRotR_pinch };
        const float SPAN[4] = { kRotSpan_roller_top, kRotSpan_roller_bot, kRotSpan_capstan, kRotSpan_pinch };
        for (int r = 0; r < 4; ++r)
        {
            const int N = RB[r][4];
            const float step = SPAN[r] / (float) N;
            const std::string rn = "rot" + std::to_string (r) + "_";
            auto frameAt = [&] (double ang) { float f = std::fmod ((float) (ang / step), (float) N); if (f < 0) f += (float) N; return f; };
            const double ang = tapeMM / RR[r];
            // motion blur: average the frames the part sweeps through during one 30 Hz frame,
            // so a fast-spinning roller reads as a turning wheel instead of strobing dots
            const float sweep = std::abs (shownSpeed) * 95.0f / 30.0f / RR[r];      // signed radians per frame
            const int K = juce::jlimit (1, 16, (int) std::ceil (std::abs (sweep) / step) + 1);
            if (K <= 2)
            {
                const float f = frameAt (ang);
                const int i0 = (int) f % N, i1 = (i0 + 1) % N; const float fr = f - std::floor (f);
                drawCached (g, rn + std::to_string (i0), A.rot[r], { i0 * RB[r][2], 0, RB[r][2], RB[r][3] }, (float) RB[r][0], (float) RB[r][1]);
                if (fr > 0.01f) drawCached (g, rn + std::to_string (i1), A.rot[r], { i1 * RB[r][2], 0, RB[r][2], RB[r][3] }, (float) RB[r][0], (float) RB[r][1], fr);
            }
            else
            {
                for (int k = 0; k < K; ++k)
                {
                    const int i = juce::roundToInt (frameAt (ang - (double) sweep * k / (K - 1))) % N;
                    drawCached (g, rn + std::to_string (i), A.rot[r], { i * RB[r][2], 0, RB[r][2], RB[r][3] }, (float) RB[r][0], (float) RB[r][1], 1.0f / (float) (k + 1));
                }
            }
        }
    }
    if (g.clipRegionIntersects (toScreen (juce::Rectangle<float>::leftTopRightBottom ((float) kTapeBox[0], (float) kTapeBox[1], (float) kTapeBox[2], (float) kTapeBox[3])).getSmallestIntegerContainer()))
        drawTape (g);
    drawLed (g, 0);
    drawLed (g, 1);
    // dust and grime on the display glass (on top of the LED text, power on or off)
    for (int w = 0; w < 2; ++w)
    {
        const float* L = w == 0 ? kLed_pre : kLed_rev;
        drawCached (g, "ledgrime" + std::to_string (w), A.ledGrime[w], A.ledGrime[w].getBounds(), std::floor (L[4]), std::floor (L[5]));
    }

    // PITCH: a small LED display just above the dial while it is moved
    if (pitchAlpha > 0.003f)
    {
        const auto r = pitchReadoutRect();
        const float rs = s * 2.3f, pitch = kMenuPitch * s * 0.95f, pad = 2.5f * pitch;
        g.beginTransparencyLayer (pitchAlpha);
        drawLedPanel (g, r, rs * 0.8f);
        const auto t = pitchText();
        drawLedText (g, t, t.length(), r.getX() + pad, r.getY() + pad, pitch, std::vector<float> ((size_t) t.length(), 1.0f));
        g.endTransparencyLayer();
    }

    // size readout while resizing (fades out 4 s after release)
    if (readoutAlpha > 0.003f)
    {
        const float rs = s * 2.3f, pitch = kMenuPitch * s;
        auto r = juce::Rectangle<float> ((5 * 6 - 1) * pitch + 14 * rs, 7 * pitch + 14 * rs);
        r.setPosition ((float) getWidth() - r.getWidth() - 34.0f * rs, (float) getHeight() - r.getHeight() - 12.0f * rs);
        g.beginTransparencyLayer (readoutAlpha);
        drawLedPanel (g, r, rs);
        const juce::String t = juce::String (juce::roundToInt ((float) getWidth() / kRefW * 100.0f)) + "%";
        drawLedText (g, t.paddedLeft (' ', 5), 5, r.getX() + 7 * rs, r.getY() + 7 * rs, pitch, std::vector<float> (5, 1.0f));
        g.endTransparencyLayer();
    }
}

juce::String KnightcatEditor::pitchText() const
{
    const int st = juce::roundToInt (paramValue (pid::pitch));
    return st == 0 ? juce::String ("0 ST") : juce::String (st > 0 ? "+" : "-") + juce::String (std::abs (st)) + " ST";
}

juce::Rectangle<float> KnightcatEditor::pitchReadoutRect (int chars) const
{   // the LED glass hugs the readout: a couple of dots of margin round the text
    const float s = sc(), pitch = kMenuPitch * s * 0.95f, pad = 2.5f * pitch;
    if (chars <= 0) chars = pitchText().length();
    const float w = (chars * 6 - 1) * pitch + 2 * pad, h = 7 * pitch + 2 * pad;
    const auto c = toScreen (3196.0f, 1079.0f);                 // just above the PITCH dial, clear of the tape guide
    return { c.x - 0.5f * w, c.y - 0.5f * h, w, h };
}

void KnightcatEditor::toggleMenu (int which)
{
    const float s = sc();
    const float* L = which == 0 ? kLed_pre : kLed_rev;
    auto& m = which == 0 ? static_cast<LedMenu&> (presetMenu) : static_cast<LedMenu&> (reverbMenu);
    const bool open = ! m.isVisible();
    closeMenus();
    if (! open) return;
    if (which == 0)
    {
        const int cat = proc.userPresetName.isNotEmpty() ? 4 : kFactoryPresets[proc.currentProgram.load()].category;
        presetMenu.openAt (cat);
    }
    else reverbMenu.showCurrent();
    const auto sz = m.preferredSize();
    const float cx = X (0.5f * (L[4] + L[6]));
    float x = juce::jlimit (4.0f, (float) (getWidth() - sz.x - 4), cx - (float) sz.x * 0.5f);
    float y = which == 0 ? Y (L[7]) + 6.0f * s : Y (L[5]) - 6.0f * s - (float) sz.y;
    y = juce::jlimit (4.0f, (float) (getHeight() - sz.y - 4), y);
    m.setBounds ((int) x, (int) y, sz.x, sz.y);
    m.setVisible (true);
    m.toFront (true);
}

void KnightcatEditor::mouseDown (const juce::MouseEvent& e)
{
    const float s = sc();
    const auto p = e.position / s + juce::Point<float> ((float) kViewX, (float) kViewY);     // design px
    for (int which = 0; which < 2; ++which)
    {
        const float* L = which == 0 ? kLed_pre : kLed_rev;
        auto win = juce::Rectangle<float>::leftTopRightBottom (L[4], L[5], L[6], L[7]).expanded (6.0f, 10.0f);
        if (! win.contains (p)) continue;
        if (paramValue (pid::power) < 0.5f) return;
        const float cellW = 6.0f * L[2];
        const int side = p.x < L[0] + 1.5f * cellW ? 0 : (p.x > L[0] + (L[3] - 1.5f) * cellW ? 1 : -1);
        if (side >= 0)
        {
            arrowBoost[which][side] = 1.4f;
            if (which == 0)
            {
                int cur = proc.currentProgram.load();
                cur = (cur + (side == 0 ? -1 : 1) + kNumFactoryPresets) % kNumFactoryPresets;
                proc.setCurrentProgram (cur);
                proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withProgramChanged (true));
            }
            else
            {
                int cur = (int) paramValue (pid::revType);
                cur = (cur + (side == 0 ? -1 : 1) + kNumReverbs) % kNumReverbs;
                setParam (pid::revType, (float) cur);
            }
            repaintDesign (win);
            return;
        }
        // centre of a screen: open / close its menu
        toggleMenu (which);
        return;
    }
    closeMenus();
}

void KnightcatEditor::mouseUp (const juce::MouseEvent&) {}

// Is the plugin window open? (closed or minimised windows rest). Only checks that the host and the system
// always report correctly; a window covered by other windows is not drawn by macOS anyway.
bool KnightcatEditor::isOnScreenNow() const
{
    if (! isShowing()) return false;
    auto* peer = getPeer();
    return peer != nullptr && ! peer->isMinimised();
}

void KnightcatEditor::visibilityChanged()       { if (animPaused && isOnScreenNow()) timerCallback(); }
void KnightcatEditor::parentHierarchyChanged()  { if (animPaused && isOnScreenNow()) timerCallback(); }

void KnightcatEditor::timerCallback()
{
    // off screen: check ten times a second, draw nothing; back on screen: full speed at once
    if (! isOnScreenNow())
    {
        if (! animPaused) { animPaused = true; startTimerHz (10); }
        lastTick = 0.0;
        return;
    }
    if (animPaused)
    {
        animPaused = false;
        startTimerHz (30);
        repaint();
    }
    const double now = nowSec();
    const float dt = (float) juce::jlimit (0.0, 0.1, lastTick > 0.0 ? now - lastTick : 0.016);
    lastTick = now;

    // power, boot screens, lamp
    const bool pw = paramValue (pid::power) > 0.5f;
    if (pw != powerWas) { powerWas = pw; if (pw) powerOnAt = now; repaintDesign ({ 0, 0, (float) kDesignW, (float) kDesignH }); }
    const float lt = pw ? 1.0f : 0.0f;
    if (std::abs (lamp - lt) > 0.002f)
    {
        lamp += (lt - lamp) * (1.0f - std::exp (-dt / 0.05f));
        if (std::abs (lamp - lt) < 0.003f) lamp = lt;
        repaintDesign (juce::Rectangle<float>::leftTopRightBottom ((float) kLampBox[0], (float) kLampBox[1], (float) kLampBox[2], (float) kLampBox[3]));
        repaintDesign (juce::Rectangle<float>::leftTopRightBottom (kLed_pre[4], kLed_pre[5], kLed_pre[6], kLed_pre[7]).expanded (8));
        repaintDesign (juce::Rectangle<float>::leftTopRightBottom (kLed_rev[4], kLed_rev[5], kLed_rev[6], kLed_rev[7]).expanded (8));
    }

    // heads follow their key and the power
    const char* keyIds[3] = { pid::headS, pid::headM, pid::headL };
    const int* hb[3] = { kBox_phead0, kBox_phead1, kBox_phead2 };
    const int* kb[3] = { kBox_key_S, kBox_key_M, kBox_key_L };
    bool headsMoving = false;
    for (int j = 0; j < 3; ++j)
    {
        const bool e = pw && paramValue (keyIds[j]) > 0.5f;
        if (e != energised[j]) { energised[j] = e; energisedAt[j] = now; everChanged[j] = true;
                                 repaintDesign (juce::Rectangle<float>::leftTopRightBottom ((float) kb[j][0], (float) kb[j][1], (float) kb[j][2], (float) kb[j][3])); }
        if (now - energisedAt[j] < 0.45)
        {
            headsMoving = true;
            repaintDesign (juce::Rectangle<float>::leftTopRightBottom ((float) hb[j][0], (float) hb[j][1], (float) hb[j][2], (float) hb[j][3]));
        }
    }
    for (int j = 0; j < 3; ++j)   // keys can also change from the host while power is off
    {
        const bool k = paramValue (keyIds[j]) > 0.5f;
        if (k != lastKey[j]) { lastKey[j] = k; repaintDesign (juce::Rectangle<float>::leftTopRightBottom ((float) kb[j][0], (float) kb[j][1], (float) kb[j][2], (float) kb[j][3])); }
    }

    // tape position: follows the audio engine; when the host is not running audio, keep the tape moving visually
    const double posM = proc.echo.uiTapePos.load();
    const float spdParam = paramValue (pid::speed);
    visSpin += ((pw ? 1.0 : 0.0) - visSpin) * (1.0 - std::exp (-dt / (pw ? 0.35 : 0.7)));
    if (posM != lastPosM) { lastPosM = posM; lastPosTime = now; shownSpeed = proc.echo.uiSpeed.load(); }
    else if (now - lastPosTime > 0.15)
    {
        visOffset += visSpin * spdParam * 0.095 * dt;
        shownSpeed = (float) (visSpin * spdParam);
    }
    const double newMM = (lastPosM + visOffset) * 1000.0;
    const bool tapeMoved = std::abs (newMM - tapeMM) > 0.01;
    tapeMM = newMM;
    if (tapeMoved || headsMoving)
    {
        if (headsMoving)
            repaintDesign (juce::Rectangle<float>::leftTopRightBottom ((float) kTapeBox[0], (float) kTapeBox[1], (float) kTapeBox[2], (float) kTapeBox[3]));
        else
            for (auto& t : assets->tapeTiles) repaintDesign (t.toFloat());
        const int* RB[4] = { kRot_roller_top, kRot_roller_bot, kRot_capstan, kRot_pinch };
        for (auto* r : RB) repaintDesign ({ (float) r[0], (float) r[1], (float) r[2], (float) r[3] });
    }

    // knobs ease to their values (presets turn them smoothly)
    const float ease = 1.0f - std::exp (-dt / 0.075f);
    for (auto& k : knobs)
    {
        k.target = angleFor (k);
        if (std::abs (k.target - k.shown) > 0.02f)
        {
            k.shown += (k.target - k.shown) * (k.slider->isMouseButtonDown() ? 1.0f : ease);
            if (std::abs (k.target - k.shown) < 0.02f) k.shown = k.target;
            const float r = 46.0f * k.ks * 2.298f;
            repaintDesign ({ k.cx - r, k.cy - r, 2 * r, 2 * r });
        }
    }

    // LED screens
    for (int w = 0; w < 2; ++w)
    {
        for (auto& b : arrowBoost[w]) if (b > 0.0f) b = juce::jmax (0.0f, b - dt * 4.0f);
        const auto raw = ledText (w);
        if (raw != lastRaw[w]) { lastRaw[w] = raw; marqueeStart[w] = now; }
        const float* LL = w == 0 ? kLed_pre : kLed_rev;
        const bool scrolling = raw.length() > (int) LL[3] - 2;
        const auto t = raw + juce::String (arrowBoost[w][0], 2) + juce::String (arrowBoost[w][1], 2) + (scrolling ? juce::String ((int) ((now - marqueeStart[w]) / 0.28)) : juce::String());
        if (t != lastLed[w])
        {
            lastLed[w] = t;
            const float* L = w == 0 ? kLed_pre : kLed_rev;
            repaintDesign (juce::Rectangle<float>::leftTopRightBottom (L[4], L[5], L[6], L[7]).expanded (8));
        }
    }
    if (proc.presetChangeCounter.load() != lastPresetCounter)
    {
        lastPresetCounter = proc.presetChangeCounter.load();
        if (presetMenu.isVisible()) presetMenu.repaint();
    }
    if (presetMenu.isVisible() && presetMenu.naming) presetMenu.repaint();
    if (reverbMenu.isVisible()) reverbMenu.repaint();

    // PITCH display: stays while the dial is held or moving, then fades
    {
        bool held = false;
        for (auto& k : knobs) if (k.type == 3 && k.slider != nullptr && k.slider->isMouseButtonDown()) held = true;
        if (held) pitchShowUntil = now + 1.6;
        const float pa = (float) juce::jlimit (0.0, 1.0, (pitchShowUntil - now) / 0.4);
        if (std::abs (pa - pitchAlpha) > 0.002f || held || (pa == 0.0f && pitchAlpha > 0.0f))
        {
            pitchAlpha = pa;
            repaint (pitchReadoutRect (6).expanded (12.0f * sc() * 2.3f + 4.0f).getSmallestIntegerContainer());
        }
    }
    // resize readout
    const float ra = grip->dragging ? 1.0f : (float) juce::jlimit (0.0, 1.0, (readoutUntil - now) / 0.4);
    if (std::abs (ra - readoutAlpha) > 0.002f || grip->dragging)
    {
        readoutAlpha = ra;
        repaint (getLocalBounds().removeFromBottom (juce::jmax (40, getHeight() / 8)).removeFromRight (juce::jmax (120, getWidth() / 6)));
    }
}
