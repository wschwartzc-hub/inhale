#include "HumDisplays.h"
#include "I18n.h"

namespace hum::ui
{
using inhale::T;
using inhale::english;

namespace
{
    juce::String U (const char* s) { return juce::String::fromUTF8 (s); }

    const juce::Colour layerColours[] = { col::lcd, juce::Colour (0xff9cc8b4), juce::Colour (0xffd9a6a8), juce::Colour (0xffa9b8de) };

    juce::String noteLabel (int midi, Key k, bool withOctave)
    {
        const bool flats = flatsForPc (k, pcOf (midi));
        return withOctave ? noteNameOct (midi, english(), flats) : noteName (pcOf (midi), english(), flats);
    }

    float fitSize (const juce::String& s, float size, float minSize, float tracking, float maxW)
    {
        while (size > minSize && textWidth (s, size, tracking) > maxW) size -= 0.25f;
        return size;
    }

    void lockGlyph (juce::Graphics& g, float x, float y, juce::Colour c)
    {
        g.setColour (c);
        g.fillRoundedRectangle (x, y + 3.5f, 7.0f, 5.5f, 1.0f);
        juce::Path s;
        s.addCentredArc (x + 3.5f, y + 3.5f, 2.3f, 2.6f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        g.strokePath (s, juce::PathStrokeType (1.1f));
    }

    juce::String centsText (float c)
    {
        const int v = juce::roundToInt (c);
        if (v == 0) return "0";
        return (v < 0 ? U ("\xe2\x88\x92") : juce::String ("+")) + juce::String (std::abs (v));
    }

    // bares, tiempos y números de compás de la rejilla común
    void drawGrid (juce::Graphics& g, const TimeAxis& axis, float w, float y0, float y1, int bpb, float labelY, bool labels)
    {
        const double a = std::ceil (axis.from), b = std::floor (axis.to);
        const int bars = (int) (axis.span() / juce::jmax (1, bpb));
        const int every = bars > 32 ? 4 : bars > 16 ? 2 : 1;
        for (double beat = a; beat <= b; beat += 1.0)
        {
            const float x = axis.xOf (beat, w);
            const long long ib = (long long) std::llround (beat);
            const bool bar = ib % bpb == 0;
            g.setColour (col::lcd.withAlpha (bar ? 0.2f : 0.06f));
            g.fillRect (x - 0.5f, y0 - 2, 1.0f, y1 - y0 + 4);
            if (labels && bar && beat < axis.to - 0.5)
            {
                const long long barNo = ib / bpb + 1;
                if (barNo % every == 0 || every == 1)
                    lcd (g, juce::String (barNo), x + 4, labelY, col::lcdDim, Anchor::start, 9.0f, 0.5f);
            }
        }
    }
}

// ===================================================================================== VOZ
std::vector<int> VoiceView::shownLayers() const
{
    std::vector<int> v;
    const int n = proc.layersMode() ? maxLayers : 1;
    for (int i = 0; i < n; ++i)
        if (proc.getLayer (i).take != nullptr) v.push_back (i);
    return v;
}

double VoiceView::layerStart (int layer) const
{
    return proc.harmony().grid().startBeat + proc.layerOffsetBeats (layer);
}

double VoiceView::beatOfSec (int layer, double sec) const
{
    return layerStart (layer) + sec * proc.getBpm() / 60.0;
}

VoiceView::Rows VoiceView::rows() const
{
    Rows r;
    int lo = 1000, hi = -1000;
    for (int l : shownLayers())
        for (auto& n : proc.getLayer (l).notes) { lo = juce::jmin (lo, n.midi); hi = juce::jmax (hi, n.midi); }
    if (dragging && dragNote.layer >= 0) { lo = juce::jmin (lo, dragMidi); hi = juce::jmax (hi, dragMidi); }
    if (lo > hi) { lo = 57; hi = 71; }
    lo -= 2; hi += 2;
    while (hi - lo + 1 < 15) { --lo; if (hi - lo + 1 < 15) ++hi; }
    while (hi - lo + 1 > 36) { ++lo; if (hi - lo + 1 > 36) --hi; }
    r.lo = juce::jlimit (12, 100, lo);
    r.hi = juce::jlimit (r.lo + 14, 115, hi);
    r.y0 = 26.0f;
    r.y1 = (float) getHeight() - 20.0f;
    r.rowH = (r.y1 - r.y0) / (float) (r.hi - r.lo + 1);
    return r;
}

float VoiceView::rowY (const Rows& r, double m) const   { return r.y1 - ((float) (m - r.lo) + 0.5f) * r.rowH; }
int VoiceView::midiAt (const Rows& r, float y) const    { return r.lo + (int) std::floor ((r.y1 - y) / r.rowH); }

juce::Rectangle<float> VoiceView::noteRect (const Rows& r, int layer, const SungNote& n) const
{
    const float w = (float) getWidth();
    return juce::Rectangle<float>::leftTopRightBottom (axis.xOf (beatOfSec (layer, n.start), w) + 1.0f, rowY (r, n.midi) - r.rowH * 0.5f + 0.5f,
                                                       axis.xOf (beatOfSec (layer, n.end), w) - 1.0f, rowY (r, n.midi) + r.rowH * 0.5f - 0.5f);
}

VoiceView::NoteRef VoiceView::noteAt (juce::Point<float> p) const
{
    const auto r = rows();
    auto layersShown = shownLayers();
    // la capa elegida encima
    std::stable_sort (layersShown.begin(), layersShown.end(), [this] (int a, int b)
                      { return (a == proc.getCurrentLayer()) > (b == proc.getCurrentLayer()); });
    for (int l : layersShown)
    {
        const auto& notes = proc.getLayer (l).notes;
        for (int i = 0; i < (int) notes.size(); ++i)
            if (noteRect (r, l, notes[(size_t) i]).expanded (1.0f, juce::jmax (0.0f, 3.0f - r.rowH * 0.5f)).contains (p))
                return { l, i };
    }
    return {};
}

void VoiceView::paint (juce::Graphics& g)
{
    const auto box = getLocalBounds().toFloat();
    const float w = box.getWidth();
    windowBack (g, box);

    const auto& h = proc.harmony();
    const auto shown = shownLayers();
    const auto& rec = proc.getRecorder();
    const bool recording = proc.isRecording(), armed = proc.isArmed();
    const Key tone = h.key();
    const int bpb = proc.beatsPerBar();

    // ---- encabezado
    {
        juce::String left;
        if (armed)
            left = rec.waitingForPlay() ? T ("REC LISTO  ·  DALE PLAY AL DAW Y CANTA", "REC ARMED  ·  PRESS PLAY IN YOUR DAW AND SING")
                                        : T ("REC LISTO", "REC ARMED");
        else if (recording)
        {
            const int secs = (int) ((double) rec.recorded() / juce::jmax (1.0, rec.sampleRate()));
            left = T ("GRABANDO  ", "RECORDING  ") + juce::String (secs / 60) + ":" + juce::String (secs % 60).paddedLeft ('0', 2);
        }
        else if (shown.empty())
            left = T ("SIN TOMA", "NO TAKE");
        else
        {
            int count = 0;
            for (int l : shown) count += (int) proc.getLayer (l).notes.size();
            const int bars = h.numSlots() > 0 ? juce::roundToInt ((h.lastBeat() - h.firstBeat()) / bpb) : 0;
            left = T ("TOMA ", "TAKE ") + juce::String (juce::jmax (1, proc.getTakeNumber()));
            if (bars > 0) left += U ("  \xc2\xb7  ") + juce::String (bars) + (bars == 1 ? T (" COMPÁS", " BAR") : T (" COMPASES", " BARS"));
            left += U ("  \xc2\xb7  ") + juce::String (count) + (count == 1 ? T (" NOTA", " NOTE") : T (" NOTAS", " NOTES"));
            const auto& base = proc.getLayer (shown.front());
            if (base.hasTrack || ! base.notes.empty())
                left += U ("  \xc2\xb7  ") + T ("AFINACIÓN ", "TUNING ") + centsText (base.tuning) + " CENTS";
        }
        lcd (g, left, 12, 12, recording ? col::amber : col::lcd, Anchor::start, fitSize (left, 10.5f, 8.0f, 1.4f, w * 0.68f), 1.4f);
        juce::String right = singModeName ((int) proc.currentMode()) + U ("  \xe2\x86\x92  ") + T ("ACORDES", "CHORDS");
        if (proc.layersMode()) right = T ("CAPA ", "LAYER ") + juce::String (proc.getCurrentLayer() + 1) + U ("  \xc2\xb7  ") + right;
        lcd (g, right, w - 12, 12, col::lcdDim, Anchor::end, fitSize (right, 10.5f, 8.0f, 1.4f, w * 0.3f), 1.4f);
    }

    const auto r = rows();
    const float x0 = axis.xOf (axis.from, w), x1 = axis.xOf (axis.to, w);

    // ---- tramo elegido
    if (h.numSlots() > 0)
    {
        const auto& s = h.slot (proc.getFocus());
        const float a = juce::jmax (x0, axis.xOf (s.start, w)), b = juce::jmin (x1, axis.xOf (s.end, w));
        if (b > a)
        {
            g.setColour (col::lcd.withAlpha (0.05f));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (a, r.y0 - 2, b, r.y1 + 2));
        }
    }

