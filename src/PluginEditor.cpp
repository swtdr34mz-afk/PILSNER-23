/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PILSNER-23) */
#include "PluginEditor.h"
#include "WindowSize.h"

namespace plui
{
namespace
{
const juce::Colour AMBER(0xffff9a2a);
juce::Colour accent()
{
    juce::SharedResourcePointer<Shared> sh;
    return look::colours(sh->skin).lit;
}
/* (drawn, not typed: not every font has them) */
void tri(juce::Graphics &g, juce::Point<float> c, float angle)
{
    juce::Path p;
    p.addTriangle(-4.5f, -6.0f, -4.5f, 6.0f, 6.0f, 0.0f);
    g.fillPath(p, juce::AffineTransform::rotation(angle).translated(c));
}
}

juce::Rectangle<float> Bar::box(int b) const
{
    static const float X[NB][2] = {{14, 40}, {60, 40}, {110, 430}, {552, 90}, {1486, 46}, {1540, 46}, {1316, 80}};
    return {X[b][0], 7.0f, X[b][1], (float)H - 14.0f};
}

void Bar::timerCallback()
{
    int n = proc.getCurrentProgram();
    auto t = juce::String(n + 1).paddedLeft('0', 2) + "  " + proc.getProgramName(n) + (proc.presetEdited() ? "  *" : "");
    juce::SharedResourcePointer<Shared> sh;
    if (t != shown || sh->skin != skinShown) {
        skinShown = sh->skin;
        shown = t;
        repaint();
    }
}

void Bar::paint(juce::Graphics &g)
{
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff242625), 0, 0, juce::Colour(0xff131514), 0, (float)H, false));
    g.fillAll();
    g.setColour(juce::Colour(0xff080706));
    g.fillRect(0.0f, (float)H - 2.0f, (float)getWidth(), 2.0f);
    auto mouse = getMouseXYRelative().toFloat();
    for (int b = 0; b < NB; ++b) {
        auto r = box(b);
        bool over = isMouseOver() && r.contains(mouse);
        if (b == B_PRESET) {
            /* the preset: an LED window; a click lists them all */
            g.setColour(juce::Colour(0xff0b0806));
            g.fillRoundedRectangle(r, 4.0f);
            g.setColour(juce::Colour(over ? 0xff5c625f : 0xff383d3a));
            g.drawRoundedRectangle(r.reduced(0.5f), 4.0f, 1.2f);
            g.setColour(AMBER);
            g.setFont(font(19.0f, true));
            g.drawFittedText(shown, r.reduced(14, 0).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
            g.setColour(AMBER.darker(0.5f));
            g.setFont(font(15.0f, true));
            tri(g, {r.getRight() - 16.0f, r.getCentreY()}, 1.5708f);
            continue;
        }
        g.setGradientFill(juce::ColourGradient(juce::Colour(over ? 0xff444846 : 0xff343735), r.getX(), r.getY(),
                                               juce::Colour(over ? 0xff2f3231 : 0xff222423), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(juce::Colour(0x30ffffff));
        g.drawHorizontalLine((int)r.getY() + 1, r.getX() + 4, r.getRight() - 4);
        g.setColour(juce::Colour(0xff0c0b0a));
        g.drawRoundedRectangle(r, 5.0f, 1.2f);
        g.setColour(juce::Colour(0xffe6ebe7));
        g.setFont(font(17.0f, true));
        if (b == B_PREV || b == B_NEXT) {
            tri(g, r.getCentre(), b == B_PREV ? 3.1416f : 0.0f);
            continue;
        }
        juce::String t = b == B_SAVE ? "SAVE" : b == B_SMALLER ? "A-" : b == B_BIGGER ? "A+"
                         : (proc.dawMode.load() ? "SETUP: DAW" : "SETUP");
        g.drawFittedText(t, r.toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }
    g.setColour(accent());
    g.setFont(font(15.0f, true));
    g.drawText("PRESET", juce::Rectangle<float>(660, 0, 80, (float)H), juce::Justification::centredLeft);
    g.drawText("SIZE", juce::Rectangle<float>(1410, 0, 66, (float)H), juce::Justification::centredRight);
    g.setColour(juce::Colour(0xff89918c));
    g.setFont(font(13.0f, false));
    g.drawText(juce::String::fromUTF8("click a section's name to zoom in  \xc2\xb7  drag from pin to pin to patch"), juce::Rectangle<float>(760, 0, 548, (float)H), juce::Justification::centredLeft);
}

void Bar::presetMenu()
{
    juce::PopupMenu m;
    int cur = proc.getCurrentProgram();
    const int nf = proc.numFactory();
    m.addSectionHeader("FACTORY PRESETS");
    for (int i = 0; i < nf; ++i)
        m.addItem(1 + i, juce::String(i + 1).paddedLeft('0', 2) + "  " + proc.getProgramName(i), true, cur == i);
    m.addSeparator();
    m.addSectionHeader("YOUR PRESETS");
    if (proc.numUser() == 0)
        m.addItem(-1, "(none yet: SAVE makes one)", false);
    for (int i = 0; i < proc.numUser(); ++i) {
        int n = nf + i;
        m.addItem(1 + n, juce::String(n + 1).paddedLeft('0', 2) + "  " + proc.userPresetName(i), true, cur == n);
    }
    m.addSeparator();
    m.addItem(10000, "Open the presets folder");
    m.addItem(10001, "Read the presets folder again");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(box(B_PRESET).toNearestInt())),
                    [safe = juce::Component::SafePointer<Bar>(this), this](int r) {
                        if (safe == nullptr)
                            return;
                        if (r == 10000) {
                            auto f = PilsnerProcessor::presetFolder();
                            f.createDirectory();
                            f.startAsProcess();
                        } else if (r == 10001)
                            proc.loadUserPresets();
                        else if (r >= 1)
                            proc.setCurrentProgram(r - 1);
                        timerCallback();
                    });
}

void Bar::saveDialog()
{
    dialog = std::make_unique<juce::AlertWindow>("SAVE PRESET", "The knobs, the cables and the loops, as your own preset:", juce::MessageBoxIconType::NoIcon);
    juce::String suggest = proc.getProgramName(proc.getCurrentProgram());
    dialog->addTextEditor("name", suggest.startsWith("MY ") ? suggest : "MY " + suggest, "Name");
    dialog->addButton("SAVE", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<Bar> sp(this);
    dialog->enterModalState(true, juce::ModalCallbackFunction::create([this, sp](int r) {
        if (sp == nullptr)
            return;                                      /* (the window was closed meanwhile) */
        juce::String name = dialog ? dialog->getTextEditorContents("name") : juce::String();
        if (dialog)
            dialog->setVisible(false);                   /* (the window stays alive after the modal ends: hide it) */
        juce::MessageManager::callAsync([sp] { if (sp) sp->dialog.reset(); });
        if (r == 1) {
            if (proc.savePreset(name) < 0)
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "SAVE PRESET",
                                                       "Could not write into " + PilsnerProcessor::presetFolder().getFullPathName());
        }
        timerCallback();
    }), false);
}

void Bar::mouseDown(const juce::MouseEvent &e)
{
    int b = -1;
    for (int i = 0; i < NB; ++i)
        if (box(i).contains(e.position))
            b = i;
    int n = proc.getNumPrograms();
    switch (b) {
    case B_PREV: proc.setCurrentProgram((proc.getCurrentProgram() + n - 1) % n); break;
    case B_NEXT: proc.setCurrentProgram((proc.getCurrentProgram() + 1) % n); break;
    case B_PRESET: presetMenu(); break;
    case B_SAVE: saveDialog(); break;
    case B_SMALLER: if (onSize) onSize(-0.1f); break;
    case B_SETUP: {   /* the drum update's settings: MODE, OUTS, the MIDI map (each kept with the project) */
        juce::PopupMenu m;
        m.addSectionHeader("MODE");
        m.addItem(1, "DAWLESS - the loops play", true, !proc.dawMode.load());
        m.addItem(2, "DAW - the DAW plays the channels by notes", true, proc.dawMode.load());
        m.addSectionHeader("OUTS");
        m.addItem(3, "MIX - every channel in the main output", true, !proc.splitOuts.load());
        m.addItem(4, "SPLIT - a channel with its own output only there", true, proc.splitOuts.load());
        m.addSectionHeader("MIDI NOTES");
        m.addItem(5, "General MIDI (BD 36, bass 41, snare 38, hats 42)", true, proc.gmMap.load());
        m.addItem(6, "Old map (36 - 39)", true, !proc.gmMap.load());
        juce::SharedResourcePointer<Shared> sh;
        m.addSectionHeader("COLOUR");
        for (int i = 0; i < look::NSKIN; ++i)
            m.addItem(10 + i, look::SKIN_NAME[i], true, sh->skin == i);
        m.addSectionHeader("CABLES");
        m.addItem(20, "See-through", true, sh->faintCables);
        juce::Component::SafePointer<Bar> self(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(localAreaToGlobal(box(B_SETUP).toNearestInt())), [self](int r) {
            if (self == nullptr || r <= 0) return;
            auto &p = self->proc;
            juce::SharedResourcePointer<Shared> shd;
            if (r >= 20) { shd->faintCables = !shd->faintCables; return; }
            if (r >= 10) { shd->setSkin(r - 10); self->repaint(); return; }
            if (r <= 2) p.dawMode = r == 2; else if (r <= 4) p.splitOuts = r == 4; else p.gmMap = r == 5;
            self->repaint();
        });
        break;
    }
    case B_BIGGER: if (onSize) onSize(0.1f); break;
    default: break;
    }
    timerCallback();
    repaint();
}
} // namespace plui

