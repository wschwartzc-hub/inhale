#include "ExDisplays.h"
#include "I18n.h"
#include "Catalog.h"

namespace exhale::ui
{
using inhale::T;
using inhale::english;
using inhale::Take;
using inhale::Recorder;

juce::String joinBits (const juce::StringArray& bits)
{
    juce::StringArray b;
    for (auto& s : bits) if (s.isNotEmpty()) b.add (s);
    return b.joinIntoString (juce::String::fromUTF8 ("  \xc2\xb7  "));
}

juce::String regionTitle (const RegionFx& f)
{
    // ECO lleva el nombre de la familia (DIGITAL solo no dice nada)
    return f.family == 0 ? familyName (0) + " " + effectName (0, f.effect) : effectName (f.family, f.effect);
}

namespace
{
    juce::Path mirrored (const std::vector<float>& amp, float xStart, float yc, float h, float minA = 0.012f)
    {
        juce::Path p;
        const int n = (int) amp.size();
        if (n == 0) return p;
        for (int i = 0; i < n; ++i)
        {
            const float a = juce::jlimit (minA, 1.0f, amp[(size_t) i]);
            if (i == 0) p.startNewSubPath (xStart, yc - a * h); else p.lineTo (xStart + (float) i, yc - a * h);
        }
        for (int i = n - 1; i >= 0; --i)
            p.lineTo (xStart + (float) i, yc + juce::jlimit (minA, 1.0f, amp[(size_t) i]) * h);
        p.closeSubPath();
        return p;
    }

    juce::String secondsText (double s)   { return juce::String (s, s < 10.0 ? 2 : 1) + " S"; }