    // ---- filas: notas de la escala más marcadas; la tónica y su acorde con nombre
    const bool minor = minorLike (tone.mode);
    const int triad[] = { tone.tonic, pcOf (tone.tonic + (minor ? 3 : 4)), pcOf (tone.tonic + 7) };
    for (int m = r.lo; m <= r.hi; ++m)
    {
        const int pc = pcOf (m);
        g.setColour (col::lcd.withAlpha (inScale (tone, pc) ? 0.07f : 0.025f));
        g.fillRect (x0, rowY (r, m) - 0.5f, x1 - x0, 1.0f);
        const bool isTonic = pc == triad[0], isTriad = isTonic || pc == triad[1] || pc == triad[2];
        if ((isTonic && r.rowH >= 3.0f) || (isTriad && r.rowH >= 5.0f))
            lcd (g, noteLabel (m, tone, true), 8, rowY (r, m), isTonic ? col::lcd : col::lcdDim, Anchor::start, juce::jmin (8.5f, 6.0f + r.rowH * 0.5f), 0.6f);
    }
    drawGrid (g, axis, w, r.y0, r.y1, bpb, (float) getHeight() - 9.0f, true);

    g.saveState();
    g.reduceClipRegion (juce::Rectangle<float>::leftTopRightBottom (x0, r.y0 - 4, x1, r.y1 + 4).toNearestInt());

    // ---- grabando: la forma de onda que va entrando
    if (recording)
    {
        const int np = rec.numLivePeaks();
        const auto* pk = rec.livePeaks();
        const double secPerPeak = inhale::Take::peakBlock / juce::jmax (1.0, rec.sampleRate());
        const double beatPerPeak = secPerPeak * proc.getBpm() / 60.0;
        const float mid = (r.y0 + r.y1) * 0.5f, half = (r.y1 - r.y0) * 0.45f;
        g.setColour (col::amber.withAlpha (0.55f));
        for (int i = 0; i < np; ++i)
        {
            const float x = axis.xOf (axis.from + i * beatPerPeak, w);
            if (x > x1) break;
            const float a = juce::jlimit (0.0f, 1.0f, pk[i]) * half;
            g.fillRect (x, mid - a, 1.0f, juce::jmax (0.5f, 2 * a));
        }
    }
    else
    {
        // ---- la curva de tu voz (detrás)
        for (int l : shown)
        {
            const auto& L = proc.getLayer (l);
            if (! L.hasTrack) continue;
            const auto& tr = L.track;
            const double bpf = PitchTrack::hopSec * proc.getBpm() / 60.0;
            const double start = layerStart (l);
            const int f0 = juce::jmax (0, (int) std::floor ((axis.from - start) / bpf) - 1);
            const int f1 = juce::jmin (tr.size(), (int) std::ceil ((axis.to - start) / bpf) + 1);
            const int stepF = juce::jmax (1, (int) ((float) (f1 - f0) / juce::jmax (1.0f, (x1 - x0) * 1.5f)));
            juce::Path curve;
            bool open = false;
            for (int f = f0; f < f1; f += stepF)
            {
                if (! tr.voiced (f) || tr.prob[(size_t) f] < 0.25f) { open = false; continue; }
                const float m = tr.midi[(size_t) f] - L.tuning / 100.0f;
                const juce::Point<float> p (axis.xOf (start + f * bpf, w), rowY (r, m));
                if (! open) { curve.startNewSubPath (p); open = true; }
                else curve.lineTo (p);
            }
            g.setColour (layerColours[l].withAlpha (l == proc.getCurrentLayer() || ! proc.layersMode() ? 0.38f : 0.22f));
            g.strokePath (curve, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved));
        }

