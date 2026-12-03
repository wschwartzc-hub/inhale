#include "HumToolbar.h"
#include "I18n.h"

namespace hum::ui
{
using inhale::T;
using inhale::english;
using inhale::Lang;
using inhale::setLang;
using inhale::langVersion;
Toolbar::Toolbar (HumProcessor& p) : proc (p)
{
    setOpaque (true);
}

juce::Rectangle<float> Toolbar::boxOf (Item it) const
{
    switch (it)
    {
        case prev:   return { 8, 8, 32, 30 };
        case next:   return { 40, 8, 32, 30 };
        case preset: return { 76, 8, 300, 30 };
        case live:   return { 386, 8, 40, 30 };
        case sync:   return { 432, 8, 64, 30 };
        case bpm:    return { 504, 8, 96, 30 };
        case midi:   return { 608, 8, 60, 30 };
        case langEn: return { 996, 8, 38, 30 };
        case langEs: return { 1034, 8, 38, 30 };
        case save:   return { 1080, 8, 70, 30 };
        case reset:  return { 1156, 8, 70, 30 };
        case more:   return { 1232, 8, 40, 30 };
        case none:   break;
    }
    return {};
}

Toolbar::Item Toolbar::itemAt (juce::Point<float> p) const
{
    for (auto it : { prev, next, preset, live, sync, bpm, midi, langEn, langEs, save, reset, more })
        if (boxOf (it).contains (p)) return it;
    return none;
}

bool Toolbar::bpmEditable() const
{
    const bool synced = proc.apvts.getRawParameterValue (pid::sync)->load() > 0.5f;
    return ! (synced && proc.hostProvidesTempo());
}

void Toolbar::paint (juce::Graphics& g)
{
    const float W = (float) getWidth();
    g.fillAll (col::toolbar);
    g.setColour (juce::Colours::black);
    g.fillRect (0.0f, 44.5f, W, 1.5f);

    auto button = [&] (Item it, juce::Rectangle<float> r)
    {
        auto c = col::tbButton;
        if (pressed == it) c = c.darker (0.25f);
        else if (hover == it) c = c.brighter (0.12f);
        g.setColour (c);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (col::tbEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
    };
    auto caption = [&] (juce::Rectangle<float> r, const juce::String& s, juce::Colour c, float size = 12.5f, float ls = 0.8f)
    {
        text (g, s, r.getCentreX(), r.getCentreY(), size, c, Anchor::middle, ls, true, false);
    };

    // ‹ ›
    {
        const juce::Rectangle<float> r { 8, 8, 64, 30 };
        button (none, r);
        for (auto it : { prev, next })
            if (hover == it || pressed == it)
            {
                g.setColour (col::tbButton.brighter (pressed == it ? -0.2f : 0.12f));
                g.fillRoundedRectangle (boxOf (it).reduced (1.0f), 2.5f);
            }
        g.setColour (col::tbEdge);
        g.drawVerticalLine (40, 12.0f, 34.0f);
        juce::Path a, b;
        a.startNewSubPath (27, 17); a.lineTo (21, 23); a.lineTo (27, 29);
        b.startNewSubPath (53, 17); b.lineTo (59, 23); b.lineTo (53, 29);
        g.setColour (col::tbText);
        const juce::PathStrokeType st (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.strokePath (a, st);
        g.strokePath (b, st);
    }

    // preset
    {
        const auto r = boxOf (preset);
        button (preset, r);
        auto name = proc.getPresetName();
        if (proc.isPresetModified()) name += " *";
        float size = 13.0f;
        while (size > 9.5f && textWidth (name, size, 0.3f) > r.getWidth() - 34.0f) size -= 0.5f;
        caption (r, name, col::tbText, size, 0.3f);
        juce::Path tri;
        tri.addTriangle (r.getRight() - 5, r.getBottom() - 4, r.getRight() - 5, r.getBottom() - 10, r.getRight() - 11, r.getBottom() - 4);
        g.setColour (juce::Colour (0xff9aa0a6));
        g.fillPath (tri);
    }

    // IN y SYNC (ámbar = encendido)
    const auto dimText = juce::Colour (0xff7d838a);
    const bool liveOn = proc.apvts.getRawParameterValue (pid::live)->load() > 0.5f;
    const bool syncOn = proc.apvts.getRawParameterValue (pid::sync)->load() > 0.5f;
    button (live, boxOf (live));
    caption (boxOf (live), "IN", liveOn ? col::amber : dimText);
    button (sync, boxOf (sync));
    caption (boxOf (sync), "SYNC", syncOn ? col::amber : dimText);
    const bool midiOn = proc.apvts.getRawParameterValue (pid::midi)->load() > 0.5f;
    button (midi, boxOf (midi));
    caption (boxOf (midi), "MIDI", midiOn ? col::amber : dimText);

    // BPM
    {
        const auto r = boxOf (bpm);
        const double v = proc.getBpm();
        const auto s = juce::String (v, std::abs (v - std::round (v)) < 0.05 ? 0 : 1) + " BPM";
        const bool editable = bpmEditable();
        if (editable && (hover == bpm || pressed == bpm))
        {
            g.setColour (col::tbButton.withAlpha (0.6f));
            g.fillRoundedRectangle (r, 3.0f);
        }
        text (g, s, r.getX() + 4.0f, r.getCentreY(), 12.5f, juce::Colour (0xffc3c7cb), Anchor::start, 0.8f, true, false);
        if (editable)
        {
            const float x = r.getX() + 8.0f + textWidth (s, 12.5f, 0.8f), y = r.getCentreY();
            juce::Path up, dn;
            up.addTriangle (x, y - 2.0f, x + 6.0f, y - 2.0f, x + 3.0f, y - 6.0f);
            dn.addTriangle (x, y + 2.0f, x + 6.0f, y + 2.0f, x + 3.0f, y + 6.0f);
            g.setColour (juce::Colour (0xff9aa0a6));
            g.fillPath (up);
            g.fillPath (dn);
        }
        else
            text (g, "DAW", r.getX() + 12.0f + textWidth (s, 12.5f, 0.8f), r.getCentreY(), 9.5f, dimText, Anchor::start, 1.0f, true, false);
    }

    // mensaje pasajero o marca
    {
        const bool showMsg = message.isNotEmpty() && juce::Time::getMillisecondCounter() < messageUntil;
        const juce::Rectangle<float> r { 676, 8, 312, 30 };
        if (showMsg)
        {
            float size = 12.0f;
            while (size > 9.0f && textWidth (message, size, 0.6f) > r.getWidth()) size -= 0.5f;
            text (g, message, r.getCentreX(), r.getCentreY(), size, col::amber, Anchor::middle, 0.6f, true, false);
        }
        else
            text (g, "ECO AUDIO  HUM", r.getCentreX(), r.getCentreY(), 11.0f, juce::Colour (0xff8a9097), Anchor::middle, 3.0f, true, false);
    }

    // idioma
    {
        const juce::Rectangle<float> r { 996, 8, 76, 30 };
        button (none, r);
        for (auto it : { langEn, langEs })
            if (hover == it)
            {
                g.setColour (col::tbButton.brighter (0.12f));
                g.fillRoundedRectangle (boxOf (it).reduced (1.0f), 2.5f);
            }
        const bool en = english();
        caption (boxOf (langEn).translated (2, 0), "EN", en ? col::amber : dimText, 12.0f);
        caption (boxOf (langEs).translated (-2, 0), "ES", en ? dimText : col::amber, 12.0f);
        g.setColour (juce::Colour (0xff5a6068));
        g.drawVerticalLine (1034, 15.0f, 31.0f);
    }

    button (save, boxOf (save));
    caption (boxOf (save), T ("GUARDAR", "SAVE"), col::tbText, english() ? 12.5f : 11.0f, english() ? 0.8f : 0.5f);
    button (reset, boxOf (reset));
    caption (boxOf (reset), T ("REINICIAR", "RESET"), col::tbText, english() ? 12.5f : 10.0f, english() ? 0.8f : 0.3f);
    button (more, boxOf (more));
    caption (boxOf (more), juce::String::fromUTF8 ("\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2"), col::tbText, 12.5f, 0.5f);
}

void Toolbar::tick()
{
    // repinta solo si algo visible cambió
    juce::String now;
    now << proc.getPresetName() << (int) proc.isPresetModified() << proc.getBpm() << (int) bpmEditable()
        << proc.apvts.getRawParameterValue (pid::live)->load() << proc.apvts.getRawParameterValue (pid::sync)->load()
        << proc.apvts.getRawParameterValue (pid::midi)->load()
        << langVersion() << (int) (message.isNotEmpty() && juce::Time::getMillisecondCounter() < messageUntil);
    if (now != lastDrawn)
    {
        lastDrawn = now;
        repaint();
    }
}

void Toolbar::showMessage (const juce::String& msg, int millis)
{
    message = msg;
    messageUntil = juce::Time::getMillisecondCounter() + (juce::uint32) millis;
    repaint();
}

void Toolbar::mouseMove (const juce::MouseEvent& e)
{
    const auto h = itemAt (e.position);
    if (h != hover)
    {
        hover = h;
        juce::String tip;
        switch (h)
        {
            case prev:   tip = T ("Preset anterior", "Previous preset"); break;
            case next:   tip = T ("Preset siguiente", "Next preset"); break;
            case preset: tip = T ("Elegir un preset", "Choose a preset"); break;
            case live:   tip = T ("IN: los acordes suenan con el sonido de prueba en su lugar de la línea de tiempo (dale play al DAW)",
                                  "IN: the chords play with the preview sound in their place on the timeline (press play in your DAW)"); break;
            case midi:   tip = T ("MIDI: manda los acordes (canal 1), el bajo (2) y la melodía (3) en vivo a otro instrumento del DAW, donde el DAW lo permita",
                                  "MIDI: sends the chords (channel 1), bass (2) and melody (3) live to another instrument in your DAW, where your DAW allows it"); break;
            case sync:   tip = T ("SYNC: usar el tempo del DAW", "SYNC: follow the DAW tempo"); break;
            case bpm:    tip = bpmEditable() ? T ("Arrastra para cambiar el tempo (doble clic = 120)", "Drag to change the tempo (double-click = 120)")
                                             : T ("Tempo del DAW", "DAW tempo"); break;
            case langEn: case langEs: tip = T ("Idioma de la interfaz", "Interface language"); break;
            case save:   tip = T ("Guardar como preset propio", "Save as a user preset"); break;
            case reset:  tip = T ("Los valores del género elegido (la toma y los acordes fijados se quedan)", "The chosen genre's values (the take and the locked chords stay)"); break;
            case more:   tip = T ("Más opciones", "More options"); break;
            case none:   break;
        }
        setTooltip (tip);
        repaint();
    }
}

void Toolbar::mouseExit (const juce::MouseEvent&)
{
    hover = none;
    repaint();
}

void Toolbar::mouseDown (const juce::MouseEvent& e)
{
    pressed = itemAt (e.position);
    dragStartBpm = proc.apvts.getRawParameterValue (pid::bpm)->load();
    if (pressed == bpm && bpmEditable())
        if (auto* p = proc.apvts.getParameter (pid::bpm)) p->beginChangeGesture();
    repaint();
}

void Toolbar::setBpm (float value)
{
    if (auto* p = proc.apvts.getParameter (pid::bpm))
        p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (40.0f, 240.0f, value)));
}

void Toolbar::mouseDrag (const juce::MouseEvent& e)
{
    if (pressed != bpm || ! bpmEditable()) return;
    const float fine = e.mods.isShiftDown() ? 0.1f : 0.5f;
    setBpm (std::round (dragStartBpm - (float) e.getDistanceFromDragStartY() * fine));
}

void Toolbar::toggleParam (const char* id)
{
    if (auto* p = proc.apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
        p->endChangeGesture();
    }
}

void Toolbar::mouseUp (const juce::MouseEvent& e)
{
    const auto was = pressed;
    pressed = none;
    repaint();
    if (was == bpm)
    {
        if (bpmEditable())
            if (auto* p = proc.apvts.getParameter (pid::bpm)) p->endChangeGesture();
        return;
    }
    if (was == none || itemAt (e.position) != was) return;
    switch (was)
    {
        case prev:   proc.stepPreset (-1); break;
        case next:   proc.stepPreset (1); break;
        case preset: showPresetMenu(); break;
        case live:
            toggleParam (pid::live);
            showMessage (proc.apvts.getRawParameterValue (pid::live)->load() > 0.5f
                             ? T ("IN ENCENDIDO: DALE PLAY AL DAW Y ESCUCHA LOS ACORDES EN SU LUGAR", "IN ON: PRESS PLAY IN YOUR DAW TO HEAR THE CHORDS IN PLACE")
                             : T ("IN APAGADO: SOLO PASA TU VOZ", "IN OFF: ONLY YOUR VOICE PASSES"));
            break;
        case midi:
            toggleParam (pid::midi);
            showMessage (proc.apvts.getRawParameterValue (pid::midi)->load() > 0.5f
                             ? T ("MIDI ENCENDIDO: ENRUTA LA SALIDA MIDI DE HUM A UN INSTRUMENTO", "MIDI ON: ROUTE HUM'S MIDI OUTPUT TO AN INSTRUMENT")
                             : T ("MIDI APAGADO", "MIDI OFF"));
            break;
        case sync:   toggleParam (pid::sync); break;
        case langEn: setLang (Lang::en); break;
        case langEs: setLang (Lang::es); break;
        case save:   askPresetName(); break;
        case reset:
            proc.resetToDefault();
            showMessage (T ("VALORES DEL GÉNERO", "GENRE VALUES"));
            break;
        case more:   showMoreMenu(); break;
        case bpm: case none: break;
    }
}

void Toolbar::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (itemAt (e.position) == bpm && bpmEditable())
    {
        if (auto* p = proc.apvts.getParameter (pid::bpm))
        {
            p->beginChangeGesture();
            setBpm (120.0f);
            p->endChangeGesture();
        }
    }
}