    bool hasAudioExtension (const juce::String& f)
    {
        return juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;m4a;caf");
    }
}

// =========================================================================================== TOMA
void TakeView::viewRange (double& start, double& len) const
{
    auto t = proc.getTake();
    const double total = t != nullptr ? (double) t->length() : 1.0;
    if (viewLen <= 0.0 || viewLen >= total) { start = 0; len = total; return; }
    len = viewLen;
    start = juce::jlimit (0.0, total - len, viewStart);
}

double TakeView::sampleAtX (float x) const
{
    double s, l;
    viewRange (s, l);
    const float x1 = (float) getWidth() - 16.0f;
    return s + (x - x0) / (x1 - x0) * l;
}

float TakeView::xOfSample (double smp) const
{
    double s, l;
    viewRange (s, l);
    const float x1 = (float) getWidth() - 16.0f;
    return x0 + (float) ((smp - s) / l) * (x1 - x0);
}

int TakeView::regionAt (double sample) const
{
    const auto& slots = proc.getSlots();
    for (int i = 0; i < (int) slots.size(); ++i)
        if (sample >= (double) slots[(size_t) i].region.start && sample < (double) slots[(size_t) i].region.end) return i;
    return -1;
}

int TakeView::handleAt (float x, float y, bool& isStart) const
{
    const int f = proc.getFocus();
    const auto& slots = proc.getSlots();
    if (f < 0 || f >= (int) slots.size() || y < 26.0f) return -1;
    const float xa = xOfSample ((double) slots[(size_t) f].region.start), xb = xOfSample ((double) slots[(size_t) f].region.end);
    const float tol = juce::jmin (6.0f, (xb - xa) * 0.3f + 2.0f);
    if (std::abs (x - xb) <= tol) { isStart = false; return f; }
    if (std::abs (x - xa) <= tol) { isStart = true; return f; }
    return -1;
}

int TakeView::wordAt (double sample) const
{
    auto t = proc.getTake();
    if (t == nullptr) return -1;
    for (int i = 0; i < (int) t->words.size(); ++i)
        if (sample >= (double) t->words[(size_t) i].start && sample < (double) t->wordEnd (i)) return i;
    return -1;
}

void TakeView::markWord (int w)
{
    auto t = proc.getTake();
    if (t == nullptr || w < 0 || w >= (int) t->words.size()) return;
    if (proc.addRegion (t->words[(size_t) w].start, t->wordEnd (w)) < 0 && onMessage)
        onMessage ((int) proc.getSlots().size() >= maxRegions ? T ("YA HAY 8 REGIONES: QUITA UNA PARA MARCAR OTRA", "THERE ARE 8 REGIONS: REMOVE ONE TO MARK ANOTHER")
                                                                : T ("AHÍ YA HAY UNA REGIÓN", "THERE'S ALREADY A REGION THERE"));
}

void TakeView::zoom (double factor, float aroundX)
{
    auto t = proc.getTake();
    if (t == nullptr) return;
    double s, l;
    viewRange (s, l);
    const double total = (double) t->length();
    double anchor;
    if (aroundX >= 0) anchor = sampleAtX (aroundX);
    else
    {
        const int f = proc.getFocus();
        const auto& slots = proc.getSlots();
        anchor = f >= 0 && f < (int) slots.size() ? 0.5 * (double) (slots[(size_t) f].region.start + slots[(size_t) f].region.end)
                                                  : s + l * 0.5;
    }
    const double nl = juce::jlimit (t->sampleRate * 0.25, total, l / factor);
    const double frac = aroundX >= 0 ? (anchor - s) / l : 0.5;
    viewLen = nl >= total ? 0.0 : nl;
    viewStart = juce::jlimit (0.0, total - nl, anchor - frac * nl);
    repaint();
}

void TakeView::paint (juce::Graphics& g)
{
    const float Wd = (float) getWidth(), Hd = (float) getHeight();
    const auto box = getLocalBounds().toFloat();
    windowBack (g, box);
    const float x1 = Wd - 16.0f, yc = Hd * 0.58f, h = Hd * 0.24f;
    auto t = proc.getTake();
    auto& rec = proc.getRecorder();

    // ---- grabando
    if (rec.state() == Recorder::armed || rec.state() == Recorder::recording)
    {
        const bool blink = (juce::Time::getMillisecondCounter() / 450) % 2 == 0;
        if (rec.state() == Recorder::armed)
        {
            lcd (g, rec.waitingForPlay() ? T ("REC ARMADO — DALE PLAY EN TU DAW", "REC ARMED — PRESS PLAY IN YOUR DAW")
                                         : T ("REC ARMADO", "REC ARMED"),
                 Wd * 0.5f, yc, blink ? col::lcd : col::lcdDim, Anchor::middle, 12.0f);
        }
        else
        {
            const double secs = (double) rec.recorded() / rec.sampleRate();
            const int n = rec.numLivePeaks();
            const double span = juce::jmax (10.0, secs * 1.15);
            const float pxPerPeak = (float) ((x1 - x0) / (span * rec.sampleRate() / Take::peakBlock));
            std::vector<float> amp ((size_t) juce::jmax (1, (int) (n * pxPerPeak)), 0.0f);
            const float* pk = rec.livePeaks();
            for (int i = 0; i < n; ++i)
            {
                const int px = juce::jmin ((int) amp.size() - 1, (int) (i * pxPerPeak));
                amp[(size_t) px] = juce::jmax (amp[(size_t) px], pk[i]);
            }
            g.setColour (col::lcd);
            g.fillPath (mirrored (amp, x0, yc, h));
            lcd (g, (blink ? juce::String::fromUTF8 ("\xe2\x97\x8f  ") : juce::String ("   ")) + T ("GRABANDO", "RECORDING")
                    + "  " + juce::String (secs, 1) + " S", 14.0f, 12.0f);
            lcd (g, T ("PULSA REC PARA TERMINAR", "PRESS REC TO STOP"), Wd - 14.0f, 12.0f, col::lcdDim, Anchor::end);
        }
        windowFront (g, box);
        return;
    }

    // ---- sin toma
    if (t == nullptr)
    {
        lcd (g, T ("PULSA REC Y DALE PLAY A TU PISTA  —  O SUELTA AQUÍ UN ARCHIVO DE AUDIO",
                   "PRESS REC AND PLAY YOUR TRACK  —  OR DROP AN AUDIO FILE HERE"),
             Wd * 0.5f, yc, dropHover ? col::lcd : col::lcdDim, Anchor::middle, 12.0f);
        if (dropHover)
        {
            g.setColour (col::lcd.withAlpha (0.5f));
            g.drawRoundedRectangle (box.reduced (5), 3.0f, 1.0f);
        }
        windowFront (g, box);
        return;
    }

    double vs, vl;
    viewRange (vs, vl);
    const double sr = t->sampleRate;
    const double pps = (x1 - x0) / vl;
    const double bpm = proc.getBpm();
    const double beatS = 60.0 / bpm, barS = 4.0 * beatS;
    const auto takeLen = t->length();
    const bool wrap = proc.apvts.getRawParameterValue (pid::wrap)->load() > 0.5f;

    // ---- rejilla: compases y tiempos del DAW (o segundos si la toma no tiene línea de tiempo)
    if (t->hasTimeline())
    {
        const double off = t->timelineSec;
        const double beatPx = beatS * sr * pps;
        const int every = beatPx < 5.0 ? 4 : 1;
        const double first = std::ceil ((off + vs / sr) / beatS - 1e-9);
        for (double b = first; (b * beatS - off) * sr <= vs + vl; b += every)
        {
            const float x = xOfSample ((b * beatS - off) * sr);
            const bool barLine = std::fmod (b, 4.0) < 0.5;
            g.setColour (col::ink.withAlpha (barLine ? 0.09f : 0.035f));
            g.drawVerticalLine ((int) x, 24.0f, Hd - 15.0f);
            if (barLine && barS * sr * pps > 22.0)
                lcd (g, juce::String ((int) (b / 4.0) + 1), x + 4, Hd - 8.0f, col::lcdDim, Anchor::start, 9.5f);
        }
    }
    else
    {
        const double secs = vl / sr;
        const double stepS = secs > 40 ? 5.0 : secs > 16 ? 2.0 : secs > 6 ? 1.0 : secs > 2.5 ? 0.5 : 0.25;
        const double firstS = std::ceil (vs / sr / stepS) * stepS;
        for (double s = firstS; s * sr <= vs + vl; s += stepS)
        {
            const float x = xOfSample (s * sr);
            g.setColour (col::ink.withAlpha (0.05f));
            g.drawVerticalLine ((int) x, 24.0f, Hd - 15.0f);
            const auto lab = s < 1e-6 ? juce::String ("0 S")
                                      : juce::String (s, stepS < 1.0 ? 2 : 0).trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
            lcd (g, lab, x + 3, Hd - 8.0f, col::lcdDim, Anchor::start, 9.5f, 0.6f);
        }
    }
    g.setColour (col::ink.withAlpha (0.06f));
    g.drawHorizontalLine ((int) yc, x0, x1);

    g.saveState();
    g.reduceClipRegion (juce::Rectangle<int> ((int) x0 - 2, 0, (int) (x1 - x0) + 4, (int) Hd));

    const auto& slots = proc.getSlots();
    const int focus = proc.getFocus();

    // ---- colas: cuña que sale de cada región (con VUELTA, lo que pasa del final sigue al principio)
    auto wedge = [&] (float xa, float xb, float yh, float a0)
    {
        if (xb <= xa + 1.0f) return;
        juce::Path w;
        w.startNewSubPath (xa, yc - yh);
        w.lineTo (xb, yc);
        w.lineTo (xa, yc + yh);
        w.closeSubPath();
        g.setGradientFill (juce::ColourGradient (col::ink.withAlpha (a0), xa, 0, col::ink.withAlpha (0.0f), xb, 0, false));
        g.fillPath (w);
    };
    for (int i = 0; i < (int) slots.size(); ++i)
    {
        auto r = proc.getRender (i);
        if (r == nullptr || r->insert) continue;
        const auto& reg = slots[(size_t) i].region;
        const juce::int64 end = r->start + r->add.getNumSamples();
        if (end <= reg.end) continue;
        const float alpha = i == focus ? 0.2f : 0.09f;
        wedge (xOfSample ((double) reg.end), xOfSample ((double) end), h + 4, alpha);
        if (wrap && end > takeLen)
        {
            const double frac = (double) (takeLen - reg.end) / (double) (end - reg.end);
            wedge (xOfSample (0.0), xOfSample ((double) (end - takeLen)), (float) ((h + 4) * (1.0 - frac)), alpha * (float) (1.0 - frac));
        }
    }

    // ---- regiones
    for (int i = 0; i < (int) slots.size(); ++i)
    {
        const auto& reg = slots[(size_t) i].region;
        const float a = xOfSample ((double) reg.start), b = xOfSample ((double) reg.end);
        g.setColour (col::ink.withAlpha (i == focus ? 0.1f : 0.05f));
        g.fillRect (a, yc - h - 7, juce::jmax (1.0f, b - a), 2 * h + 14);
    }
    if (drag == Drag::create && moved)
    {
        const float a = xOfSample ((double) juce::jmin (createA, createB)), b = xOfSample ((double) juce::jmax (createA, createB));
        g.setColour (col::lcd.withAlpha (0.12f));
        g.fillRect (a, 26.0f, juce::jmax (1.0f, b - a), Hd - 41.0f);
        g.setColour (col::lcd.withAlpha (0.7f));
        g.drawVerticalLine ((int) a, 26.0f, Hd - 15.0f);
        g.drawVerticalLine ((int) b, 26.0f, Hd - 15.0f);
    }

    // ---- forma de onda (picos por columna)
    std::vector<float> amp ((size_t) (x1 - x0 + 1), 0.0f);
    {
        const auto& pk = t->peaks;
        for (int px = 0; px < (int) amp.size(); ++px)
        {
            const double a = vs + px / pps, b = vs + (px + 1) / pps;
            int i0 = (int) (a / Take::peakBlock), i1 = (int) (b / Take::peakBlock);
            i1 = juce::jmax (i0, i1);
            float m = 0.0f;
            for (int i = i0; i <= i1 && i < (int) pk.size(); ++i) m = juce::jmax (m, pk[(size_t) i]);
            amp[(size_t) px] = m;
        }
        float mx = 0.0f;
        for (auto v : t->peaks) mx = juce::jmax (mx, v);
        if (mx > 0.0f) for (auto& v : amp) v = std::pow (v / mx, 0.8f);
    }
    const auto wave = mirrored (amp, x0, yc, h);
    g.setColour (col::waveDim);
    g.fillPath (wave);
    for (int i = 0; i < (int) slots.size(); ++i)
    {
        const auto& reg = slots[(size_t) i].region;
        const float a = xOfSample ((double) reg.start), b = xOfSample ((double) reg.end);
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (juce::Rectangle<float> (a, 0, juce::jmax (1.0f, b - a), Hd).toNearestInt());
        g.setColour (i == focus ? col::lcd : col::lcd.withAlpha (0.62f));
        g.fillPath (wave);
    }

    // ---- inicios de palabra
    for (auto& w : t->words)
    {
        const float x = xOfSample ((double) w.start);
        g.setColour (col::ink.withAlpha (0.35f));
        g.drawLine (x, yc - h - 12, x, yc - h - 8, 1.2f);
    }

    // ---- banderas con número y efecto; asas de la región elegida
    for (int i = 0; i < (int) slots.size(); ++i)
    {
        const auto& reg = slots[(size_t) i].region;
        const bool sel = i == focus;
        const float xa = xOfSample ((double) reg.start), xb = xOfSample ((double) reg.end);
        const auto lab = juce::String (i + 1) + "  " + regionTitle (reg.fx);
        const float tw = textWidth (lab, 9.5f, 0.8f) + 16.0f;
        const juce::Rectangle<float> flag (xa, 17.0f, tw, 13.0f);
        if (sel)
        {
            g.setColour (col::lcd);
            g.fillRoundedRectangle (flag, 2.0f);
            lcd (g, lab, xa + 6, 23.5f, col::window, Anchor::start, 9.5f, 0.8f);
            for (float x : { xa, xb })
            {
                g.setColour (col::lcd);
                g.drawLine (x, 30.0f, x, Hd - 15.0f, 1.3f);
                g.fillRoundedRectangle (x - 2.5f, yc - 8, 5.0f, 16.0f, 1.5f);
            }
        }
        else
        {
            g.setColour (col::lcdDim.withAlpha (0.8f));
            g.drawRoundedRectangle (flag.reduced (0.5f), 2.0f, 1.0f);
            lcd (g, lab, xa + 6, 23.5f, col::lcdDim, Anchor::start, 9.5f, 0.8f);
            g.setColour (col::lcd.withAlpha (0.35f));
            g.drawLine (xa, 30.0f, xa, yc + h + 7, 1.0f);
        }
    }

    // ---- cabezal de ESCUCHAR
    const auto ls = proc.getListenSample();
    if (ls >= 0)
    {
        const float xp = xOfSample ((double) (ls >= takeLen && wrap ? ls - takeLen : ls));
        g.setColour (col::lcd.withAlpha (0.8f));
        const float dash[] = { 2.0f, 2.0f };
        g.drawDashedLine ({ xp, 26.0f, xp, Hd - 10.0f }, dash, 2, 1.0f);
    }
    g.restoreState();

    // ---- encabezado
    const int nw = (int) t->words.size();
    const double bars = t->seconds() / barS;
    lcd (g, joinBits ({ t->name, juce::String (t->seconds(), 1) + " S",
                        juce::String (bars, bars < 10 ? 1 : 0) + (english() ? " BARS" : " COMPASES"),
                        juce::String (nw) + (english() ? (nw == 1 ? " WORD" : " WORDS") : (nw == 1 ? " PALABRA" : " PALABRAS")),
                        t->hasTimeline() ? (wrap ? T ("LOOP: VUELTA", "LOOP: WRAP") : juce::String())
                                         : T ("ARCHIVO (SIN LÍNEA DE TIEMPO)", "FILE (NO TIMELINE)") }),
         14.0f, 11.0f);
    juce::String right;
    if (slots.empty())                          right = T ("ARRASTRA SOBRE LA VOZ PARA MARCAR UNA REGIÓN", "DRAG OVER THE VOICE TO MARK A REGION");
    else if ((int) slots.size() >= maxRegions)  right = T ("REGIÓN ", "REGION ") + juce::String (focus + 1) + T (" DE 8  ·  MÁXIMO", " OF 8  ·  FULL");
    else right = T ("REGIÓN ", "REGION ") + juce::String (focus + 1) + T (" DE ", " OF ") + juce::String ((int) slots.size())
               + juce::String::fromUTF8 ("  \xc2\xb7  ") + T ("ARRASTRA PARA MARCAR OTRA", "DRAG TO MARK ANOTHER");
    lcd (g, right, Wd - 14.0f, 11.0f, col::lcdDim, Anchor::end);

    if (dropHover)
    {
        g.setColour (col::lcd.withAlpha (0.5f));
        g.drawRoundedRectangle (box.reduced (5), 3.0f, 1.0f);
    }
    windowFront (g, box);
}

void TakeView::mouseMove (const juce::MouseEvent& e)
{
    if (proc.getTake() == nullptr) { setMouseCursor (juce::MouseCursor::NormalCursor); return; }
    bool isStart = false;
    if (handleAt (e.position.x, e.position.y, isStart) >= 0)       setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    else if (regionAt (sampleAtX (e.position.x)) >= 0)             setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    else                                                           setMouseCursor (juce::MouseCursor::IBeamCursor);
}

void TakeView::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    moved = false;
    auto t = proc.getTake();
    if (e.mods.isPopupMenu()) { showMenu ((juce::int64) sampleAtX (e.position.x)); return; }
    if (t == nullptr) return;