        // ---- notas
        auto order = shown;
        std::stable_sort (order.begin(), order.end(), [this] (int a, int b)
                          { return (a == proc.getCurrentLayer()) < (b == proc.getCurrentLayer()); });
        for (int l : order)
        {
            const auto& notes = proc.getLayer (l).notes;
            const auto c = layerColours[proc.layersMode() ? l : 0];
            for (int i = 0; i < (int) notes.size(); ++i)
            {
                auto n = notes[(size_t) i];
                const bool isDrag = dragging && dragNote.layer == l && dragNote.index == i;
                if (isDrag) n.midi = dragMidi;
                const auto rr = noteRect (r, l, n);
                const bool doubtful = n.confidence < 0.5f;
                const bool hov = hoverNote.layer == l && hoverNote.index == i;
                g.setColour ((isDrag ? col::amber : c).withAlpha (doubtful ? 0.25f : hov ? 0.95f : 0.82f));
                g.fillRoundedRectangle (rr, 1.5f);
                if (doubtful)
                {
                    g.setColour (c.withAlpha (0.6f));
                    const float dashes[] = { 2.0f, 2.0f };
                    juce::Path p, d;
                    p.addRoundedRectangle (rr, 1.5f);
                    juce::PathStrokeType (0.8f).createDashedStroke (d, p, dashes, 2);
                    g.fillPath (d);
                }
                if (isDrag)
                    lcd (g, noteLabel (n.midi, tone, true), rr.getRight() + 4, rr.getCentreY(), col::amber, Anchor::start, 9.0f, 0.6f);
            }
        }
    }

    // ---- cabezal
    const double pb = proc.getPlayBeat();
    if (pb >= axis.from && pb <= axis.to)
    {
        const float px = axis.xOf (pb, w);
        g.setColour (col::inkHi.withAlpha (0.9f));
        g.fillRect (px - 0.5f, r.y0 - 4, 1.2f, r.y1 - r.y0 + 8);
    }
    g.restoreState();

    // ---- estados
    if (proc.isAnalysing())
    {
        const bool blink = (juce::Time::getMillisecondCounter() / 450) % 2 == 0;
        lcd (g, T ("ESCUCHANDO TU VOZ…", "LISTENING TO YOUR VOICE…"), w * 0.5f, (r.y0 + r.y1) * 0.5f,
             col::amber.withAlpha (blink ? 1.0f : 0.55f), Anchor::middle, 12.0f, 2.0f);
    }
    else if (shown.empty() && ! recording)
    {
        lcd (g, T ("PULSA REC Y CANTA LO QUE TIENES EN LA CABEZA", "PRESS REC AND SING WHAT'S IN YOUR HEAD"), w * 0.5f,
             (r.y0 + r.y1) * 0.5f - 8, col::lcd, Anchor::middle, 11.0f, 1.6f);
        lcd (g, T ("O SUELTA AQUÍ UN AUDIO DE TU VOZ", "OR DROP AN AUDIO FILE OF YOUR VOICE HERE"), w * 0.5f,
             (r.y0 + r.y1) * 0.5f + 10, col::lcdDim, Anchor::middle, 9.5f, 1.4f);
    }
    else if (! recording && ! armed && h.numSlots() == 0 && ! shown.empty())
        lcd (g, T ("NO SE OYEN NOTAS CLARAS: CANTA MÁS CERCA DEL MICRO", "NO CLEAR NOTES: SING CLOSER TO THE MIC"), w * 0.5f,
             (r.y0 + r.y1) * 0.5f, col::amber, Anchor::middle, 10.5f, 1.4f);

    if (dropHover)
    {
        g.setColour (col::amber.withAlpha (0.8f));
        g.drawRoundedRectangle (box.reduced (3.0f), 3.0f, 1.5f);
    }
    windowFront (g, box);
}

void VoiceView::mouseMove (const juce::MouseEvent& e)
{
    const auto n = noteAt (e.position);
    if (n.layer != hoverNote.layer || n.index != hoverNote.index)
    {
        hoverNote = n;
        setMouseCursor (n.layer >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void VoiceView::mouseDown (const juce::MouseEvent& e)
{
    dragging = panning = false;
    dragNote = noteAt (e.position);
    if (e.mods.isPopupMenu())
    {
        if (dragNote.layer >= 0) showNoteMenu (dragNote);
        dragNote = {};
        return;
    }
    if (dragNote.layer >= 0)
    {
        dragMidi = proc.getLayer (dragNote.layer).notes[(size_t) dragNote.index].midi;
        return;
    }
    panning = true;
    panFrom = axis.from;
}

void VoiceView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragNote.layer >= 0)
    {
        const auto r = rows();
        const int orig = proc.getLayer (dragNote.layer).notes[(size_t) dragNote.index].midi;
        const int m = juce::jlimit (24, 100, orig + juce::roundToInt (-(float) e.getDistanceFromDragStartY() / r.rowH));
        if (m != dragMidi || ! dragging)
        {
            dragMidi = m;
            dragging = true;
            repaint();
        }
        return;
    }
    if (panning && std::abs (e.getDistanceFromDragStartX()) > 3)
    {
        const double span = axis.span();
        const double perPx = span / juce::jmax (1.0f, (float) getWidth() - TimeAxis::gutter - TimeAxis::rightPad);
        const double nf = panFrom - e.getDistanceFromDragStartX() * perPx;
        axis.from = nf;
        axis.to = nf + span;
        if (onChanged) onChanged();
    }
}

void VoiceView::mouseUp (const juce::MouseEvent& e)
{
    if (dragNote.layer >= 0)
    {
        const auto ref = dragNote;
        const int orig = proc.getLayer (ref.layer).notes[(size_t) ref.index].midi;
        const bool moved = dragging && dragMidi != orig;
        dragging = false;
        dragNote = {};
        if (moved)
        {
            proc.moveNote (ref.layer, ref.index, dragMidi);
            if (onMessage) onMessage (T ("NOTA CORREGIDA: ", "NOTE FIXED: ") + noteLabel (dragMidi, proc.harmony().key(), true));
        }
        else
        {
            // clic en una nota: su tramo
            const auto& n = proc.getLayer (ref.layer).notes[(size_t) ref.index];
            const double b = beatOfSec (ref.layer, n.start);
            const auto& h = proc.harmony();
            for (int i = 0; i < h.numSlots(); ++i)
                if (b >= h.slot (i).start - 1.0e-6 && b < h.slot (i).end) { proc.setFocus (i); break; }
        }
        if (onChanged) onChanged();
        repaint();
        return;
    }
    if (panning && std::abs (e.getDistanceFromDragStartX()) <= 3)
    {
        const double b = axis.beatAt (e.position.x, (float) getWidth());
        const auto& h = proc.harmony();
        for (int i = 0; i < h.numSlots(); ++i)
            if (b >= h.slot (i).start && b < h.slot (i).end) { proc.setFocus (i); if (onChanged) onChanged(); break; }
    }
    panning = false;
}

void VoiceView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (noteAt (e.position).layer < 0 && onFit) onFit();
}