void Toolbar::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const auto it = itemAt (e.position);
    if (it == bpm && bpmEditable())
    {
        const float cur = proc.apvts.getRawParameterValue (pid::bpm)->load();
        if (auto* p = proc.apvts.getParameter (pid::bpm))
        {
            p->beginChangeGesture();
            setBpm (cur + (w.deltaY > 0 ? 1.0f : -1.0f) * (e.mods.isShiftDown() ? 0.1f : 1.0f));
            p->endChangeGesture();
        }
    }
    else if (it == preset || it == prev || it == next)
        proc.stepPreset (w.deltaY > 0 ? -1 : 1);
}

void Toolbar::showPresetMenu()
{
    const auto list = proc.getPresetList();
    juce::PopupMenu m, user;
    const auto current = proc.getPresetName();
    m.addSectionHeader (T ("DE FÁBRICA", "FACTORY"));
    for (int i = 0; i < (int) list.size(); ++i)
        if (! list[(size_t) i].user) m.addItem (i + 1, list[(size_t) i].name, true, list[(size_t) i].name == current);
    bool anyUser = false;
    for (int i = 0; i < (int) list.size(); ++i)
        if (list[(size_t) i].user)
        {
            if (! anyUser) { m.addSeparator(); m.addSectionHeader (T ("MÍOS", "USER")); anyUser = true; }
            m.addItem (i + 1, list[(size_t) i].name, true, list[(size_t) i].name == current);
        }
    m.addSeparator();
    m.addItem (10001, T ("Guardar como…", "Save as…"));
    m.addItem (10002, T ("Abrir la carpeta de presets", "Open the presets folder"));

    juce::Component::SafePointer<Toolbar> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (
                         localAreaToGlobal (boxOf (preset).toNearestInt())),
                     [safe, list] (int r)
    {
        if (safe == nullptr || r == 0) return;
        if (r == 10001) { safe->askPresetName(); return; }
        if (r == 10002)
        {
            auto f = HumProcessor::userPresetFolder();
            f.createDirectory();
            f.startAsProcess();
            return;
        }
        if (r >= 1 && r <= (int) list.size()) safe->proc.loadPreset (list[(size_t) r - 1]);
        safe->repaint();
    });
}