    double s, l;
    viewRange (s, l);
    dragViewStart = s;
    downSample = (juce::int64) juce::jlimit (0.0, (double) t->length(), sampleAtX (e.position.x));

    if (e.mods.isAltDown() || e.mods.isMiddleButtonDown()) { drag = Drag::pan; return; }

    bool isStart = false;
    const int hnd = handleAt (e.position.x, e.position.y, isStart);
    if (hnd >= 0)
    {
        drag = isStart ? Drag::moveStart : Drag::moveEnd;
        dragRegion = hnd;
        return;
    }
    const int r = regionAt ((double) downSample);
    if (r >= 0)
    {
        proc.focusRegion (r);
        drag = Drag::moveRegion;
        dragRegion = r;
        origStart = proc.getSlots()[(size_t) r].region.start;
        origEnd = proc.getSlots()[(size_t) r].region.end;
        repaint();
        return;
    }
    drag = Drag::create;
    createA = createB = downSample;
}

void TakeView::mouseDrag (const juce::MouseEvent& e)
{
    auto t = proc.getTake();
    if (t == nullptr || drag == Drag::none) return;
    if (! moved && e.getDistanceFromDragStart() < 4) return;
    moved = true;
    const auto s = (juce::int64) juce::jlimit (0.0, (double) t->length(), sampleAtX (e.position.x));
    const auto& slots = proc.getSlots();

    switch (drag)
    {
        case Drag::pan:
        {
            if (viewLen <= 0.0) break;
            double vs, vl;
            viewRange (vs, vl);
            viewStart = dragViewStart - e.getDistanceFromDragStartX() * vl / ((double) getWidth() - 32.0);
            break;
        }
        case Drag::create:
            createB = s;
            break;
        case Drag::moveStart:
            if (dragRegion < (int) slots.size()) proc.setRegionBounds (dragRegion, s, slots[(size_t) dragRegion].region.end);
            break;
        case Drag::moveEnd:
            if (dragRegion < (int) slots.size()) proc.setRegionBounds (dragRegion, slots[(size_t) dragRegion].region.start, s);
            break;
        case Drag::moveRegion:
        {
            if (dragRegion >= (int) slots.size()) break;
            juce::int64 lo, hi;
            proc.regionLimits (dragRegion, lo, hi);
            const auto len = origEnd - origStart;
            const auto ns = juce::jlimit (lo, juce::jmax (lo, hi - len), origStart + (s - downSample));
            proc.setRegionBounds (dragRegion, ns, ns + len);
            break;
        }
        case Drag::none:
            break;
    }
    repaint();
}