void VoiceView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wd)
{
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        const double centre = axis.beatAt (e.position.x, (float) getWidth());
        const double f = wd.deltaY > 0 ? 0.8 : 1.25;
        const double span = juce::jlimit (2.0, 512.0, axis.span() * f);
        const double t = (centre - axis.from) / juce::jmax (1.0e-6, axis.span());
        axis.from = centre - t * span;
        axis.to = axis.from + span;
    }
    else
    {
        const float d = std::abs (wd.deltaX) > std::abs (wd.deltaY) ? wd.deltaX : wd.deltaY;
        axis.scroll (-d * axis.span() * 0.25);
    }
    if (onChanged) onChanged();
}

void VoiceView::showNoteMenu (NoteRef ref)
{
    juce::PopupMenu m;
    m.addItem (1, T ("Subir una octava", "Up an octave"));
    m.addItem (2, T ("Bajar una octava", "Down an octave"));
    m.addSeparator();
    m.addItem (3, T ("Borrar la nota", "Delete the note"));
    juce::Component::SafePointer<VoiceView> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe, ref] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& p = safe->proc;
        if (ref.layer < 0 || ref.index >= (int) p.getLayer (ref.layer).notes.size()) return;
        const int m0 = p.getLayer (ref.layer).notes[(size_t) ref.index].midi;
        if (r == 1) p.moveNote (ref.layer, ref.index, m0 + 12);
        if (r == 2) p.moveNote (ref.layer, ref.index, m0 - 12);
        if (r == 3) p.deleteNote (ref.layer, ref.index);
        if (safe->onChanged) safe->onChanged();
        safe->repaint();
    });
}

// ===================================================================================== ACORDES
void ChordsView::refresh()
{
    perf = proc.hasChords() ? proc.harmony().performance() : std::vector<NoteEvent>();
    repaint();
}

int ChordsView::slotAt (float x) const
{
    const auto& h = proc.harmony();
    const double b = axis.beatAt (x, (float) getWidth());
    for (int i = 0; i < h.numSlots(); ++i)
        if (b >= h.slot (i).start && b < h.slot (i).end) return i;
    return -1;
}

