#pragma once

// audio-plugins#431: pictures on the switches, tactile knobs and the equaliser band colours. Layout and sound are unchanged.
// Included by DeskPluginTests.cpp after the other editor tests.
class AnalogDeskPolish431Tests final : public juce::UnitTest
{
public:
    AnalogDeskPolish431Tests() : juce::UnitTest ("Button pictures, tactile knobs and band colours (audio-plugins#431)", "AnalogDeskPlugin") {}

    void runTest() override
    {
        using Icon = Songsmith::UI::ButtonIcon;
        const auto iconOf = [] (juce::Component& c) { return Songsmith::UI::getButtonIcon (c); };

        beginTest ("Every switch the ticket names has its picture, and the label stays");
        {
            SongsmithAnalogDeskProcessor p;
            SongsmithAnalogDeskEditor e (p);
            const std::pair<const char*, Icon> want[] = {
                { Desk::gateOnId, Icon::gate }, { Desk::gateExpanderId, Icon::expander }, { Desk::compFastAttackId, Icon::fastAttack },
                { Desk::gateFastAttackId, Icon::fastAttack }, { Desk::compKneeId, Icon::softKnee }, { Desk::afterEqId, Icon::afterEqualiser },
                { Desk::eqOnId, Icon::power }, { Desk::dynamicsOnId, Icon::power }, { Desk::lfBellId, Icon::bell }, { Desk::hfBellId, Icon::bell } };
            for (const auto& [id, icon] : want)
            {
                auto* b = e.getToggleButton (id);
                expect (b != nullptr, juce::String (id) + " exists");
                if (b == nullptr)
                    continue;
                expect (iconOf (*b) == icon, juce::String (id) + " has the right picture");
                expect (static_cast<juce::TextButton*> (b)->getButtonText().isNotEmpty() && b->getTitle().isNotEmpty(), juce::String (id) + " keeps its label and name");
            }
            expect (iconOf (e.getBypassButton()) == Icon::bypass, "Bypass has its picture");
            expectEquals (e.getBypassButton().getButtonText(), juce::String ("Bypass"));
            expect (iconOf (e.getOutputPanel().getAutoGain()) == Icon::autoGain, "Auto Gain has its picture");
            expectEquals (e.getOutputPanel().getAutoGain().getButtonText(), juce::String ("Auto Gain"));
        }

        beginTest ("Nothing is clipped: the picture and the whole label fit inside every switch, at the usual size or the 12 px one");
        {
            SongsmithAnalogDeskProcessor p;
            SongsmithAnalogDeskEditor e (p);
            Desk::UI::LookAndFeel lf;
            std::vector<juce::TextButton*> buttons;
            for (auto* b : e.getToggles())
                buttons.push_back (static_cast<juce::TextButton*> (b));
            buttons.push_back (static_cast<juce::TextButton*> (&e.getBypassButton()));
            buttons.push_back (static_cast<juce::TextButton*> (&e.getOutputPanel().getAutoGain()));
            int checked = 0;
            for (auto* b : buttons)
            {
                if (iconOf (*b) == Icon::none)
                    continue;
                ++checked;
                const auto layout = lf.iconLayoutFor (*b);
                expect (layout.fits, b->getButtonText() + " fits beside its picture");
                expect (layout.font.getHeight() >= 12.0f, "and is never smaller than 12 px");
                expect (layout.groupWidth + 2.0f * Desk::UI::LookAndFeel::sidePadding <= (float) b->getWidth() + 0.01f);
            }
            expect (checked >= 12, "every switch with a picture was checked");

            // The widest label, After Equaliser, sits in the Compressor column, inside the module and apart from its neighbours.
            auto& after = *e.getToggleButton (Desk::afterEqId);
            auto& knee = *e.getToggleButton (Desk::compKneeId);
            const auto dynamics = e.getModuleBounds (1);
            expect (after.getX() == knee.getX() && after.getBounds().getRight() <= dynamics.getRight() - 4, "its column stays inside the Dynamics module");
            expect (! after.getBounds().intersects (knee.getBounds()), "and apart from Soft Knee");
        }

        beginTest ("The equaliser knobs carry their band's colour on the rim, the others stay neutral, and no value moved");
        {
            SongsmithAnalogDeskProcessor p;
            const float before = p.apvts.getRawParameterValue (Desk::lfGainId)->load();
            SongsmithAnalogDeskEditor e (p);
            int bandKnobs = 0, other = 0;
            for (auto* k : e.getKnobs())
                ((bool) k->slider.getProperties().getWithDefault (Desk::UI::LookAndFeel::bandRimProperty, false) ? bandKnobs : other)++;
            expectEquals (bandKnobs, 10, "Gain and Frequency for four bands, and Q for the two middle ones");
            expect (other > 0, "the other knobs are not tinted");
            const auto low = e.findKnob ("lf_gain")->getAccent(), lowMid = e.findKnob ("lmf_gain")->getAccent(),
                       highMid = e.findKnob ("hmf_gain")->getAccent(), high = e.findKnob ("hf_gain")->getAccent();
            expect (low != lowMid && lowMid != highMid && highMid != high && low != high, "four colours");
            expect (e.findKnob ("lf_frequency")->getAccent() == low && e.findKnob ("lmf_q")->getAccent() == lowMid, "each band's Frequency and Q match its Gain");
            expectEquals (p.apvts.getRawParameterValue (Desk::lfGainId)->load(), before, "the editor changed nothing");
            expectWithinAbsoluteError (p.apvts.getRawParameterValue (Desk::lfGainId)->load(), 0.0f, 0.001f, "and this gain is neutral, yet the knob still shows its colour on the rim");
        }

        beginTest ("The tactile detail draws: the cap differs from the plain one, and the band ring shows at neutral gain");
        {
            Desk::UI::LookAndFeel lf;
            juce::Slider plain, band;
            plain.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            band.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            band.getProperties().set (Desk::UI::LookAndFeel::bandRimProperty, true);
            band.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xffe3665a));
            const auto draw = [&] (juce::Slider& s, bool plainCap)
            {
                juce::Image img (juce::Image::ARGB, 80, 80, true);
                juce::Graphics g (img);
                if (plainCap)
                    lf.Songsmith::UI::LookAndFeelBase::drawKnobCap (g, { 4.0f, 4.0f, 72.0f, 72.0f }, s);
                else
                    lf.drawKnobCap (g, { 4.0f, 4.0f, 72.0f, 72.0f }, s);
                return img;
            };
            const auto differs = [] (const juce::Image& a, const juce::Image& b)
            {
                int n = 0;
                for (int y = 0; y < a.getHeight(); ++y)
                    for (int x = 0; x < a.getWidth(); ++x)
                        if (a.getPixelAt (x, y) != b.getPixelAt (x, y))
                            ++n;
                return n;
            };
            // audio-plugins#447: the finish is the suite's shared one, drawn by the base class, so the Desk's cap is the same as everyone's.
            expectEquals (differs (draw (plain, true), draw (plain, false)), 0, "the Desk's cap is the suite's shared one");
            {
                juce::Image blank (juce::Image::ARGB, 80, 80, true);
                const juce::Colour grey (0xff808080);
                {
                    juce::Graphics g (blank);
                    g.fillAll (grey);
                    Songsmith::UI::LookAndFeelBase::drawKnobFinish (g, { 4.0f, 4.0f, 72.0f, 72.0f });
                }
                int drawn = 0;
                for (int y = 0; y < 80; ++y)
                    for (int x = 0; x < 80; ++x)
                        if (blank.getPixelAt (x, y) != grey)
                            ++drawn;
                expect (drawn > 300, "fine machining and a knurled rim are drawn");
            }
            expect (differs (draw (plain, false), draw (band, false)) > 300, "the band's colour is drawn on top");
            const auto img = draw (band, false);
            int redness = -255;   // the most red anywhere down the top of the cap, where the ring and the rim are
            for (int y = 4; y < 16; ++y)
                redness = juce::jmax (redness, (int) img.getPixelAt (40, y).getRed() - (int) img.getPixelAt (40, y).getBlue());
            expect (redness > 40, "and it is the band's red");
        }
    }
};
static AnalogDeskPolish431Tests analogDeskPolish431Tests;