void TakeView::mouseUp (const juce::MouseEvent&)
{
    if (drag == Drag::create && moved)
    {
        const auto a = juce::jmin (createA, createB), b = juce::jmax (createA, createB);
        if (b - a >= proc.minRegionSamples() && proc.addRegion (a, b) < 0 && onMessage)
            onMessage ((int) proc.getSlots().size() >= maxRegions ? T ("YA HAY 8 REGIONES: QUITA UNA PARA MARCAR OTRA", "THERE ARE 8 REGIONS: REMOVE ONE TO MARK ANOTHER")
                                                                    : T ("LAS REGIONES NO SE PUEDEN PISAR", "REGIONS CAN'T OVERLAP"));
    }
    drag = Drag::none;
    moved = false;
    repaint();
}

void TakeView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (proc.getTake() == nullptr || e.mods.isPopupMenu()) return;
    const double s = sampleAtX (e.position.x);
    if (regionAt (s) >= 0) return;
    const int w = wordAt (s);
    if (w >= 0) markWord (w);
    repaint();
}

void TakeView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    auto t = proc.getTake();
    if (t == nullptr) return;
    if (std::abs (w.deltaX) > std::abs (w.deltaY))
    {
        double s, l;
        viewRange (s, l);
        if (viewLen > 0.0) { viewStart = s - w.deltaX * l * 0.5; repaint(); }
        return;
    }
    zoom (std::pow (2.0, (double) w.deltaY * 2.0), e.position.x);
}