PilsnerEditor::PilsnerEditor(PilsnerProcessor &p) : AudioProcessorEditor(p), proc(p), panel(p)
{
    addAndMakeVisible(bar);
    addAndMakeVisible(holder);
    holder.addAndMakeVisible(panel);
    zoom = std::make_unique<szoom::Driver>(holder, panel, (float)plui::Panel::W, (float)plui::Panel::H, juce::Colour(0xffa9dcb8),
                                           juce::Colour(0xffd8e6dd), &panel.sharp);
    zoom->setSections(panel.zoomSections());
    const double W = plui::Panel::W, H = plui::Panel::H + plui::Bar::H;
    /* as large as fits the screen at most */
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jlimit(0.4, 2.0, juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H));
    /* the size it was left at - read before the limits below resize the empty window; a new instance: the size last
     * used anywhere */
    const double kept = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet.load();
    setResizable(true, true);
    setResizeLimits((int)(W * 0.4), (int)(H * 0.4), (int)(W * fit), (int)(H * fit));
    if (auto *c = getConstrainer())
        c->setFixedAspectRatio(W / H);
    double s = keptSet ? kept : winsize::last(juce::jmin(1.0, fit * 0.72))   /* (at most 100 %, ~70 % of the screen: hosts add their own frame) */;
    s = juce::jlimit(0.4, fit, s);
    bar.onSize = [this, fit](float d) {
        double sc = juce::jlimit(0.4, fit, (double)getWidth() / plui::Panel::W + d);
        setSize((int)std::lround(plui::Panel::W * sc), (int)std::lround((plui::Panel::H + plui::Bar::H) * sc));
    };
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    help.withManual(kManual, juce::String::fromUTF8("PILSNER-23"));
    addAndMakeVisible(help);
    help.kofiSide(-1);   /* Ko-fi left of the ?, the pair midway between the hint and SETUP */
    help.place(0.7735f, 0.0204f, 0.016f);
    swtd::fitToScreen(*this);   /* never larger than the screen it opens on */
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        juce::ignoreUnused(c, pt);
        swtd::Found f;
        juce::String l; f.param = plui::Panel::tipParam(c, l); f.label = l;
        return f;
    });
}

