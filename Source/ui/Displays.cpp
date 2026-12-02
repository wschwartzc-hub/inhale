#include "Displays.h"
#include "../I18n.h"
#include <map>

namespace inhale::ui
{
juce::String joinBits (const juce::StringArray& bits)
{
    juce::StringArray b;
    for (auto& s : bits) if (s.isNotEmpty()) b.add (s);
    return b.joinIntoString (juce::String::fromUTF8 ("  \xc2\xb7  "));
}

namespace
{
    juce::String lengthText (int idx)
    {
        const double bars = lengthBars (idx);
        if (bars >= 2.0) return T ("2 COMPASES", "2 BARS");
        if (bars >= 1.0) return T ("1 COMPÁS", "1 BAR");
        return lengthLabel (idx) + T (" DE COMPÁS", " BAR");
    }

    // Relleno espejo a partir de amplitudes por columna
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

    juce::Colour mixc (juce::Colour a, juce::Colour b, float t) { return a.interpolatedWith (b, juce::jlimit (0.0f, 1.0f, t)); }
}

// =========================================================================================== TOMA
void TakeDisplay::viewRange (double& start, double& len) const
{
    auto t = proc.getTake();
    const double total = t != nullptr ? (double) t->length() : 1.0;
    if (viewLen <= 0.0 || viewLen >= total) { start = 0; len = total; return; }
    len = viewLen;
    start = juce::jlimit (0.0, total - len, viewStart);
}

double TakeDisplay::sampleAtX (float x) const
{
    double s, l;
    viewRange (s, l);
    const float x1 = (float) getWidth() - 16.0f;
    return s + (x - x0) / (x1 - x0) * l;
}

float TakeDisplay::xOfSample (double smp) const
{
    double s, l;
    viewRange (s, l);
    const float x1 = (float) getWidth() - 16.0f;
    return x0 + (float) ((smp - s) / l) * (x1 - x0);
}

int TakeDisplay::wordAt (double sample) const
{
    auto t = proc.getTake();
    if (t == nullptr || t->words.empty()) return -1;
    double s, l;
    viewRange (s, l);
    const double tol = 8.0 / ((double) getWidth() - 32.0) * l;
    int best = 0;
    for (int i = 0; i < (int) t->words.size(); ++i)
        if ((double) t->words[(size_t) i].start <= sample + tol) best = i;
    return best;
}

void TakeDisplay::zoom (double factor, float aroundX)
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
        const int f = proc.getFocusWord();
        anchor = f >= 0 && f < (int) t->words.size() ? (double) t->words[(size_t) f].start : s + l * 0.5;
    }
    const double nl = juce::jlimit (t->sampleRate * 0.25, total, l / factor);
    const double frac = aroundX >= 0 ? (anchor - s) / l : 0.5;
    viewLen = nl >= total ? 0.0 : nl;
    viewStart = juce::jlimit (0.0, total - nl, anchor - frac * nl);
    repaint();
}

