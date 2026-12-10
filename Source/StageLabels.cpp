#include "StageLabels.h"

namespace stage::scene
{

static bool touches (Rectangle<double> a, Rectangle<double> b, double by = 0.5)
{
    return a.getX() < b.getRight() - by && b.getX() < a.getRight() - by && a.getY() < b.getBottom() - by && b.getY() < a.getBottom() - by;
}

static bool touches (Rectangle<double> box, Point<double> middle, double radius)
{
    return middle.getDistanceFrom (box.getConstrainedPoint (middle)) < radius - 0.5;
}

static Rectangle<double> around (double middleX, double middleY, double width)
{
    return { middleX - width * 0.5, middleY - labelHeight * 0.5, width, labelHeight };
}

PedalLabels placeLabels (const std::vector<LabelControl>& controls, Rectangle<double> safe, double farEdge,
                         const std::vector<Rectangle<double>>& others, const std::vector<Rectangle<double>>& taken, int pointed)
{
    using Place = LabelControl::Place;
    using What = PedalLabel::What;
    PedalLabels out;

    // judged once for the whole pedal, from its smallest printed name
    for (auto& c : controls)
        out.ownNames = out.ownNames || (c.capital > 0.0 && c.capital < smallestCapital);

    const auto named = [&out] (const LabelControl& c) { return c.nameWidth > 0.0 && c.place != Place::foot && (out.ownNames || c.cryptic || c.hidden || ! c.known); };

    // whether a label would touch anything it does not cover. `self`: its own control, whose own printed words it may stand on
    const auto clear = [&] (Rectangle<double> box, int self, bool onPrint, bool onChosen)
    {
        if (! safe.contains (box))
            return false;

        for (auto& t : taken)
            if (touches (box, t))
                return false;

        for (auto& t : others)
            if (! t.isEmpty() && touches (box, t) && ! (onChosen && box.expanded (0.5).contains (t)))
                return false;

        for (auto& l : out.shown)
            if (touches (box, l.box))
                return false;

        for (int i = 0; i < (int) controls.size(); ++i)
        {
            auto& c = controls[(size_t) i];

            if (touches (box, c.at, c.reach))
                return false;

            if (! c.print.isEmpty() && ! (i == self && onPrint) && touches (box, c.print))
                return false;

            if (! c.chosen.isEmpty() && ! (i == self && onChosen) && touches (box, c.chosen))
                return false;
        }

        return true;
    };

    // --- the names that are ours: each on its printed word, or beside it as long as the word stays covered
    std::vector<int> nameLabel (controls.size(), -1);

    for (int i = 0; i < (int) controls.size(); ++i)
    {
        auto& c = controls[(size_t) i];

        if (i == pointed || ! named (c) || c.print.isEmpty())
            continue;

        const auto width = jmax (c.nameWidth + 2.0 * labelMargin, c.print.getWidth() + 2.0);
        const auto height = jmax (labelHeight, c.print.getHeight() + 2.0);
        const auto slack = (width - c.print.getWidth()) * 0.5;
        const auto rise = (height - c.print.getHeight()) * 0.5;
        auto placed = false;

        for (const auto dy : { 0.0, -rise, rise })
            for (const auto dx : { 0.0, -slack, slack })
                if (const Rectangle<double> box { c.print.getCentreX() - width * 0.5 + dx, c.print.getCentreY() - height * 0.5 + dy, width, height };
                    ! placed && clear (box, i, true, false))
                {
                    nameLabel[(size_t) i] = (int) out.shown.size();
                    out.shown.push_back ({ i, What::name, box, true, false });
                    placed = true;
                }

        if (! placed)
            out.leftOut.push_back (i);
    }

    // --- the values: where each belongs, then the nearest places it may give way to
    const auto homes = [&] (int i, double width)
    {
        auto& c = controls[(size_t) i];
        const auto half = labelHeight * 0.5;
        const auto name = nameLabel[(size_t) i] >= 0 ? out.shown[(size_t) nameLabel[(size_t) i]].box : c.print;
        const auto over = around (c.at.x, farEdge - labelGap - half, width);
        const auto under = around (c.at.x, jmax (c.at.y + c.reach + labelGap, name.isEmpty() ? 0.0 : name.getBottom() + (nameLabel[(size_t) i] >= 0 ? 0.0 : 3.0)) + half, width);
        const auto atRight = around (c.at.x + c.reach + labelGap + width * 0.5, c.at.y, width);
        const auto atLeft = around (c.at.x - c.reach - labelGap - width * 0.5, c.at.y, width);
        const auto afterName = name.isEmpty() ? under : around (name.getRight() + 3.0 + width * 0.5, name.getCentreY(), width);
        const auto beforeName = name.isEmpty() ? under : around (name.getX() - 3.0 - width * 0.5, name.getCentreY(), width);

        switch (c.place)
        {
            case Place::upper:    return std::vector<Rectangle<double>> { over };
            case Place::lower:    return std::vector<Rectangle<double>> { under, afterName, beforeName, atRight, atLeft };
            case Place::beside:   return std::vector<Rectangle<double>> { afterName, beforeName, under };
            case Place::right:    return std::vector<Rectangle<double>> { atRight, atLeft, under };
            case Place::foot:     return std::vector<Rectangle<double>> { under, atRight, atLeft };
            case Place::onWord:   break;
        }

        const auto word = c.chosen;
        const auto w = jmax (width, word.getWidth() + 2.0);
        const auto away = word.getCentreX() < c.at.x ? -1.0 : word.getCentreX() > c.at.x ? 1.0 : 0.0;
        return std::vector<Rectangle<double>> { around (word.getCentreX(), word.getCentreY(), w),
                                                around (word.getCentreX() + away * (w - word.getWidth()) * 0.5, word.getCentreY(), w) };
    };

    for (int i = 0; i < (int) controls.size(); ++i)
    {
        auto& c = controls[(size_t) i];

        if (i == pointed || c.valueWidth <= 0.0 || ! c.known)
            continue;

        const auto onWord = c.place == Place::onWord;
        auto placed = false;

        for (auto& home : homes (i, c.valueWidth + 2.0 * labelMargin))
            for (const auto dx : { 0.0, -4.0, 4.0, -8.0, 8.0, -12.0, 12.0 })
            {
                if (placed || (onWord && dx != 0.0))
                    continue;

                const auto box = home.translated (dx, 0.0);

                if (clear (box, i, false, onWord))
                {
                    out.shown.push_back ({ i, What::value, box, onWord, false });
                    placed = true;
                }
            }

        if (! placed)
            out.leftOut.push_back (i);
    }

    // --- the one pointed at: its full name and value in one label, over whatever is there. A label under it steps aside.
    if (isPositiveAndBelow (pointed, (int) controls.size()))
    {
        auto& c = controls[(size_t) pointed];
        const auto has = c.known && c.valueWidth > 0.0;
        const auto width = c.nameWidth + (has ? c.valueWidth + 6.0 : 0.0) + 2.0 * labelMargin;
        auto box = homes (pointed, width).front();

        // on its printed name, if that would be cut by it
        if (! c.print.isEmpty() && touches (box, c.print) && ! box.contains (c.print))
            box = around (c.print.getCentreX(), c.print.getCentreY(), jmax (width, c.print.getWidth() + 2.0)).getUnion (c.print);

        if (c.place == Place::onWord)
            box = box.getUnion (c.chosen);

        box = box.constrainedWithin (safe);

        for (int i = (int) out.shown.size(); --i >= 0;)
            if (touches (out.shown[(size_t) i].box, box))
            {
                out.leftOut.push_back (out.shown[(size_t) i].control);
                out.shown.erase (out.shown.begin() + i);
            }

        const auto apart = c.at.getDistanceFrom (box.getConstrainedPoint (c.at)) - c.reach;
        out.shown.push_back ({ pointed, has ? What::both : What::name, box, true, apart > 2.0 * labelHeight });
    }

    std::sort (out.leftOut.begin(), out.leftOut.end());
    out.leftOut.erase (std::unique (out.leftOut.begin(), out.leftOut.end()), out.leftOut.end());
    return out;
}

}
