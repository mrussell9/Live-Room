#include "MainComponent.h"
#include "BinaryData.h"

/*  CREDITS (Design/03-stage.md P10): the outside works in Live Room's pictures, their makers and licences, read from
    Assets/credits.json (built into the app). Since the rendered rooms went (owner, 2026-12-18) that is only the typeface
    on the built-in amp's pictures; the software notices follow.
    A window of its own, 520 x 560, taller if wanted; not modal; Escape or Cmd W closes it. Links open in the browser.
    Text is copied with Cmd C (all of it, as plain text): JUCE has no selectable text with links in it.
*/
namespace
{
const String intro = "Live Room's pictures of amps and pedals use this free typeface. Thank you to the people who made it.";
const String closing = "Everything else in the pictures was made for Live Room.";

class CreditsContent final : public Component
{
public:
    CreditsContent()
    {
        setWantsKeyboardFocus (true);
        const auto json = JSON::parse (String::createStringFromData (BinaryData::credits_json, BinaryData::credits_jsonSize));
        y = 16;
        addText (intro, ui::body(), ui::text2, 36);
        y += 8;

        for (auto [key, title] : { std::pair<const char*, const char*> { "pictures", "Pictures" } })
        {
            auto* list = json[key].getArray();

            if (list == nullptr || list->isEmpty())
                continue;

            addText (title, ui::heading(), ui::text1, 22);

            for (auto& item : *list)
            {
                addText (item["what"].toString(), ui::strong(), ui::text1, 18);
                addText (item["title"].toString() + " by " + item["author"].toString(), ui::small(), ui::text2, 16);
                const auto changed = item["changed"].toString();

                if (changed.isNotEmpty() && ! item["changed"].isVoid())
                    addText ("Changed: " + changed, ui::small(), ui::text3, 16);

                auto x = 16;
                x = addLink (item["licence"].toString(), item["licenceUrl"].toString(), x);
                addLink ("Source", item["source"].toString(), x + 8);
                y += 18 + 8;
                plain << item["what"].toString() << "\n" << item["title"].toString() << " by " << item["author"].toString() << "\n"
                      << item["licence"].toString() << " " << item["licenceUrl"].toString() << "\n"
                      << (changed.isNotEmpty() && ! item["changed"].isVoid() ? "Changed: " + changed + "\n" : String())
                      << "Source: " << item["source"].toString() << "\n\n";
            }

            y += 6;
        }

        addText (closing, ui::small(), ui::text3, 18);
        y += 16;
        plain = intro + "\n\n" + plain + closing + "\n";

        // Software built in whose licences ask for their notice to be shown (Assets/software_credits.json): the
        // Neural Amp Modeler engine and what it is made with (Design/07-built-in-amp.md A10). After the pictures'
        // credits, with each notice in full (the spec's disclosure for the licence text is the ux-designer's to add).
        const auto software = JSON::parse (String::createStringFromData (BinaryData::software_credits_json, BinaryData::software_credits_jsonSize));

        if (auto* list = software["software"].getArray(); list != nullptr && ! list->isEmpty())
        {
            const auto title = software["title"].toString();   // ("The amp": Design/07-built-in-amp.md A10)
            addText (title, ui::heading(), ui::text1, 22);
            plain << "\n" << title << "\n\n";

            for (auto& item : *list)
            {
                addText (item["what"].toString(), ui::strong(), ui::text1, 18);
                addText (item["title"].toString() + " by " + item["author"].toString(), ui::small(), ui::text2, 16);
                auto x = 16;
                x = addLink (item["licence"].toString(), item["licenceUrl"].toString(), x);
                addLink ("Source", item["source"].toString(), x + 8);
                y += 18 + 4;
                plain << item["what"].toString() << "\n" << item["title"].toString() << " by " << item["author"].toString() << "\n"
                      << item["licence"].toString() << " " << item["licenceUrl"].toString() << "\nSource: " << item["source"].toString() << "\n";

                if (auto* notice = item["notice"].getArray())
                    for (auto& line : *notice)
                    {
                        addText (line.toString(), ui::small(), ui::text3, 16);
                        y += 4;
                        plain << line.toString() << "\n";
                    }

                y += 8;
                plain << "\n";
            }

            y += 8;
        }
        setSize (520, y);
    }

    void paint (Graphics& g) override   { g.fillAll (ui::bg2); }

    void resized() override
    {
        for (auto* l : labels)
            l->setSize (getWidth() - 32, l->getHeight());
    }

    bool keyPressed (const KeyPress& key) override
    {
        if (key == KeyPress ('c', ModifierKeys::commandModifier, 0))
        {
            SystemClipboard::copyTextToClipboard (plain);
            return true;
        }

        return false;
    }

    String plain;   // everything, as text (Cmd C)

private:
    void addText (const String& text, const Font& font, Colour colour, int height)
    {
        auto* l = labels.add (new Label ({}, text));
        l->setFont (font);
        l->setColour (Label::textColourId, colour);
        l->setBorderSize ({ 0, 0, 0, 0 });
        l->setMinimumHorizontalScale (1.0f);
        const auto lines = jmax (1, (int) std::ceil (GlyphArrangement::getStringWidth (font, text) / 480.0f));
        l->setBounds (16, y, 488, height * lines);
        l->setJustificationType (Justification::topLeft);
        l->setInterceptsMouseClicks (false, false);
        addAndMakeVisible (l);
        y += height * lines;
    }

    int addLink (const String& text, const String& url, int x)
    {
        auto* b = links.add (new HyperlinkButton (text, URL (url)));
        b->setFont (ui::small(), false, Justification::centredLeft);
        b->setColour (HyperlinkButton::textColourId, ui::sel);
        b->setTooltip (url);
        const auto w = GlyphArrangement::getStringWidthInt (ui::small(), text) + 4;
        b->setBounds (x, y, w, 18);
        addAndMakeVisible (b);
        return x + w;
    }

    int y = 0;
    OwnedArray<Label> labels;
    OwnedArray<HyperlinkButton> links;
};

class CreditsWindow final : public DocumentWindow
{
public:
    CreditsWindow()  : DocumentWindow ("Credits", ui::bg2, DocumentWindow::closeButton)
    {
        setUsingNativeTitleBar (true);
        auto* viewport = new Viewport();
        auto* content = new CreditsContent();
        viewport->setViewedComponent (content, true);
        viewport->setScrollBarsShown (true, false);
        setContentOwned (viewport, false);
        setResizable (true, false);
        setResizeLimits (520, 300, 520, 2000);
        centreWithSize (520, 560);
        setVisible (true);
        content->grabKeyboardFocus();
    }

    void closeButtonPressed() override   { delete this; }

    bool keyPressed (const KeyPress& key) override
    {
        if (key == KeyPress::escapeKey || key == KeyPress ('w', ModifierKeys::commandModifier, 0))
        {
            closeButtonPressed();
            return true;
        }

        return DocumentWindow::keyPressed (key);
    }
};

Component::SafePointer<CreditsWindow> shown;
}

void showCredits()
{
    if (shown != nullptr)
        return shown->toFront (true);

    shown = new CreditsWindow();
}

String creditsText()
{
    CreditsContent c;
    return c.plain;
}