void TakeView::showMenu (juce::int64 at)
{
    auto t = proc.getTake();
    juce::PopupMenu m;
    const int r = t != nullptr ? regionAt ((double) at) : -1;
    const int w = t != nullptr ? wordAt ((double) at) : -1;
    if (t != nullptr)
    {
        m.addItem (1, T ("Marcar esta palabra como región", "Mark this word as a region"),
                   w >= 0 && r < 0 && (int) proc.getSlots().size() < maxRegions);
        m.addItem (2, T ("Quitar esta región", "Remove this region"), r >= 0);
        m.addItem (3, T ("Quitar todas las regiones", "Remove every region"), ! proc.getSlots().empty());
        m.addSeparator();
    }
    m.addItem (4, T ("Cargar archivo de audio…", "Load audio file…"));
    if (t != nullptr) m.addItem (5, T ("Borrar la toma", "Clear the take"));
    juce::Component::SafePointer<TakeView> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe, r, w] (int res)
    {
        if (safe == nullptr) return;
        auto& p = safe->proc;
        if (res == 1) safe->markWord (w);
        if (res == 2) p.removeRegion (r);
        if (res == 3) p.clearRegions();
        if (res == 4)
        {
            auto chooser = std::make_shared<juce::FileChooser> (T ("Elige un archivo de audio", "Choose an audio file"),
                                                                juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.m4a;*.caf");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [safe, chooser] (const juce::FileChooser& fc)
            {
                if (safe == nullptr || fc.getResult() == juce::File()) return;
                juce::String err;
                if (! safe->proc.loadAudioFile (fc.getResult(), &err) && safe->onMessage) safe->onMessage (inhale::upper (err));
                safe->fit();
            });
        }
        if (res == 5) { p.clearTake(); safe->fit(); }
        safe->repaint();
    });
}