void Toolbar::askPresetName()
{
    nameWindow = std::make_unique<juce::AlertWindow> (T ("Guardar preset", "Save preset"),
                                                      T ("Ponle un nombre:", "Give it a name:"),
                                                      juce::MessageBoxIconType::NoIcon, this);
    const auto suggested = proc.getPresetName() == "Default" ? juce::String() : proc.getPresetName();
    nameWindow->addTextEditor ("name", suggested);
    nameWindow->addButton (T ("Guardar", "Save"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    nameWindow->addButton (T ("Cancelar", "Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<Toolbar> safe (this);
    nameWindow->enterModalState (true, juce::ModalCallbackFunction::create ([safe] (int r)
    {
        if (safe == nullptr || safe->nameWindow == nullptr) return;
        const auto name = safe->nameWindow->getTextEditorContents ("name").trim();
        safe->nameWindow.reset();
        if (r != 1 || name.isEmpty()) return;
        if (safe->proc.saveUserPreset (name)) safe->showMessage (T ("PRESET GUARDADO: ", "PRESET SAVED: ") + inhale::upper (name));
        else safe->showMessage (T ("NO SE PUDO GUARDAR EL PRESET", "COULD NOT SAVE THE PRESET"));
    }), false);
}

void Toolbar::showMoreMenu()
{
    juce::PopupMenu m, size, exp;
    const bool hasTake = proc.numUsedLayers() > 0;
    const bool hasChords = proc.hasChords();
    m.addItem (1, T ("Cargar archivo de audio…", "Load audio file…"));
    exp.addItem (20, T ("Acordes…", "Chords…"), hasChords);
    exp.addItem (21, T ("Bajo…", "Bass…"), hasChords);
    exp.addItem (22, T ("Melodía…", "Melody…"), hasChords);
    exp.addItem (23, T ("Todo (3 pistas)…", "All (3 tracks)…"), hasChords);
    m.addSubMenu (T ("Exportar MIDI", "Export MIDI"), exp, hasChords);
    m.addItem (3, T ("Abrir la carpeta de MIDI", "Open the MIDI folder"));
    m.addSeparator();
    m.addItem (7, T ("Olvidar los acordes elegidos", "Forget the chosen chords"), hasChords);
    m.addItem (8, T ("Borrar la capa elegida", "Clear the selected layer"), proc.layersMode() && proc.getLayer (proc.getCurrentLayer()).take != nullptr);
    m.addItem (4, T ("Borrar la toma", "Clear the take"), hasTake);
    m.addSeparator();
    const float cur = currentScale ? currentScale() : 1.0f;
    const float sizes[] = { 0.65f, 0.75f, 0.86f, 1.0f, 1.25f, 1.5f };
    for (int i = 0; i < 6; ++i)
        size.addItem (100 + i, juce::String (juce::roundToInt (sizes[i] * 100)) + " %", true, std::abs (cur - sizes[i]) < 0.01f);
    m.addSubMenu (T ("Tamaño de la ventana", "Window size"), size);
    m.addSeparator();
    m.addItem (5, T ("Acerca de HUM", "About HUM"));

    juce::Component::SafePointer<Toolbar> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (
                         localAreaToGlobal (boxOf (more).toNearestInt())),
                     [safe] (int r)
    {
        if (safe == nullptr) return;
        const float sizes2[] = { 0.65f, 0.75f, 0.86f, 1.0f, 1.25f, 1.5f };
        if (r == 1 && safe->onLoadFile) safe->onLoadFile();
        if (r >= 20 && r <= 23 && safe->onExport) safe->onExport (r - 20);
        if (r == 3 && safe->onOpenExportFolder) safe->onOpenExportFolder();
        if (r == 4 && safe->onClearTake) safe->onClearTake();
        if (r == 5 && safe->onAbout) safe->onAbout();
        if (r == 7) { safe->proc.clearChoices(); safe->showMessage (T ("ACORDES PROPUESTOS DE NUEVO (LOS FIJADOS SE QUEDAN)", "FRESH PROPOSAL (LOCKED CHORDS STAY)")); }
        if (r == 8) safe->proc.clearLayer (safe->proc.getCurrentLayer());
        if (r >= 100 && r < 106 && safe->onScale) safe->onScale (sizes2[r - 100]);
    });
}
} // namespace hum::ui