void ChordsView::paint (juce::Graphics& g)
{
    const auto box = getLocalBounds().toFloat();
    const float w = box.getWidth();
    windowBack (g, box);
    const auto& h = proc.harmony();
    const Key tone = h.key();
    const int grooves = proc.numGrooves();
    const bool genreRhythm = juce::roundToInt (proc.apvts.getRawParameterValue (pid::rhythm)->load()) == 2;

    lcd (g, T ("ACORDE", "CHORD"), 8, 26, col::lcdDim, Anchor::start, 7.5f, 0.8f);
    lcd (g, genreRhythm && grooves > 1 ? T ("GOLPE ", "HITS ") + juce::String (proc.getGroove() + 1) : T ("GOLPE", "HITS"),
         8, 64, genreRhythm && grooves > 1 ? col::lcd : col::lcdDim, Anchor::start, 7.5f, 0.8f);
    lcd (g, T ("BAJO", "BASS"), 8, 79, col::lcdDim, Anchor::start, 7.5f, 0.8f);

    const float x0 = axis.xOf (axis.from, w), x1 = axis.xOf (axis.to, w);
    if (h.numSlots() == 0)
    {
        drawGrid (g, axis, w, 7, 52, proc.beatsPerBar(), 0, false);
        lcd (g, T ("AQUÍ APARECEN LOS ACORDES DE LO QUE CANTES", "THE CHORDS FOR WHAT YOU SING SHOW UP HERE"),
             (x0 + x1) * 0.5f, 30, col::lcdDim, Anchor::middle, 10.0f, 1.4f);
        windowFront (g, box);
        return;
    }

    g.saveState();
    g.reduceClipRegion (juce::Rectangle<float>::leftTopRightBottom (x0 - 2, 0, x1 + 2, box.getBottom()).toNearestInt());
    const int focus = proc.getFocus();
    for (int i = 0; i < h.numSlots(); ++i)
    {
        const auto& s = h.slot (i);
        const float a = axis.xOf (s.start, w), b = axis.xOf (s.end, w);
        if (b < x0 || a > x1) continue;
        const bool isFocus = i == focus;
        const auto blk = juce::Rectangle<float>::leftTopRightBottom (a + 2, 7, b - 2, 52);
        g.setColour ((isFocus ? col::amber : col::lcd).withAlpha (isFocus ? 0.12f : 0.06f));
        g.fillRoundedRectangle (blk, 2.5f);
        g.setColour ((isFocus ? col::amber : col::lcd).withAlpha (isFocus ? 0.9f : h.isUserChoice (i) ? 0.45f : 0.22f));
        g.drawRoundedRectangle (blk, 2.5f, isFocus ? 1.4f : 1.0f);

        const auto name = chordSymbolIn (h.chordAt (i), tone);
        const float bw = blk.getWidth();
        const float size = fitSize (name, 15.5f, 7.5f, 0.3f, bw - 6.0f);
        text (g, name, blk.getCentreX(), blk.getY() + 17, size, isFocus ? col::amber : col::lcd, Anchor::middle, 0.3f, true, false);
        const auto roman = romanOf (h.chordAt (i), tone);
        if (bw > 24.0f)
            text (g, roman, blk.getCentreX(), blk.getY() + 35, fitSize (roman, 8.5f, 6.0f, 0.6f, bw - 4.0f), col::lcdDim, Anchor::middle, 0.6f, true, false);
        if (h.isLocked (i) && bw > 30.0f) lockGlyph (g, blk.getRight() - 12, blk.getY() + 4, isFocus ? col::amber : col::lcdDim);
    }

    // golpes (el ritmo de los acordes) y bajo
    double lastStart = -1.0e9;
    for (auto& e : perf)
    {
        if (e.track != NoteEvent::chords || std::abs (e.start - lastStart) < 1.0e-4) continue;
        lastStart = e.start;
        const float a = axis.xOf (e.start, w), b = axis.xOf (juce::jmin (e.end, e.start + 1.5), w);
        if (b < x0 || a > x1) continue;
        g.setColour (col::lcd.withAlpha (0.55f));
        g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (a + 1.0f, 61, juce::jmax (a + 2.5f, b - 1.0f), 67), 1.0f);
    }
    for (int i = 0; i < h.numSlots(); ++i)
    {
        const auto& s = h.slot (i);
        const float a = axis.xOf (s.start, w), b = axis.xOf (s.end, w);
        if (b < x0 || a > x1) continue;
        const auto bn = noteLabel (h.bassAt (i), tone, false);
        if (b - a > 22.0f) lcd (g, bn, a + 5, 79, col::lcdDim, Anchor::start, fitSize (bn, 8.5f, 6.5f, 0.8f, b - a - 8.0f), 0.8f);
    }
    for (auto& e : perf)
    {
        if (e.track != NoteEvent::bass) continue;
        const float a = axis.xOf (e.start, w), b = axis.xOf (e.end, w);
        if (b < x0 || a > x1) continue;
        // a la derecha del nombre del bajo
        float left = a + 1.0f;
        for (int i = 0; i < h.numSlots(); ++i)
            if (std::abs (h.slot (i).start - e.start) < 1.0e-4) { left = a + 26.0f; break; }
        if (b - 1.0f > left)
        {
            g.setColour (col::lcd.withAlpha (0.3f));
            g.fillRect (left, 79.0f, b - 1.0f - left, 1.0f);
        }
    }

    const double pb = proc.getPlayBeat();
    if (pb >= axis.from && pb <= axis.to)
    {
        const float px = axis.xOf (pb, w);
        g.setColour (col::inkHi.withAlpha (0.9f));
        g.fillRect (px - 0.5f, 4.0f, 1.2f, box.getHeight() - 8.0f);
    }
    g.restoreState();
    windowFront (g, box);
}

void ChordsView::mouseDown (const juce::MouseEvent& e)
{
    if (e.position.x < TimeAxis::gutter && e.position.y > 54 && e.position.y < 72)
    {
        // GOLPE: el siguiente ritmo del género
        if (juce::roundToInt (proc.apvts.getRawParameterValue (pid::rhythm)->load()) != 2)
        {
            if (onMessage) onMessage (T ("PON EL RITMO EN GÉNERO PARA ELEGIR SUS GOLPES", "SET RHYTHM TO GENRE TO PICK ITS HITS"));
            return;
        }
        proc.setGroove (proc.getGroove() + 1);
        if (onMessage) onMessage (T ("GOLPE ", "HITS ") + juce::String (proc.getGroove() + 1) + T (" DE ", " OF ") + juce::String (proc.numGrooves()));
        if (onChanged) onChanged();
        return;
    }
    const int s = slotAt (e.position.x);
    if (s < 0) return;
    if (e.mods.isPopupMenu()) { proc.setFocus (s); if (onChanged) onChanged(); showMenu (s); return; }
    proc.setFocus (s);
    proc.audition (s);
    if (onChanged) onChanged();
}

void ChordsView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int s = slotAt (e.position.x);
    if (s < 0 || e.mods.isPopupMenu()) return;
    proc.toggleLock (s);
    if (onMessage) onMessage (proc.harmony().isLocked (s) ? T ("ACORDE FIJADO", "CHORD LOCKED") : T ("ACORDE SUELTO", "CHORD UNLOCKED"));
    if (onChanged) onChanged();
}

void ChordsView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wd)
{
    const float d = std::abs (wd.deltaX) > std::abs (wd.deltaY) ? wd.deltaX : wd.deltaY;
    juce::ignoreUnused (e);
    axis.scroll (-d * axis.span() * 0.25);
    if (onChanged) onChanged();
}

void ChordsView::showMenu (int s)
{
    const auto& h = proc.harmony();
    if (s < 0 || s >= h.numSlots()) return;
    juce::PopupMenu m;
    const auto& opts = h.optionsAt (s);
    const char* kindsEs[] = { "SEGURA", "CON COLOR", "ATREVIDA" };
    const char* kindsEn[] = { "SAFE", "COLOURFUL", "BOLD" };
    for (int k = 0; k < 3; ++k)
    {
        if (! opts[(size_t) k].chord.valid()) continue;
        const int kind = (int) opts[(size_t) k].kind;
        m.addItem (1 + k, chordSymbolIn (opts[(size_t) k].chord, h.key()) + "   (" + T (kindsEs[kind], kindsEn[kind]) + "  "
                              + juce::String (opts[(size_t) k].percent) + "%)", true, opts[(size_t) k].chord == h.chordAt (s));
    }
    m.addSeparator();
    m.addItem (10, h.isLocked (s) ? T ("Soltar", "Unlock") : T ("Fijar", "Lock"));
    m.addItem (11, T ("Sorpréndeme", "Surprise me"));
    m.addItem (12, T ("Más como este", "More like this"));
    m.addItem (13, T ("Escuchar", "Listen"));
    juce::Component::SafePointer<ChordsView> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe, s] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& p = safe->proc;
        if (r >= 1 && r <= 3) p.chooseOption (s, r - 1);
        if (r == 10) p.toggleLock (s);
        if (r == 11 && ! p.surprise (s) && safe->onMessage) safe->onMessage (T ("NO HAY OTRO QUE ENCAJE AQUÍ", "NOTHING ELSE FITS HERE"));
        if (r == 12) p.moreLikeThis (s);
        if (r == 13) p.audition (s);
        if (safe->onChanged) safe->onChanged();
    });
}