void TakeDisplay::paint (juce::Graphics& g)
{
    const float Wd = (float) getWidth(), Hd = (float) getHeight();
    const auto box = getLocalBounds().toFloat();
    windowBack (g, box);
    const float x1 = Wd - 16.0f, yc = Hd * 0.56f, h = Hd * 0.25f;
    auto t = proc.getTake();
    auto& rec = proc.getRecorder();

    g.setColour (col::ink.withAlpha (0.06f));
    g.drawHorizontalLine ((int) yc, x0, x1);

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
                    + "  " + juce::String (secs, 1) + " S", 14.0f, 13.0f);
            lcd (g, T ("PULSA REC PARA TERMINAR", "PRESS REC TO STOP"), Wd - 14.0f, 13.0f, col::lcdDim, Anchor::end);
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

    // reglas de tiempo
    {
        const double secs = vl / sr;
        const double stepS = secs > 40 ? 5.0 : secs > 16 ? 2.0 : secs > 6 ? 1.0 : secs > 2.5 ? 0.5 : 0.25;
        const double firstS = std::ceil (vs / sr / stepS) * stepS;
        for (double s = firstS; s * sr <= vs + vl; s += stepS)
        {
            const float x = x0 + (float) ((s * sr - vs) * pps);
            g.setColour (col::ink.withAlpha (0.05f));
            g.drawVerticalLine ((int) x, 24.0f, Hd - 15.0f);
            const auto lab = s < 1e-6 ? juce::String ("0 S") : juce::String (s, stepS < 1.0 ? 2 : 0).trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
            lcd (g, lab, x + 3, Hd - 8.0f, col::lcdDim, Anchor::start, 9.5f, 0.6f);
        }
    }

    g.saveState();
    g.reduceClipRegion (juce::Rectangle<int> ((int) x0 - 2, 0, (int) (x1 - x0) + 4, (int) Hd));

    const auto settings = proc.currentSettings();
    const int focus = proc.getFocusWord();
    const auto& words = t->words;

    // cuña del swell antes de la palabra enfocada
    if (focus >= 0 && focus < (int) words.size())
    {
        const double L = settings.lengthSeconds() * sr;
        const float xw = xOfSample ((double) words[(size_t) focus].start), xs = xOfSample ((double) words[(size_t) focus].start - L);
        juce::Path wedge;
        wedge.addTriangle (xs, yc, xw, yc - h - 3, xw, yc + h + 3);
        g.setGradientFill (juce::ColourGradient (col::ink.withAlpha (0.0f), xs, 0, col::ink.withAlpha (0.16f), xw, 0, false));
        g.fillPath (wedge);
        juce::Path edge;
        edge.startNewSubPath (xw, yc - h - 3);
        edge.lineTo (xs, yc);
        edge.lineTo (xw, yc + h + 3);
        g.setColour (col::ink.withAlpha (0.4f));
        g.strokePath (edge, juce::PathStrokeType (0.9f));
    }

    // palabras elegidas
    for (int w : proc.getSelection())
    {
        if (w < 0 || w >= (int) words.size()) continue;
        const float a = xOfSample ((double) words[(size_t) w].start), b = xOfSample ((double) words[(size_t) w].end);
        g.setColour (col::ink.withAlpha (0.05f));
        g.fillRect (a, yc - h - 5, b - a, 2 * h + 10);
    }
    if (settings.stutter && focus >= 0 && focus < (int) words.size())
    {
        const double sliceS = sliceBeats (settings.slice) * 60.0 / settings.bpm * sr;
        const float a = xOfSample ((double) words[(size_t) focus].start), b = xOfSample ((double) words[(size_t) focus].start + sliceS);
        g.setColour (col::ink.withAlpha (0.14f));
        g.fillRect (a, yc - h - 5, juce::jmax (1.5f, b - a), 2 * h + 10);
    }

    // forma de onda (picos por columna)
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
    for (int w : proc.getSelection())
    {
        if (w < 0 || w >= (int) words.size()) continue;
        const float a = xOfSample ((double) words[(size_t) w].start), b = xOfSample ((double) words[(size_t) w].end);
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (juce::Rectangle<float> (a, 0, juce::jmax (1.0f, b - a), Hd).toNearestInt());
        g.setColour (w == focus ? col::lcd : col::lcd.withAlpha (0.72f));
        g.fillPath (wave);
    }

    // marcas de inicio
    for (int i = 0; i < (int) words.size(); ++i)
    {
        const float x = xOfSample ((double) words[(size_t) i].start);
        const bool sel = proc.isSelected (i);
        g.setColour (col::ink.withAlpha (sel ? 1.0f : 0.4f));
        g.drawLine (x, yc - h - 9, x, yc - h - 3, 1.3f);
        g.drawLine (x, yc + h + 3, x, yc + h + 9, 1.3f);
    }
    if (focus >= 0 && focus < (int) words.size())
    {
        const float xw = xOfSample ((double) words[(size_t) focus].start);
        g.setColour (col::lcd);
        g.drawLine (xw, 24.0f, xw, Hd - 15.0f, 1.4f);
        juce::Path tri;
        tri.addTriangle (xw - 4.5f, 18.0f, xw + 4.5f, 18.0f, xw, 24.0f);
        g.fillPath (tri);
        if (settings.stutter)
            lcd (g, "STUTTER " + T ("CORTE ", "SLICE ") + sliceLabel (settings.slice), xw + 9, 22.0f, col::lcdDim, Anchor::start, 9.5f, 0.8f);
    }
    g.restoreState();

    // encabezado
    const int n = (int) words.size();
    lcd (g, joinBits ({ t->name, juce::String (t->seconds(), 1) + " S",
                        juce::String (n) + (english() ? (n == 1 ? " START" : " STARTS") : (n == 1 ? " INICIO" : " INICIOS")),
                        t->hasTimeline() ? juce::String() : T ("ARCHIVO (SIN LÍNEA DE TIEMPO)", "FILE (NO TIMELINE)") }),
         14.0f, 12.0f);
    juce::String right;
    if (focus >= 0)
    {
        right = T ("PALABRA ", "WORD ") + juce::String (focus + 1) + T (" DE ", " OF ") + juce::String (n);
        const int ns = (int) proc.getSelection().size();
        if (ns > 1) right += juce::String::fromUTF8 ("  \xc2\xb7  ") + juce::String (ns) + T (" ELEGIDAS", " SELECTED");
    }
    else if (n == 0) right = T ("SIN PALABRAS — DOBLE CLIC PARA MARCAR UNA", "NO WORDS — DOUBLE-CLICK TO MARK ONE");
    lcd (g, right, Wd - 14.0f, 12.0f, col::lcdDim, Anchor::end);

    if (dropHover)
    {
        g.setColour (col::lcd.withAlpha (0.5f));
        g.drawRoundedRectangle (box.reduced (5), 3.0f, 1.0f);
    }
    windowFront (g, box);
}