bool TakeView::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (hasAudioExtension (f)) return true;
    return false;
}

void TakeView::filesDropped (const juce::StringArray& files, int, int)
{
    dropHover = false;
    for (auto& f : files)
        if (hasAudioExtension (f))
        {
            juce::String err;
            if (! proc.loadAudioFile (juce::File (f), &err) && onMessage) onMessage (inhale::upper (err));
            fit();
            break;
        }
    repaint();
}

// ========================================================================================== THROW
void ThrowView::rebuild (const RegionRender& r, int cols)
{
    auto t = proc.getTake();
    const int n = r.length, L = r.add.getNumSamples();
    cache.span = juce::jmax (1, juce::jmax (n, L));
    cache.span = (int) (cache.span * 1.04) + 1;
    cache.pps = (double) cols / cache.span;
    for (auto* v : { &cache.dryL, &cache.dryR, &cache.outL, &cache.outR })
        v->assign ((size_t) cols, 0.0f);

    for (int c = 0; c < 2; ++c)
    {
        auto& dry = c == 0 ? cache.dryL : cache.dryR;
        auto& out = c == 0 ? cache.outL : cache.outR;
        const float* d = t != nullptr ? t->audio.getReadPointer (juce::jmin (c, t->audio.getNumChannels() - 1)) : nullptr;
        const float* a = r.add.getNumChannels() > c ? r.add.getReadPointer (c) : nullptr;
        const int total = juce::jmax (n, L);
        for (int i = 0; i < total; ++i)
        {
            const int px = juce::jmin (cols - 1, (int) (i * cache.pps));
            float dv = 0.0f;
            if (d != nullptr && i < n && r.start + i < t->length()) dv = d[r.start + i];
            float ov;
            if (r.insert)
                ov = dv * (i < (int) r.dryGain.size() ? r.dryGain[(size_t) i] : 0.0f) + (a != nullptr && i < L ? a[i] : 0.0f);
            else
                ov = a != nullptr && i < L ? a[i] : 0.0f;
            dry[(size_t) px] = juce::jmax (dry[(size_t) px], std::abs (dv));
            out[(size_t) px] = juce::jmax (out[(size_t) px], std::abs (ov));
        }
    }
    float pk = 0.0f;
    for (auto* v : { &cache.dryL, &cache.dryR, &cache.outL, &cache.outR })
        for (auto x : *v) pk = juce::jmax (pk, x);
    if (pk > 0.0f)
        for (auto* v : { &cache.dryL, &cache.dryR, &cache.outL, &cache.outR })
            for (auto& x : *v) x = std::pow (x / pk, 0.85f);
}