// ===================================================================================== PROGRESIONES
std::vector<int> LibraryView::visibleEntries() const
{
    std::vector<int> v;
    const auto& lib = proc.harmony().library();
    for (int i = 0; i < (int) lib.size(); ++i)
        if ((tab == 1) == (lib[(size_t) i].progression == nullptr)) v.push_back (i);
    return v;
}

int LibraryView::rowAt (float y) const
{
    if (y < top) return -1;
    const int r = (int) ((y - top) / rowH);
    const int idx = r + scroll;
    return idx < (int) visibleEntries().size() ? idx : -1;
}

bool LibraryView::isCurrent (const LibraryMatch& m) const
{
    const auto& h = proc.harmony();
    if (h.numSlots() < 2 || m.chords.empty()) return false;
    for (int i = 0; i < h.numSlots(); ++i)
        if (h.chordAt (i).root != m.chords[(size_t) i % m.chords.size()].root) return false;
    return true;
}

void LibraryView::paint (juce::Graphics& g)
{
    const auto box = getLocalBounds().toFloat();
    const float W = box.getWidth();
    windowBack (g, box);
    const auto& h = proc.harmony();
    const auto& lib = h.library();
    const Key tone = h.key();

    const float hx = 12, hy = 13;
    const auto first = T ("GANADORAS", "HIT LIST"), second = T ("MÍAS", "MINE");
    lcd (g, first, hx, hy, tab == 0 ? col::lcd : col::lcdDim, Anchor::start, 10.0f, 1.3f);
    const float sx = hx + textWidth (first, 10.0f, 1.3f) + 8;
    lcd (g, U ("\xc2\xb7  ") + second, sx, hy, tab == 1 ? col::lcd : col::lcdDim, Anchor::start, 10.0f, 1.3f);
    const auto entries = visibleEntries();
    if (tab == 0 && h.numSlots() > 0)
        lcd (g, juce::String (h.libraryFits()) + T (" ENCAJAN", " FIT"), W - 12, hy, col::lcdDim, Anchor::end, 9.5f, 1.2f);
    else
        lcd (g, juce::String ((int) entries.size()), W - 12, hy, col::lcdDim, Anchor::end, 9.5f, 1.2f);
    g.setColour (col::lcd.withAlpha (0.12f));
    g.fillRect (8.0f, 25.0f, W - 16, 1.0f);

    if (entries.empty())
    {
        const auto a = tab == 1 ? T ("TODAVÍA NO HAS GUARDADO NINGUNA", "YOU HAVEN'T SAVED ANY YET") : T ("SIN PROGRESIONES", "NO PROGRESSIONS");
        const auto b = tab == 1 ? T ("PULSA FAVORITA PARA GUARDAR LA TUYA", "PRESS FAVOURITE TO SAVE YOURS") : juce::String();
        lcd (g, a, W * 0.5f, 120, col::lcdDim, Anchor::middle, 9.0f, 1.2f);
        lcd (g, b, W * 0.5f, 138, col::lcdDim, Anchor::middle, 8.5f, 1.2f);
        windowFront (g, box);
        return;
    }

    scroll = juce::jlimit (0, juce::jmax (0, (int) entries.size() - 6), scroll);
    g.saveState();
    g.reduceClipRegion (juce::Rectangle<int> (0, (int) top, (int) W, getHeight() - (int) top - 2));
    for (int row = 0; row < 7; ++row)
    {
        const int idx = row + scroll;
        if (idx >= (int) entries.size()) break;
        const auto& m = lib[(size_t) entries[(size_t) idx]];
        const float y = top + rowH * (float) row;
        const bool current = isCurrent (m);
        if (current || idx == hover)
        {
            g.setColour (col::lcd.withAlpha (current ? 0.09f : 0.05f));
            g.fillRoundedRectangle (5, y + 1, W - 10, rowH - 2, 2.0f);
        }
        const bool top1 = idx == 0 && tab == 0 && h.numSlots() > 0;
        lcd (g, juce::String (idx + 1), 13, y + 12, current || top1 ? col::amber : col::lcdDim, Anchor::start, 10.0f, 0.5f);

        // función (romanos en la tónica 0) y acordes en tu tono
        const Key rel { 0, m.minor ? Mode::minor : Mode::major };
        const auto& relChords = m.progression != nullptr ? m.progression->chords : h.getFavourites()[(size_t) m.favourite].chords;
        juce::StringArray romans;
        for (size_t k = 0; k < relChords.size() && k < 4; ++k) romans.add (romanOf (relChords[k], rel));
        auto romanLine = romans.joinIntoString (U ("  \xe2\x80\x93  "));
        if (relChords.size() > 4) romanLine += U ("  \xe2\x80\xa6");
        lcd (g, romanLine, 30, y + 12, col::lcd, Anchor::start, fitSize (romanLine, 10.5f, 7.5f, 0.4f, W - 30 - 54), 0.4f);
        if (h.numSlots() > 0)                                  // sin nada cantado no hay encaje que mostrar
            lcd (g, juce::String (m.percent) + "%", W - 12, y + 12, current || top1 ? col::amber : col::lcd, Anchor::end, 10.5f, 0.6f);

        juce::StringArray names;
        for (size_t k = 0; k < m.chords.size() && k < 4; ++k) names.add (chordSymbolIn (m.chords[k], tone));
        const auto nameLine = names.joinIntoString (U (" \xc2\xb7 "));
        const float ns = fitSize (nameLine, 8.5f, 7.0f, 0.6f, W - 30 - 60);
        lcd (g, nameLine, 30, y + 27, col::lcdDim, Anchor::start, ns, 0.6f);
        if (m.progression != nullptr)
        {
            const auto& tags = tagIds();
            const auto& tg = tags[(size_t) juce::jlimit (0, (int) tags.size() - 1, m.tag)];
            const auto tag = U (english() ? tg.en : tg.es);
            const float tx = 38 + textWidth (nameLine, ns, 0.6f);
            if (tx + textWidth (tag, 7.5f, 1.0f) < W - 52)
                lcd (g, tag, tx, y + 27, col::lcdDim.withAlpha (0.8f), Anchor::start, 7.5f, 1.0f);
            for (int d = 0; d < 5; ++d)
            {
                const float cx = W - 46 + 8.0f * (float) d;
                g.setColour (col::lcd.withAlpha (d < m.hits ? 0.75f : 0.15f));
                g.fillEllipse (cx - 2.2f, y + 27 - 2.2f, 4.4f, 4.4f);
            }
        }
        else
        {
            const auto gn = genre (juce::jlimit (0, numGenres() - 1, h.getFavourites()[(size_t) m.favourite].genre)).name (english());
            lcd (g, gn, W - 12, y + 27, col::lcdDim.withAlpha (0.8f), Anchor::end, 7.5f, 1.0f);
        }
    }
    g.restoreState();

    // barra de desplazamiento
    if ((int) entries.size() > 6)
    {
        const float trackH = box.getHeight() - top - 8;
        const float th = juce::jmax (14.0f, trackH * 6.0f / (float) entries.size());
        const float ty = top + (trackH - th) * (float) scroll / (float) juce::jmax (1, (int) entries.size() - 6);
        g.setColour (col::lcd.withAlpha (0.18f));
        g.fillRoundedRectangle (W - 4.5f, ty, 2.0f, th, 1.0f);
    }
    windowFront (g, box);
}