void TakeDisplay::mouseDown (const juce::MouseEvent& e)
{
    dragging = false;
    double s, l;
    viewRange (s, l);
    dragViewStart = s;
    if (e.mods.isPopupMenu()) showMenu ((juce::int64) sampleAtX (e.position.x));
}

void TakeDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || viewLen <= 0.0) return;
    if (! dragging && e.getDistanceFromDragStart() < 5) return;
    dragging = true;
    double s, l;
    viewRange (s, l);
    const double spp = l / ((double) getWidth() - 32.0);
    viewStart = dragViewStart - e.getDistanceFromDragStartX() * spp;
    repaint();
}

void TakeDisplay::mouseUp (const juce::MouseEvent& e)
{
    if (dragging || e.mods.isPopupMenu() || proc.getTake() == nullptr) return;
    const int w = wordAt (sampleAtX (e.position.x));
    if (w >= 0) proc.selectWord (w, e.mods.isShiftDown() || e.mods.isCommandDown());
    repaint();
}

void TakeDisplay::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (proc.getTake() == nullptr) return;
    proc.addWordStart ((juce::int64) sampleAtX (e.position.x));
    repaint();
}

void TakeDisplay::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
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

void TakeDisplay::showMenu (juce::int64 at)
{
    auto t = proc.getTake();
    juce::PopupMenu m;
    const int w = t != nullptr ? wordAt ((double) at) : -1;
    if (t != nullptr)
    {
        m.addItem (1, T ("Marcar un inicio aquí", "Mark a start here"));
        m.addItem (2, T ("Quitar este inicio", "Remove this start"), w >= 0);
        m.addItem (3, T ("Elegir todas las palabras", "Select every word"), ! t->words.empty());
        m.addSeparator();
    }
    m.addItem (4, T ("Cargar archivo de audio…", "Load audio file…"));
    if (t != nullptr) m.addItem (5, T ("Borrar la toma", "Clear the take"));
    juce::Component::SafePointer<TakeDisplay> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe, at, w] (int r)
    {
        if (safe == nullptr) return;
        auto& p = safe->proc;
        if (r == 1) p.addWordStart (at);
        if (r == 2) p.removeWord (w);
        if (r == 3 && p.getTake() != nullptr)
            for (int i = 0; i < (int) p.getTake()->words.size(); ++i) p.selectWord (i, i > 0 && ! p.isSelected (i));
        if (r == 4)
        {
            auto chooser = std::make_shared<juce::FileChooser> (T ("Elige un archivo de audio", "Choose an audio file"),
                                                                juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.m4a");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [safe, chooser] (const juce::FileChooser& fc)
            {
                if (safe == nullptr || fc.getResult() == juce::File()) return;
                juce::String err;
                if (! safe->proc.loadAudioFile (fc.getResult(), &err) && safe->onError) safe->onError (err);
                safe->fit();
            });
        }
        if (r == 5) { p.clearTake(); safe->fit(); }
        safe->repaint();
    });
}