PilsnerEditor::~PilsnerEditor()
{
    /* (the size, once more on closing: the next instance opens as large as this one was left) */
    winsize::remember((double)proc.uiScale.load());
}

void PilsnerEditor::resized()
{
    help.place(0.7735f, 0.0204f, 0.016f);
    float s = (float)getWidth() / (float)plui::Panel::W;
    int barH = (int)std::lround(plui::Bar::H * s);
    bar.setTransform(juce::AffineTransform::scale(s));
    bar.setBounds(0, 0, plui::Panel::W, plui::Bar::H);
    holder.setBounds(0, barH, getWidth(), juce::jmax(1, getHeight() - barH));
    panel.setBounds(0, 0, plui::Panel::W, plui::Panel::H);
    if (zoom)
        zoom->resized();
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember((double)s);
}

namespace { struct UiKeep {
    juce::SharedResourcePointer<plui::Shared> r0;
};

} // namespace

juce::AudioProcessorEditor *PilsnerProcessor::createEditor() {
    /* the drawn panel (knobs, keys, textures) kept while the plugin is loaded, not only while a window is open:
       closing and opening the editor draws nothing again (freed with this instance, on the message thread) */
    if (!uiKeep) uiKeep = std::make_shared<UiKeep>(); return new PilsnerEditor(*this); }