void LibraryView::mouseMove (const juce::MouseEvent& e)
{
    const int r = rowAt (e.position.y);
    if (r != hover) { hover = r; repaint(); }
}

void LibraryView::mouseDown (const juce::MouseEvent& e)
{
    if (e.position.y < 25.0f)
    {
        const float split = 12 + textWidth (T ("GANADORAS", "HIT LIST"), 10.0f, 1.3f) + 4;
        const int t = e.position.x < split ? 0 : 1;
        if (t != tab) { tab = t; scroll = 0; repaint(); }
        return;
    }
    const int r = rowAt (e.position.y);
    if (r < 0) return;
    const auto entries = visibleEntries();
    const int libIndex = entries[(size_t) r];
    const auto& m = proc.harmony().library()[(size_t) libIndex];
    if (e.mods.isPopupMenu() && m.progression == nullptr)
    {
        const int fav = m.favourite;
        juce::PopupMenu menu;
        menu.addItem (1, T ("Quitar de MÍAS", "Remove from MINE"));
        juce::Component::SafePointer<LibraryView> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe, fav] (int res)
        {
            if (safe == nullptr || res != 1) return;
            safe->proc.removeFavourite (fav);
            if (safe->onChanged) safe->onChanged();
            safe->repaint();
        });
        return;
    }
    if (! proc.hasChords())
    {
        if (onMessage) onMessage (T ("PRIMERO CANTA ALGO: LA PROGRESIÓN SE APLICA A TU MELODÍA", "SING SOMETHING FIRST: THE PROGRESSION GOES OVER YOUR MELODY"));
        return;
    }
    juce::StringArray names;
    for (size_t k = 0; k < m.chords.size() && k < 4; ++k) names.add (chordSymbolIn (m.chords[k], proc.harmony().key()));
    proc.applyLibrary (libIndex);
    if (onMessage) onMessage (T ("APLICADA: ", "APPLIED: ") + names.joinIntoString (U (" \xc2\xb7 ")));
    if (onChanged) onChanged();
}

void LibraryView::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wd)
{
    const int n = (int) visibleEntries().size();
    scroll = juce::jlimit (0, juce::jmax (0, n - 6), scroll + (wd.deltaY > 0 ? -1 : 1));
    repaint();
}

// ===================================================================================== OPCIONES
juce::Rectangle<float> OptionCards::card (int i) const
{
    const float gap = 11.0f, w = ((float) getWidth() - 2 * gap) / 3.0f;
    return { (w + gap) * (float) i, 0.0f, w, (float) getHeight() };
}

void OptionCards::paint (juce::Graphics& g)
{
    const auto& h = proc.harmony();
    const bool has = h.numSlots() > 0;
    const int f = proc.getFocus();
    const char* kindsEs[] = { "SEGURA", "CON COLOR", "ATREVIDA" };
    const char* kindsEn[] = { "SAFE", "COLOURFUL", "BOLD" };
    for (int i = 0; i < 3; ++i)
    {
        const auto c = card (i);
        key (g, c, {}, 11.0f, 1.0f, false, false, has);
        if (! has)
        {
            text (g, juce::String (i + 1) + U ("  \xc2\xb7  ") + T (kindsEs[i], kindsEn[i]), c.getX() + 10, c.getY() + 11, 8.5f,
                  col::ink.withMultipliedAlpha (0.5f), Anchor::start, 1.3f);
            text (g, U ("\xe2\x80\x94"), c.getCentreX(), c.getY() + 30, 18.0f, col::ink.withMultipliedAlpha (0.4f), Anchor::middle, 0.3f);
            continue;
        }
        const auto& o = h.optionsAt (f)[(size_t) i];
        if (! o.chord.valid()) continue;
        const int kind = (int) o.kind;
        const bool lit = o.chord == h.chordAt (f);
        const auto ink = lit ? col::amber : col::ink;
        text (g, juce::String (i + 1) + U ("  \xc2\xb7  ") + T (kindsEs[kind], kindsEn[kind]), c.getX() + 10, c.getY() + 11, 8.5f,
              ink.withMultipliedAlpha (0.85f), Anchor::start, 1.3f);
        const auto name = chordSymbolIn (o.chord, h.key());
        text (g, name, c.getCentreX(), c.getY() + 30, fitSize (name, 18.0f, 10.0f, 0.3f, c.getWidth() - 12), lit ? col::amber : col::inkHi,
              Anchor::middle, 0.3f);
        const auto sub = romanOf (o.chord, h.key()) + U ("  \xc2\xb7  ") + juce::String (o.percent) + "%";
        text (g, sub, c.getCentreX(), c.getBottom() - 10, fitSize (sub, 8.5f, 6.5f, 1.0f, c.getWidth() - 10), col::ink.withMultipliedAlpha (0.6f),
              Anchor::middle, 1.0f);
    }
}