bool TakeDisplay::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;m4a;caf")) return true;
    return false;
}

void TakeDisplay::filesDropped (const juce::StringArray& files, int, int)
{
    dropHover = false;
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;m4a;caf"))
        {
            juce::String err;
            if (! proc.loadAudioFile (juce::File (f), &err) && onError) onError (err);
            fit();
            break;
        }
    repaint();
}

// ========================================================================================== SWELL
void SwellDisplay::rebuild (const Swell& sw, float xo, float x1)
{
    auto t = proc.getTake();
    const int L = sw.audio.getNumSamples();
    const int cols = juce::jmax (1, (int) (xo - 16.0f));
    cache.pps = (double) cols / L;
    cache.l.assign ((size_t) cols, 0.0f);
    cache.r.assign ((size_t) cols, 0.0f);
    for (int c = 0; c < 2; ++c)
    {
        auto& dst = c == 0 ? cache.l : cache.r;
        const float* x = sw.audio.getReadPointer (c);
        for (int i = 0; i < L; ++i)
        {
            const int px = juce::jmin (cols - 1, (int) (i * cache.pps));
            dst[(size_t) px] = juce::jmax (dst[(size_t) px], std::abs (x[i]));
        }
    }
    const int wcols = juce::jmax (1, (int) (x1 - xo));
    cache.word.assign ((size_t) wcols, 0.0f);
    float pk = 0.0f;
    if (t != nullptr)
    {
        const int span = (int) (wcols / cache.pps);
        for (int i = 0; i < span && sw.onset + i < t->length(); ++i)
        {
            const int px = juce::jmin (wcols - 1, (int) (i * cache.pps));
            const float v = 0.5f * (std::abs (t->audio.getSample (0, (int) sw.onset + i)) + std::abs (t->audio.getSample (1, (int) sw.onset + i)));
            cache.word[(size_t) px] = juce::jmax (cache.word[(size_t) px], v);
        }
    }
    for (auto v : cache.l) pk = juce::jmax (pk, v);
    for (auto v : cache.r) pk = juce::jmax (pk, v);
    for (auto v : cache.word) pk = juce::jmax (pk, v);
    if (pk > 0.0f)
        for (auto* vec : { &cache.l, &cache.r, &cache.word })
            for (auto& v : *vec) v = std::pow (v / pk, 0.85f);
}