void ThrowView::paint (juce::Graphics& g)
{
    const float Wd = (float) getWidth(), Hd = (float) getHeight();
    const auto box = getLocalBounds().toFloat();
    windowBack (g, box);
    const float x0 = 16.0f, x1 = Wd - 16.0f, xs = x0 + 10.0f;
    auto t = proc.getTake();
    const int focus = proc.getFocus();
    const auto& slots = proc.getSlots();
    auto r = proc.getRender (focus);

    if (t == nullptr || focus < 0 || focus >= (int) slots.size() || r == nullptr)
    {
        juce::String msg;
        if (t == nullptr) msg = T ("TODAVÍA NO HAY TOMA", "NO TAKE YET");
        else if (slots.empty()) msg = T ("MARCA UNA REGIÓN EN LA TOMA (ARRASTRA SOBRE LA VOZ)", "MARK A REGION IN THE TAKE (DRAG OVER THE VOICE)");
        else msg = T ("CREANDO EL THROW…", "BUILDING THE THROW…");
        lcd (g, msg, Wd * 0.5f, Hd * 0.55f, col::lcdDim, Anchor::middle, 12.0f);
        windowFront (g, box);
        return;
    }

    const int cols = juce::jmax (1, (int) (x1 - xs));
    if (cache.render != r.get() || cache.width != getWidth() || cache.version != proc.getRenderVersion())
    {
        rebuild (*r, cols);
        cache.render = r.get();
        cache.width = getWidth();
        cache.version = proc.getRenderVersion();
    }

    const auto& fx = slots[(size_t) focus].region.fx;
    const bool insert = r->insert;
    const double sr = r->sampleRate, bpm = proc.getBpm();
    auto X = [&] (double samples) { return xs + (float) (samples * cache.pps); };
    const float gTop = 26.0f, gBot = Hd - 15.0f;

    // rejilla de 1/16 desde el inicio de la región
    const double stepSamples = 15.0 / bpm * sr;
    if (stepSamples * cache.pps > 2.5)
        for (int k = 0; ; ++k)
        {
            const float x = X (k * stepSamples);
            if (x > x1) break;
            const bool beat = k % 4 == 0;
            g.setColour (col::ink.withAlpha (beat ? 0.08f : 0.03f));
            g.drawVerticalLine ((int) x, gTop, gBot);
            if (beat && stepSamples * 4 * cache.pps > 18.0) lcd (g, juce::String (k / 4 + 1), x + 4, Hd - 8.0f, col::lcdDim, Anchor::start, 9.5f);
        }

    const bool stereo = fx.space != 0;
    struct Lane { juce::String lab; float yc, h; const std::vector<float>* dry; const std::vector<float>* out; };
    std::vector<Lane> lanes;
    std::vector<float> dryM, outM;
    if (stereo)
        lanes = { { "L", Hd * 0.44f, Hd * 0.15f, &cache.dryL, &cache.outL }, { "R", Hd * 0.75f, Hd * 0.15f, &cache.dryR, &cache.outR } };
    else
    {
        dryM.resize (cache.dryL.size());
        outM.resize (cache.outL.size());
        for (size_t i = 0; i < dryM.size(); ++i)
        {
            dryM[i] = juce::jmax (cache.dryL[i], cache.dryR[i]);
            outM[i] = juce::jmax (cache.outL[i], cache.outR[i]);
        }
        lanes = { { {}, Hd * 0.6f, Hd * 0.3f, &dryM, &outM } };
    }

    for (auto& ln : lanes)
    {
        g.setColour (col::ink.withAlpha (0.06f));
        g.drawHorizontalLine ((int) ln.yc, x0, x1);
        if (insert)
        {
            g.setColour (col::waveDim.withAlpha (0.45f));
            g.fillPath (mirrored (*ln.dry, xs, ln.yc, ln.h));
            g.setColour (col::lcd);
            g.fillPath (mirrored (*ln.out, xs, ln.yc, ln.h));
        }
        else
        {
            juce::ColourGradient cg (col::lcd, X (r->length), 0, col::lcd.withAlpha (0.18f), x1, 0, false);
            cg.addColour (0.5, col::lcd.withAlpha (0.55f));
            g.setGradientFill (cg);
            g.fillPath (mirrored (*ln.out, xs, ln.yc, ln.h));
            g.setColour (col::waveDim);
            g.fillPath (mirrored (*ln.dry, xs, ln.yc, ln.h));
        }
        if (ln.lab.isNotEmpty()) lcd (g, ln.lab, x0 - 10.0f, ln.yc - ln.h + 2.0f, col::lcdDim, Anchor::start, 9.5f);
    }

    // inicio y fin de la región; hasta dónde llega la COLA
    g.setColour (col::lcd);
    g.drawLine (xs, 22.0f, xs, Hd - 8.0f, 1.6f);
    g.setColour (col::lcd.withAlpha (0.45f));
    g.drawLine (X (r->length), 22.0f, X (r->length), Hd - 8.0f, 1.1f);
    if (! insert)
    {
        const double tailEnd = r->length + tailBars (fx.tail) * 240.0 / bpm * sr;
        const float xt = X (tailEnd);
        if (xt < x1)
        {
            const float dash[] = { 2.0f, 3.0f };
            g.setColour (col::lcdDim);
            g.drawDashedLine ({ xt, gTop, xt, gBot }, dash, 2, 1.0f);
        }
    }

    // cabezal de ESCUCHAR
    const auto ls = proc.getListenSample();
    if (ls >= r->start)
    {
        const float xp = X ((double) (ls - r->start));
        if (xp <= x1)
        {
            g.setColour (col::lcd.withAlpha (0.8f));
            const float dash[] = { 2.0f, 2.0f };
            g.drawDashedLine ({ xp, gTop, xp, Hd - 8.0f }, dash, 2, 1.0f);
            juce::Path tri;
            tri.addTriangle (xp - 4, Hd - 4, xp + 4, Hd - 4, xp, Hd - 10);
            g.fillPath (tri);
        }
    }

    // encabezado
    juce::StringArray bits { familyName (fx.family) + " " + effectName (fx.family, fx.effect) };
    if (fx::info (fx.family, fx.effect).usesPattern) bits.add (patternName (fx.pattern));
    bits.add (spaceName (fx.space));
    if (! insert) bits.add (T ("COLA ", "TAIL ") + tailLabel (fx.tail));
    bits.add (secondsText ((double) juce::jmax (r->length, r->add.getNumSamples()) / sr));
    if (proc.isRendering()) bits.add (juce::String::fromUTF8 ("\xe2\x80\xa6"));
    lcd (g, juce::String (focus + 1) + "   " + joinBits (bits), 14.0f, 12.0f, col::lcd, Anchor::start, 11.0f);
    lcd (g, insert ? T ("CON VOZ  (INSERCIÓN)", "WITH VOICE  (INSERT)")
                   : (fx.withVoice ? T ("CON VOZ", "WITH VOICE") : T ("SOLO EFECTO", "EFFECT ONLY")),
         Wd - 14.0f, 12.0f, col::lcdDim, Anchor::end);
    windowFront (g, box);
}

