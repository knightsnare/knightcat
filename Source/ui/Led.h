#pragma once
// Red 5x7 dot-matrix LED drawing (screens, menus, resize readout)
#include <juce_gui_basics/juce_gui_basics.h>

namespace kcui
{
inline const char* glyph (char c)
{
    switch (c)
    {
        case '!': return "00100001000010000100001000000000100";
        case '#': return "01010010101111101010111110101001010";
        case '%': return "11001110100001000100010000101110011";
        case '&': return "01100100101010001000101011001001101";
        case '\'': return "00100001000100000000000000000000000";
        case '*': return "00000001001010101110101010010000000";
        case '+': return "00000001000010011111001000010000000";
        case '-': return "00000000000000011111000000000000000";
        case '.': return "00000000000000000000000000110001100";
        case '/': return "00001000100001000100010000100010000";
        case '0': return "01110100011001110101110011000101110";
        case '1': return "00100011000010000100001000010001110";
        case '2': return "01110100010000100010001000100011111";
        case '3': return "11111000100010000010000011000101110";
        case '4': return "00010001100101010010111110001000010";
        case '5': return "11111100001111000001000011000101110";
        case '6': return "00110010001000011110100011000101110";
        case '7': return "11111000010001000100010000100001000";
        case '8': return "01110100011000101110100011000101110";
        case '9': return "01110100011000101111000010001001100";
        case ':': return "00000011000110000000011000110000000";
        case '<': return "00010001100111011110011100011000010";
        case '>': return "01000011000111001111011100110001000";
        case '?': return "01110100010000100010001000000000100";
        case 'A': return "01110100011000111111100011000110001";
        case 'B': return "11110100011000111110100011000111110";
        case 'C': return "01110100011000010000100001000101110";
        case 'D': return "11100100101000110001100011001011100";
        case 'E': return "11111100001000011110100001000011111";
        case 'F': return "11111100001000011110100001000010000";
        case 'G': return "01110100011000010111100011000101111";
        case 'H': return "10001100011000111111100011000110001";
        case 'I': return "01110001000010000100001000010001110";
        case 'J': return "00111000100001000010000101001001100";
        case 'K': return "10001100101010011000101001001010001";
        case 'L': return "10000100001000010000100001000011111";
        case 'M': return "10001110111010110101100011000110001";
        case 'N': return "10001100011100110101100111000110001";
        case 'O': return "01110100011000110001100011000101110";
        case 'P': return "11110100011000111110100001000010000";
        case 'Q': return "01110100011000110001101011001001101";
        case 'R': return "11110100011000111110101001001010001";
        case 'S': return "01111100001000001110000010000111110";
        case 'T': return "11111001000010000100001000010000100";
        case 'U': return "10001100011000110001100011000101110";
        case 'V': return "10001100011000110001100010101000100";
        case 'W': return "10001100011000110101101011010101010";
        case 'X': return "10001100010101000100010101000110001";
        case 'Y': return "10001100011000101010001000010000100";
        case 'Z': return "11111000010001000100010001000011111";
        case '_': return "00000000000000000000000000000011111";
        case '|': return "00100001000010000100001000010000100";
        default:  return "00000000000000000000000000000000000";
    }
}

// display look: 0 = red on black glass, 1 = ivory on black glass, 2 = red on an ivory screen
static constexpr int kLedMode = 0;
inline juce::Colour ledAccent()   { return kLedMode == 1 ? juce::Colour (255, 240, 205) : (kLedMode == 2 ? juce::Colour (190, 26, 16) : juce::Colour (255, 46, 22)); }
inline juce::Colour ledAccentHi() { return kLedMode == 1 ? juce::Colour (255, 246, 222) : (kLedMode == 2 ? juce::Colour (205, 34, 20) : juce::Colour (255, 60, 30)); }
inline bool ledLightScreen() { return kLedMode == 2; }

struct LedStyle
{
    juce::Colour lit   = kLedMode == 1 ? juce::Colour (255, 240, 205) : (kLedMode == 2 ? juce::Colour (196, 28, 18) : juce::Colour (255, 46, 22));
    juce::Colour glow  = kLedMode == 1 ? juce::Colour (255, 226, 170) : (kLedMode == 2 ? juce::Colour (225, 50, 30) : juce::Colour (255, 28, 8));
    juce::Colour unlit = kLedMode == 1 ? juce::Colour (72, 64, 50)    : (kLedMode == 2 ? juce::Colour (150, 118, 92) : juce::Colour (70, 10, 6));
    float glowAlpha = kLedMode == 2 ? 0.07f : 0.13f;
    float unlitAlpha = kLedMode == 2 ? 0.13f : 0.16f;
};

// ivory screen face (used behind the text when the look is red-on-ivory)
inline void fillIvoryScreen (juce::Graphics& g, juce::Rectangle<float> r, float corner, float light = 1.0f)
{
    juce::ColourGradient face (juce::Colour (240, 232, 210).withMultipliedBrightness (light), r.getX(), r.getY(),
                               juce::Colour (214, 204, 178).withMultipliedBrightness (light), r.getX(), r.getBottom(), false);
    g.setGradientFill (face);
    g.fillRoundedRectangle (r, corner);
    // a little depth: shade just under the top edge of the window
    juce::ColourGradient sh (juce::Colours::black.withAlpha (0.22f), r.getX(), r.getY(), juce::Colours::transparentBlack, r.getX(), r.getY() + juce::jmin (r.getHeight() * 0.35f, 10.0f * corner + 6.0f), false);
    g.setGradientFill (sh);
    g.fillRoundedRectangle (r, corner);
}

// draw one line of LED text; x,y = centre of the first dot (screen px); pitch in screen px.
// levels: brightness per character (0..1). Returns nothing; draws unlit dots too.
inline void drawLedText (juce::Graphics& g, const juce::String& text, int cells, float x, float y, float pitch,
                         const std::vector<float>& levels, float master = 1.0f, bool drawUnlit = true)
{
    LedStyle st;
    const float r = pitch * 0.43f;
    for (int ci = 0; ci < cells; ++ci)
    {
        const char ch = ci < text.length() ? (char) juce::CharacterFunctions::toUpperCase (text[ci]) : ' ';
        const char* gl = glyph (ch);
        const float lv = juce::jlimit (0.0f, 1.0f, (ci < (int) levels.size() ? levels[(size_t) ci] : 1.0f) * master);
        for (int row = 0; row < 7; ++row)
            for (int col = 0; col < 5; ++col)
            {
                const float px = x + (float) (ci * 6 + col) * pitch, py = y + (float) row * pitch;
                const bool on = gl[row * 5 + col] == '1' && lv > 0.001f;
                if (on)
                {
                    g.setColour (st.glow.withAlpha (st.glowAlpha * lv));
                    g.fillEllipse (px - r * 2.0f, py - r * 2.0f, r * 4.0f, r * 4.0f);
                    g.setColour (st.lit.withMultipliedBrightness (0.35f + 0.65f * lv).withAlpha (0.55f + 0.45f * lv));
                    g.fillEllipse (px - r, py - r, 2 * r, 2 * r);
                }
                else if (drawUnlit)
                {
                    g.setColour (st.unlit.withAlpha (st.unlitAlpha));
                    g.fillEllipse (px - r, py - r, 2 * r, 2 * r);
                }
            }
    }
}

// smoked-glass LED panel with a thin aluminium bezel (menus, readout)
inline void drawLedPanel (juce::Graphics& g, juce::Rectangle<float> r, float scale)
{
    const float bz = 3.0f * scale;
    auto outer = r.expanded (bz);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (outer.translated (2.0f * scale, 5.0f * scale).expanded (2.0f * scale), 5.0f * scale);
    juce::ColourGradient alu (juce::Colour (200, 200, 204), outer.getX(), outer.getY(), juce::Colour (120, 120, 126), outer.getX(), outer.getBottom(), false);
    g.setGradientFill (alu);
    g.fillRoundedRectangle (outer, 4.0f * scale);
    if (ledLightScreen()) fillIvoryScreen (g, r, 2.0f * scale);
    else
    {
        juce::ColourGradient glass (kLedMode == 1 ? juce::Colour (19, 18, 16) : juce::Colour (24, 14, 14), r.getX(), r.getY(), kLedMode == 1 ? juce::Colour (6, 6, 5) : juce::Colour (8, 4, 4), r.getX(), r.getBottom(), false);
        g.setGradientFill (glass);
        g.fillRoundedRectangle (r, 2.0f * scale);
    }
    g.setColour (juce::Colours::white.withAlpha (0.035f));
    g.fillRoundedRectangle (r.withHeight (r.getHeight() * 0.18f), 2.0f * scale);
}
} // namespace kcui