void OptionCards::mouseDown (const juce::MouseEvent& e)
{
    if (! proc.hasChords()) return;
    for (int i = 0; i < 3; ++i)
        if (card (i).contains (e.position))
        {
            proc.chooseOption (proc.getFocus(), i);
            if (onChanged) onChanged();
            return;
        }
}

// ===================================================================================== TECLADO
void PianoView::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    windowBack (g, r);
    const auto& h = proc.harmony();
    const int f = proc.getFocus();

    std::vector<int> voices;
    std::vector<int> sung;
    juce::String head;
    if (h.numSlots() > 0)
    {
        voices = h.voicingAt (f);
        const auto& sl = h.slot (f);
        const SlotNote* main = nullptr;
        for (auto& n : sl.notes) if (main == nullptr || n.anchor || (! main->anchor && n.weight > main->weight)) main = &n;
        if (main != nullptr) sung.push_back (main->midi);
        const Key k = h.key();
        head = chordSymbolIn (h.chordAt (f), k) + "   ";
        for (int v : voices) head += noteLabel (v, k, false) + "  ";
        lcd (g, head, 12, 12, col::lcd, Anchor::start, fitSize (head, 10.5f, 8.0f, 1.0f, r.getWidth() * 0.55f), 1.0f);
        if (! sung.empty())
            lcd (g, T ("+  TU NOTA: ", "+  YOUR NOTE: ") + noteLabel (sung.front(), k, false),
                 16 + textWidth (head, fitSize (head, 10.5f, 8.0f, 1.0f, r.getWidth() * 0.55f), 1.0f), 12, col::amber, Anchor::start, 10.0f, 1.0f);
        lcd (g, T ("ACORDE ", "CHORD ") + juce::String (f + 1) + T (" DE ", " OF ") + juce::String (h.numSlots()), r.getRight() - 12, 12,
             col::lcdDim, Anchor::end, 9.5f, 1.2f);
    }
    else
        lcd (g, T ("EL ACORDE ELEGIDO, NOTA POR NOTA", "THE SELECTED CHORD, NOTE BY NOTE"), 12, 12, col::lcdDim, Anchor::start, 10.0f, 1.0f);

    // rango: de DO a DO, al menos 3 octavas, con las voces y tu nota dentro
    int lo = 48, hi = 83;
    if (! voices.empty())
    {
        int mn = 200, mx = -1;
        for (int v : voices) { mn = juce::jmin (mn, v); mx = juce::jmax (mx, v); }
        for (int s : sung)   { mn = juce::jmin (mn, s); mx = juce::jmax (mx, s); }
        lo = 12 * (mn / 12);
        hi = juce::jmax (lo + 35, 12 * (mx / 12) + 11);
        if (hi - lo + 1 > 48) hi = lo + 47;
    }
    const int octaves = (hi - lo + 1) / 12;
    const int numWhite = octaves * 7;
    const float kx0 = r.getX() + 8, kx1 = r.getRight() - 8, ky0 = r.getY() + 24, ky1 = r.getBottom() - 7;
    const float ww = (kx1 - kx0) / (float) numWhite;
    static const int whitePc[] = { 0, 2, 4, 5, 7, 9, 11 };
    auto isLit = [&] (int m) { return std::find (voices.begin(), voices.end(), m) != voices.end(); };
    auto isSung = [&] (int m) { return std::find (sung.begin(), sung.end(), m) != sung.end(); };
    const Key k = h.key();

    for (int i = 0; i < numWhite; ++i)
    {
        const int m = lo + 12 * (i / 7) + whitePc[i % 7];
        const juce::Rectangle<float> kr { kx0 + ww * (float) i + 0.5f, ky0, ww - 1.0f, ky1 - ky0 };
        const bool lit = isLit (m), mine = isSung (m);
        g.setColour (mine ? col::amber : lit ? col::lcd : juce::Colour (0xff2b3138));
        g.fillRoundedRectangle (kr, 1.5f);
        if (lit || mine)
            text (g, noteLabel (m, k, false), kr.getCentreX(), kr.getBottom() - 9, juce::jmin (7.5f, ww * 0.45f), col::window, Anchor::middle, 0.2f, true, false);
        else if (m % 12 == 0)
            text (g, noteLabel (m, k, true), kr.getCentreX(), kr.getBottom() - 9, juce::jmin (7.0f, ww * 0.42f), col::lcdDim, Anchor::middle, 0.2f, true, false);
    }
    for (int i = 0; i < numWhite; ++i)
    {
        const int pc = whitePc[i % 7];
        if (pc == 4 || pc == 11) continue;
        const int m = lo + 12 * (i / 7) + pc + 1;
        const juce::Rectangle<float> kr { kx0 + ww * ((float) i + 1.0f) - ww * 0.31f, ky0, ww * 0.62f, (ky1 - ky0) * 0.6f };
        g.setColour (isSung (m) ? col::amber : isLit (m) ? col::lcd : juce::Colour (0xff0b0d10));
        g.fillRoundedRectangle (kr, 1.2f);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.drawRoundedRectangle (kr, 1.2f, 0.8f);
    }
    windowFront (g, r);
}

// ===================================================================================== POR QUÉ
void WhyView::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    windowBack (g, r);
    const auto& h = proc.harmony();
    auto s = h.numSlots() > 0 ? h.explain (proc.getFocus(), english())
                              : T ("AQUÍ VERÁS POR QUÉ FUNCIONA CADA ACORDE", "HERE YOU'LL SEE WHY EACH CHORD WORKS");
    const float size = fitSize (s, 10.5f, 7.0f, 1.3f, r.getWidth() - 24);
    lcd (g, s, r.getCentreX(), r.getCentreY(), h.numSlots() > 0 ? col::lcd : col::lcdDim, Anchor::middle, size, 1.3f);
    windowFront (g, r);
}
} // namespace hum::ui