void SwellDisplay::paint (juce::Graphics& g)
{
    const float Wd = (float) getWidth(), Hd = (float) getHeight();
    const auto box = getLocalBounds().toFloat();
    windowBack (g, box);
    const float x0 = 16.0f, x1 = Wd - 16.0f, xo = x0 + 0.70f * (x1 - x0);
    const auto s = proc.currentSettings();
    auto sw = proc.getFocusSwell();
    auto t = proc.getTake();

    if (sw == nullptr || t == nullptr)
    {
        juce::String msg;
        if (t == nullptr) msg = T ("TODAVÍA NO HAY TOMA", "NO TAKE YET");
        else if (proc.isRendering()) msg = T ("CREANDO EL SWELL…", "BUILDING THE SWELL…");
        else msg = T ("ELIGE UNA PALABRA EN LA TOMA", "PICK A WORD IN THE TAKE");
        lcd (g, msg, Wd * 0.5f, Hd * 0.55f, col::lcdDim, Anchor::middle, 12.0f);
        windowFront (g, box);
        return;
    }

    if (cache.version != proc.getRenderVersion() || cache.width != getWidth() || cache.focus != sw->wordIndex)
    {
        rebuild (*sw, xo, x1);
        cache.version = proc.getRenderVersion();
        cache.width = getWidth();
        cache.focus = sw->wordIndex;
    }

    const bool stereo = s.space != spaceMono;
    struct Lane { juce::String lab; float yc, h; const std::vector<float>* amp; };
    std::vector<Lane> lanes;
    if (stereo) lanes = { { "L", Hd * 0.42f, Hd * 0.15f, &cache.l }, { "R", Hd * 0.74f, Hd * 0.15f, &cache.r } };
    else        lanes = { { {}, Hd * 0.58f, Hd * 0.3f, &cache.l } };

    const float gTop = 24.0f, gBot = Hd - 16.0f;
    const double stepPx = sw->stepSamples * cache.pps;
    const bool rhythmic = ! sw->hits.empty();
    if (rhythmic && stepPx > 3.0)
        for (double x = xo; x >= x0; x -= stepPx)
        {
            g.setColour (col::ink.withAlpha (0.035f));
            g.drawVerticalLine ((int) x, gTop, gBot);
        }
    {
        int beat = 0;
        const double beatPx = 4.0 * stepPx;
        const int nBeats = (int) std::floor ((xo - x0) / beatPx + 1e-6);
        for (double x = xo - nBeats * beatPx; x < xo - 1.0; x += beatPx, ++beat)
        {
            g.setColour (col::ink.withAlpha (0.08f));
            g.drawVerticalLine ((int) x, gTop, gBot);
            if (beatPx > 18.0) lcd (g, juce::String (beat + 1), (float) x + 5.0f, Hd - 8.0f, col::lcdDim, Anchor::start, 9.5f);
        }
    }

    for (auto& ln : lanes)
    {
        g.setColour (col::ink.withAlpha (0.06f));
        g.drawHorizontalLine ((int) ln.yc, x0, x1);
        auto p = mirrored (*ln.amp, x0, ln.yc, ln.h);
        juce::ColourGradient cg (col::lcd.withAlpha (0.16f), x0, 0, col::lcd, xo, 0, false);
        cg.addColour (0.55, col::lcd.withAlpha (0.45f));
        g.setGradientFill (cg);
        g.fillPath (p);
        g.setColour (col::waveDim);
        g.fillPath (mirrored (cache.word, xo, ln.yc, ln.h));
        if (ln.lab.isNotEmpty()) lcd (g, ln.lab, x0 + 4.0f, ln.yc - ln.h + 2.0f, col::lcdDim, Anchor::start, 9.5f);
    }

    // inicio de la palabra (rombo) y fin de la palabra
    g.setColour (col::lcd);
    g.drawLine (xo, 8.0f, xo, Hd - 8.0f, 1.6f);
    juce::Path dia;
    dia.startNewSubPath (xo, 17.0f); dia.lineTo (xo + 4.5f, 21.5f); dia.lineTo (xo, 26.0f); dia.lineTo (xo - 4.5f, 21.5f); dia.closeSubPath();
    g.fillPath (dia);
    {
        const auto wEnd = t->words[(size_t) sw->wordIndex].end;
        const float xe = xo + (float) ((double) (wEnd - sw->onset) * cache.pps);
        if (xe < x1)
        {
            g.setColour (col::lcd.withAlpha (0.45f));
            g.drawLine (xe, 26.0f, xe, Hd - 8.0f, 1.1f);
        }
    }

    // cabezal de LISTEN
    const float prog = proc.getListenProgress();
    if (prog >= 0.0f)
    {
        const double total = (double) sw->audio.getNumSamples() / proc.getPreviewSwellFraction();
        const float xp = x0 + (float) (prog * total * cache.pps);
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

    const double secs = s.lengthSeconds();
    {
        // encabezado: lo que cabe antes de la palabra (se achica y, si hace falta, se recorta)
        juce::StringArray bits { modeName (s.mode), patternName (s.pattern), spaceName (s.space),
                                 s.stutter ? "STUTTER " + sliceLabel (s.slice) : juce::String(),
                                 lengthText (s.lengthIndex), juce::String (secs, 2) + " S" };
        const float room = xo - 24.0f;
        float size = 11.0f;
        auto head = joinBits (bits);
        while (size > 9.0f && textWidth (head, size) > room) size -= 0.25f;
        if (textWidth (head, size) > room) { bits.remove (5); head = joinBits (bits); }
        if (textWidth (head, size) > room) { bits.remove (2); head = joinBits (bits); }
        lcd (g, head, 14.0f, 12.0f, col::lcd, Anchor::start, size);
    }
    lcd (g, T ("PALABRA", "WORD"), xo + 10.0f, 12.0f, col::lcdDim);
    lcd (g, proc.isRendering() ? T ("CREANDO…", "RENDERING…") : (rhythmic ? T ("REJILLA 1/16", "GRID 1/16") : T ("REJILLA 1/4", "GRID 1/4")),
         Wd - 14.0f, 12.0f, col::lcdDim, Anchor::end);
    windowFront (g, box);
}

void SwellDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragged && e.getDistanceFromDragStart() > 6 && proc.getFocusSwell() != nullptr)
    {
        dragged = true;
        if (onDragOut) onDragOut();
    }
}