void ThrowView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragged || e.getDistanceFromDragStart() < 6) return;
    dragged = true;
    if (onDragOut) onDragOut();
}

void ThrowView::mouseUp (const juce::MouseEvent&)
{
    if (dragged) return;
    if (proc.getRender (proc.getFocus()) == nullptr) { if (onEmptyClick) onEmptyClick(); return; }
    proc.toggleListen();
}

// ======================================================================================== REGIONES
juce::Rectangle<float> RegionList::cellOf (int i) const
{
    const float Wd = (float) getWidth(), Hd = (float) getHeight();
    const float colW = (Wd - 20.0f) / 2.0f, rowH = (Hd - 14.0f) / 4.0f;
    const float x = 10.0f + (float) (i / 4) * colW, y = 8.0f + (float) (i % 4) * rowH;
    return { x, y, colW - 6.0f, rowH - 2.0f };
}

void RegionList::paint (juce::Graphics& g)
{
    const auto box = getLocalBounds().toFloat();
    windowBack (g, box);
    const auto& slots = proc.getSlots();
    const int focus = proc.getFocus();
    for (int i = 0; i < maxRegions; ++i)
    {
        const auto cell = cellOf (i);
        const bool used = i < (int) slots.size(), sel = i == focus;
        if (sel)
        {
            g.setColour (col::lcd.withAlpha (0.14f));
            g.fillRoundedRectangle (cell, 2.5f);
        }
        const auto c = sel ? col::lcd : used ? col::lcdDim.brighter (0.25f) : col::lcdDim.withAlpha (0.45f);
        lcd (g, juce::String (i + 1), cell.getX() + 7, cell.getCentreY(), c, Anchor::start, 10.0f);
        if (used)
        {
            const auto& f = slots[(size_t) i].region.fx;
            auto name = regionTitle (f);
            float size = 10.0f;
            while (size > 7.5f && textWidth (name, size, 0.9f) > cell.getWidth() - 50.0f) size -= 0.25f;
            lcd (g, name, cell.getX() + 22, cell.getCentreY(), c, Anchor::start, size, 0.9f);
            if (! f.insert())
            {
                // cuña: deja cola
                juce::Path w;
                const float xr = cell.getRight() - 8, yy = cell.getCentreY();
                w.addTriangle (xr - 14, yy - 4, xr - 14, yy + 4, xr, yy);
                g.setColour (c.withMultipliedAlpha (0.8f));
                g.fillPath (w);
            }
        }
        else
            lcd (g, T ("LIBRE", "EMPTY"), cell.getX() + 22, cell.getCentreY(), c, Anchor::start, 10.0f, 0.9f);
    }
    windowFront (g, box);
}

void RegionList::mouseDown (const juce::MouseEvent& e)
{
    const auto& slots = proc.getSlots();
    for (int i = 0; i < (int) slots.size(); ++i)
        if (cellOf (i).contains (e.position))
        {
            if (e.mods.isPopupMenu())
            {
                juce::PopupMenu m;
                m.addItem (1, T ("Quitar la región ", "Remove region ") + juce::String (i + 1));
                juce::Component::SafePointer<RegionList> safe (this);
                m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe, i] (int r)
                {
                    if (safe != nullptr && r == 1) { safe->proc.removeRegion (i); safe->repaint(); }
                });
                return;
            }
            proc.focusRegion (i);
            repaint();
            return;
        }
}

// ===================================================================================== descripción
void DescWindow::paint (juce::Graphics& g)
{
    const auto box = getLocalBounds().toFloat();
    windowBack (g, box);
    const auto f = proc.currentFx();
    const auto txt = inhale::upper (effectDescription (f.family, f.effect));
    float size = 10.5f;
    while (size > 8.0f && textWidth (txt, size, 1.0f) > box.getWidth() - 16.0f) size -= 0.25f;
    lcd (g, txt, box.getCentreX(), box.getCentreY(), col::lcdDim, Anchor::middle, size, 1.0f);
    windowFront (g, box);
}
} // namespace exhale::ui