void SwellDisplay::mouseUp (const juce::MouseEvent&)
{
    if (! dragged) proc.toggleListen();
    dragged = false;
}

// ========================================================================================== RITMO
void StepsDisplay::paint (juce::Graphics& g)
{
    const float Wd = (float) getWidth(), Hd = (float) getHeight();
    const auto box = getLocalBounds().toFloat();
    windowBack (g, box);
    const auto s = proc.currentSettings();
    const double len = juce::jmin (16.0, s.lengthSteps());
    const double offset = 16.0 - len;
    auto rs = s.rhythm();
    rs.lengthSteps = len;
    auto hits = computeHits (rs);

    // ECO / DUB / GATE en SUAVE: golpes parejos según RATE
    const bool regular = hits.empty() && ! s.stutter && (s.mode == modeEcho || s.mode == modeDub || s.mode == modeGate);
    if (regular)
    {
        const double div = rateDivisionBeats (s.rate) * 4.0;
        int j = 1;
        for (double st = len - div; st >= -1e-9; st -= div, ++j)
        {
            Hit h;
            h.step = st;
            h.lane = s.space == spacePingPong ? (j % 2) : -1;
            hits.push_back (h);
        }
    }

    std::map<std::pair<int, int>, std::vector<std::pair<int, float>>> lit;   // (carril, paso) → (sub, nivel)
    std::map<int, int> subs;
    for (auto& h : hits)
    {
        const int st = juce::jlimit (0, 15, (int) std::floor (offset + h.step + 1e-6));
        subs[st] = juce::jmax (subs[st], h.numSubs);
    }
    for (auto& h : hits)
    {
        const int st = juce::jlimit (0, 15, (int) std::floor (offset + h.step + 1e-6));
        const int n = subs[st];
        const int k = juce::jlimit (0, n - 1, (int) std::round ((offset + h.step - st) * n));
        const float lvl = 0.45f + 0.55f * std::pow ((float) ((h.step + 1.0) / (len + 1.0)), 1.1f);
        for (int lane : (h.lane == -1 ? std::vector<int> { 0, 1 } : std::vector<int> { h.lane }))
            lit[{ lane, st }].push_back ({ k, lvl });
    }

    for (int lane = 0; lane < 2; ++lane)
    {
        const float y = lane == 0 ? rowL : rowR;
        lcd (g, lane == 0 ? "L" : "R", 12.0f, y + rowH * 0.5f, col::lcdDim, Anchor::start, 10.0f);
        for (int i = 0; i < 16; ++i)
        {
            const float x = padX (i);
            const bool inside = i >= (int) std::floor (offset + 1e-6);
            g.setColour (juce::Colour (i % 4 == 0 ? 0xff1d242b : 0xff191f25).withMultipliedAlpha (inside ? 1.0f : 0.45f));
            g.fillRoundedRectangle (x, y, pw, rowH, 2.0f);
            g.setColour (juce::Colour (0xff262e36));
            g.drawRoundedRectangle (x, y, pw, rowH, 2.0f, 0.8f);
            const int n = subs.count (i) ? subs[i] : 1;
            const float sw = (pw - (n - 1) * 1.5f) / n;
            for (int k = 1; k < n; ++k)
            {
                g.setColour (juce::Colour (0xff0b0e11));
                g.fillRect (x + k * (sw + 1.5f) - 1.5f, y, 1.5f, rowH);
            }
            auto it = lit.find ({ lane, i });
            if (it == lit.end()) continue;
            for (auto& [k, lvl] : it->second)
            {
                g.setColour (mixc (juce::Colour (0xff2c333a), col::lcd, lvl));
                g.fillRoundedRectangle (x + k * (sw + 1.5f), y, sw, rowH, n > 1 ? 1.2f : 2.0f);
            }
        }
    }

    if (hits.empty())
    {
        const float xa = padX ((int) std::floor (offset + 1e-6)), xb = padX (15) + pw;
        juce::Path p;
        p.addTriangle (xa, rowL + (rowR + rowH - rowL) * 0.5f, xb, rowL, xb, rowR + rowH);
        g.setGradientFill (juce::ColourGradient (col::lcd.withAlpha (0.02f), xa, 0, col::lcd.withAlpha (0.6f), xb, 0, false));
        g.fillPath (p);
    }
    for (int k = 0; k < 4; ++k)
        lcd (g, juce::String (k + 1), padX (k * 4) + 2.0f, Hd - 9.0f, col::lcdDim, Anchor::start, 9.5f);

    juce::String name = hits.empty() ? patternName (patSmooth) : patternName (s.pattern);
    if (regular) name = rateDivisionLabel (s.rate);
    if (s.stutter && ! hits.empty()) name += " + STUTTER";
    juce::String how;
    if (hits.empty()) how = T ("CONTINUO", "CONTINUOUS");
    else if (s.space == spacePingPong) how = juce::String::fromUTF8 ("PING-PONG  L \xe2\x87\x84 R");
    else how = spaceName (s.space);
    lcd (g, name, 14.0f, 12.0f);
    lcd (g, how, Wd - 12.0f, 12.0f, col::lcdDim, Anchor::end);
    windowFront (g, box);
}

void StepsDisplay::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position;
    int lane = -1;
    if (p.y >= rowL - 2 && p.y <= rowL + rowH + 2) lane = 0;
    else if (p.y >= rowR - 2 && p.y <= rowR + rowH + 2) lane = 1;
    if (lane < 0) return;
    for (int i = 0; i < 16; ++i)
        if (p.x >= padX (i) - 1.5f && p.x <= padX (i) + pw + 1.5f)
        {
            proc.togglePad (lane, i);
            repaint();
            return;
        }
}

// ================================================================================ descripción
void DescWindow::paint (juce::Graphics& g)
{
    const auto box = getLocalBounds().toFloat();
    windowBack (g, box);
    const auto s = proc.currentSettings();
    auto txt = modeDescription (s.mode);
    float size = 10.5f;
    while (size > 8.0f && textWidth (txt, size, 1.0f) > box.getWidth() - 16.0f) size -= 0.25f;
    lcd (g, txt, box.getCentreX(), box.getCentreY(), col::lcdDim, Anchor::middle, size, 1.0f);
    windowFront (g, box);
}
} // namespace inhale::ui
