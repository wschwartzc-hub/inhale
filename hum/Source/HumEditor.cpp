#include "HumEditor.h"
#include "I18n.h"

namespace hum::ui
{
using inhale::T;
using inhale::english;
using inhale::langVersion;
using inhale::Recorder;

namespace
{
    // ventanas de pantalla (coordenadas de diseño)
    const juce::Rectangle<int> vozRect   { 256, 84, 656, 132 };
    const juce::Rectangle<int> chordRect { 256, 254, 656, 90 };
    const juce::Rectangle<int> libRect   { 936, 84, 280, 260 };
    const juce::Rectangle<int> cardsRect { 64, 414, 496, 56 };
    const juce::Rectangle<int> pianoRect { 64, 480, 496, 104 };
    const juce::Rectangle<int> whyRect   { 64, 594, 496, 26 };

    juce::String U (const char* s)                { return juce::String::fromUTF8 (s); }
    Caption tr (const char* es, const char* en)  { return [es, en] { return T (es, en); }; }
    Caption fixed (const char* s)                { return [s] { return juce::String::fromUTF8 (s); }; }

    template <typename Fn>
    Labels labelsOf (int n, Fn fn)
    {
        return [n, fn] { juce::StringArray a; for (int i = 0; i < n; ++i) a.add (fn (i)); return a; };
    }

    Knob::Style smallKnob()
    {
        Knob::Style s;
        s.R = 24.0f; s.scaleR = 37.0f; s.scaleSize = 9.5f; s.lobes = 9; s.captionDy = 54.0f; s.captionSize = 12.0f;
        return s;
    }

    Selector::Style rotary (float r, float L, float w, float size, float captionDy, float boxW)
    {
        Selector::Style s;
        s.r = r; s.L = L; s.w = w; s.size = size; s.captionDy = captionDy;
        s.boxW = boxW; s.boxTop = r + 26.0f; s.boxBottom = captionDy + 16.0f;
        return s;
    }

    Selector::Style threeWay (float r, float spread, float L, float w, float captionDy, float boxW)
    {
        auto s = rotary (r, L, w, 11.0f, captionDy, boxW);
        s.a0 = -spread; s.a1 = spread; s.three = true;
        return s;
    }

    void sectionHead (juce::Graphics& g, const juce::String& s, float cx, float y, float left, float right)
    {
        const float hw = textWidth (s, 12.0f, 1.8f) * 0.5f + 14.0f;
        label (g, s, cx, y, 0.75f, Anchor::middle, 12.0f);
        g.setColour (col::ink.withAlpha (0.22f));
        g.fillRect (left, y, cx - hw - left, 1.0f);
        g.fillRect (cx + hw, y, right - cx - hw, 1.0f);
    }

    bool isAudioFile (const juce::String& path)
    {
        return juce::File (path).hasFileExtension ("wav;aif;aiff;flac;mp3;m4a;caf;ogg");
    }
}

// ===================================================================================== fondo
void Background::paint (juce::Graphics& g)
{
    const float s = juce::jlimit (0.5f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (cache.isNull() || std::abs (s - cacheScale) > 0.01f || cacheLang != langVersion())
    {
        cacheScale = s;
        cacheLang = langVersion();
        cache = juce::Image (juce::Image::ARGB, juce::roundToInt (design::W * s), juce::roundToInt (design::H * s), true);
        juce::Graphics ig (cache);
        ig.addTransform (juce::AffineTransform::scale (s));
        draw (ig);
    }
    g.drawImageTransformed (cache, juce::AffineTransform::scale (1.0f / cacheScale));
}

void Background::draw (juce::Graphics& g)
{
    const bool en = english();
    g.fillAll (col::bg);
    panelUnit (g, { 0, 46, 1280, 320 }, true, true);
    panelUnit (g, { 0, 366, 620, 300 }, true, false);
    panelUnit (g, { 620, 366, 660, 300 }, false, true);
    panelUnit (g, { 0, 666, 880, 244 }, true, false);
    panelUnit (g, { 880, 666, 400, 244 }, false, true);

    // ---- unidad 1
    label (g, T ("¿QUÉ CANTAS?", "WHAT ARE YOU SINGING?"), 148, 194, 0.85f, Anchor::middle, en ? 10.5f : 12.0f);
    label (g, T ("VOZ", "VOICE"), 264, 70, 1.0f, Anchor::start);
    text (g, T ("CAPA", "LAYER"), 668, 70, 10.5f, col::ink.withAlpha (0.8f), Anchor::end, 1.4f, true, true);
    label (g, T ("ACORDES", "CHORDS"), 264, 236, 1.0f, Anchor::start);
    text (g, T ("ARRASTRA AL DAW", "DRAG TO DAW"), 480, 236, 10.0f, col::ink.withAlpha (0.75f), Anchor::end, 1.4f, true, true);
    label (g, T ("PROGRESIONES", "PROGRESSIONS"), 944, 70, 1.0f, Anchor::start);

    // ---- unidad 2
    label (g, T ("ACORDE", "CHORD"), 72, 392, 1.0f, Anchor::start);
    const auto line = T ("HUM  ·  DE LA VOZ A LOS ACORDES  ·  VC-1", "HUM  ·  FROM VOICE TO CHORDS  ·  VC-1");
    emblem (g, 312.0f - textWidth (line, 10.5f, 1.4f) * 0.5f - 22.0f, 645, 6);
    text (g, line, 312, 645, 10.5f, col::ink, Anchor::middle, 1.4f, true, true);

    label (g, T ("GÉNERO", "GENRE"), 692, 392, 1.0f, Anchor::start);
    auto sub = [&] (float cx, const char* es, const char* e)
    {
        text (g, T (es, e), cx, 645, 8.5f, col::ink.withAlpha (0.7f), Anchor::middle, 1.2f, true, true);
    };
    sub (744, "OSCURO  →  LUMINOSO", "DARK  →  BRIGHT");
    sub (900, "SIMPLE  →  RICO", "SIMPLE  →  RICH");
    sub (1050, "TIEMPO Y FUERZA", "TIMING & VELOCITY");

    // ---- unidad 3
    sectionHead (g, T ("ARREGLO", "ARRANGEMENT"), 440, 692, 72, 808);
    sectionHead (g, T ("SONIDO DE PRUEBA", "PREVIEW SOUND"), 1080, 692, 952, 1208);
}

// ===================================================================================== rack
KeyButton& Rack::addKey (Caption lab, juce::Rectangle<float> r, float size, float tracking, bool grip)
{
    auto k = std::make_unique<KeyButton> (std::move (lab), size, tracking, grip);
    k->setBounds (juce::Rectangle<float> (r.getX(), r.getY(), r.getWidth() + 1.5f, r.getHeight() + 2.0f).toNearestInt());
    addAndMakeVisible (*k);
    keys.push_back (std::move (k));
    return *keys.back();
}

Rack::Rack (HumProcessor& p)
    : proc (p),
      toolbar (p),
      voiceView (p, axis), chordsView (p, axis), libraryView (p), cards (p), piano (p), why (p),
      rec (fixed ("REC"), 31.0f),
      listen (tr ("ESCUCHAR", "LISTEN"), 31.0f),
      voices (p.apvts, pid::voices, tr ("VOCES", "VOICES"), [] {
          Knob::Style s;
          s.R = 30.0f; s.scaleR = 47.0f; s.scaleSize = 14.0f; s.lobes = 9; s.captionDy = 66.0f;
          s.scale = { "2", "3", "4", "5" }; s.scaleMedium = true; s.a0 = -105.0f; s.a1 = 105.0f;
          return s; }()),
      registro (p.apvts, pid::reg, tr ("REGISTRO", "REGISTER"), [] {
          Knob::Style s;
          s.R = 27.0f; s.scaleR = 43.0f; s.scaleSize = 11.5f; s.lobes = 9; s.captionDy = 66.0f;
          s.scale = { U ("\xe2\x88\x92" "2"), U ("\xe2\x88\x92" "1"), "0", "+1", "+2" }; s.scaleMedium = true;
          s.a0 = -120.0f; s.a1 = 120.0f;
          s.scaleTitle = tr ("OCTAVA", "OCTAVE"); s.scaleTitleDy = -62.0f;
          return s; }()),
      change (p.apvts, pid::change, tr ("CAMBIO", "CHANGE"), [] {
          Knob::Style s;
          s.R = 27.0f; s.scaleR = 43.0f; s.scaleSize = 11.5f; s.lobes = 9; s.captionDy = 66.0f;
          s.scale = { "2", "1", "1/2", "1/4" }; s.scaleMedium = true; s.a0 = -110.0f; s.a1 = 110.0f;
          s.scaleTitle = tr ("COMPASES", "BARS"); s.scaleTitleDy = -62.0f;
          return s; }()),
      spread (p.apvts, pid::spread, labelsOf (numSpreads, [] (int i) { return spreadName (i); }), tr ("DISPOSICIÓN", "SPREAD"),
              threeWay (54, 42, 74, 24, 62, 250)),
      rhythm (p.apvts, pid::rhythm, labelsOf (numRhythms, [] (int i) { return rhythmName (i); }), tr ("RITMO", "RHYTHM"),
              rotary (54, 72, 23, 11.0f, 66, 300)),
      sound (p.apvts, pid::sound, labelsOf (numSounds, [] (int i) { return soundName (i); }), tr ("SONIDO", "SOUND"),
             rotary (52, 70, 22, 11.0f, 66, 280)),
      volume (p.apvts, pid::volume, tr ("VOLUMEN", "VOLUME"), smallKnob()),
      color (p.apvts, pid::color, tr ("COLOR", "COLOUR"), smallKnob()),
      rich (p.apvts, pid::rich, tr ("RIQUEZA", "RICHNESS"), smallKnob()),
      humanize (p.apvts, pid::humanize, tr ("HUMANIZAR", "HUMANIZE"), smallKnob()),
      swing (p.apvts, pid::swing, fixed ("SWING"), smallKnob())
{
    setSize (design::W, design::H);
    background.setBounds (getLocalBounds());
    background.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (background);

    auto changed = [this] { refreshAll(); };
    auto msg = [this] (const juce::String& m) { message (m, 5000); };

    // ---- pantallas
    voiceView.setBounds (vozRect);
    chordsView.setBounds (chordRect);
    libraryView.setBounds (libRect);
    cards.setBounds (cardsRect);
    piano.setBounds (pianoRect);
    why.setBounds (whyRect);
    why.setInterceptsMouseClicks (false, false);
    for (auto* c : std::initializer_list<juce::Component*> { &voiceView, &chordsView, &libraryView, &cards, &piano, &why })
        addAndMakeVisible (c);
    voiceView.onFit = [this] { fitTime(); };
    voiceView.onChanged = chordsView.onChanged = libraryView.onChanged = cards.onChanged = changed;
    voiceView.onMessage = chordsView.onMessage = libraryView.onMessage = msg;

    // ---- REC · ESCUCHAR · ¿QUÉ CANTAS?
    for (auto* b : { &rec, &listen })
    {
        b->lampDy = -46.0f;
        b->captionDy = 50.0f;
        addAndMakeVisible (b);
    }
    rec.symbol = [] { return 0; };
    rec.lamp = [this]
    {
        const auto ms = juce::Time::getMillisecondCounter();
        if (proc.isRecording()) return (ms / 400) % 2 == 0 ? 1.0f : 0.35f;
        if (proc.isArmed()) return (ms / 700) % 2 == 0 ? 0.8f : 0.0f;
        return 0.0f;
    };
    rec.onClick = [this]
    {
        const bool starting = ! proc.isRecording() && ! proc.isArmed();
        proc.toggleRecord();
        if (starting && proc.layersMode())
            message (T ("GRABANDO LA CAPA ", "RECORDING LAYER ") + juce::String (proc.getCurrentLayer() + 1));
    };
    listen.symbol = [this] { return proc.isListening() ? 2 : 1; };
    listen.lamp = [this] { return proc.isListening() ? 1.0f : 0.0f; };
    listen.onClick = [this]
    {
        if (proc.numUsedLayers() == 0 && ! proc.isListening())
        {
            message (T ("PRIMERO GRABA O CARGA TU VOZ", "RECORD OR LOAD YOUR VOICE FIRST"));
            return;
        }
        proc.toggleListen();
    };
    rec.place (104, 118);
    listen.place (192, 118);

    for (int i = 0; i < numSingModes; ++i)
    {
        auto& k = addKey ([i] { return singModeName (i); }, { 72, 210 + 28.0f * (float) i, 152, 22 }, 10.5f, 1.4f);
        k.isLitFn = [this, i] { return (int) proc.currentMode() == i; };
        k.onClick = [this, i]
        {
            if (auto* prm = proc.apvts.getParameter (pid::mode))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i));
                prm->endChangeGesture();
            }
            if (i == (int) SingMode::layers)
                message (T ("CAPAS: GRABA UNA VOZ, LUEGO OTRA ENCIMA (HASTA 4)", "LAYERS: RECORD ONE VOICE, THEN ANOTHER ON TOP (UP TO 4)"));
            refreshAll();
        };
        modeKeys.push_back (&k);
    }

    // ---- VOZ: tonalidad, capas, zoom
    keyKey = &addKey ([this]
    {
        const auto& h = proc.harmony();
        if (proc.numUsedLayers() == 0 && ! proc.getFixedKey()) return T ("TONO: —", "KEY: —");
        return T ("TONO: ", "KEY: ") + keyName (h.key(), english());
    }, { 330, 59, 150, 22 }, 10.0f, 1.2f);
    keyKey->onClick = [this] { showKeyMenu(); };
    autoKey = &addKey (fixed ("AUTO"), { 486, 59, 50, 22 }, 10.0f, 1.2f);
    autoKey->isLitFn = [this] { return ! proc.getFixedKey().has_value(); };
    autoKey->onClick = [this] { proc.setFixedKey (std::nullopt); message (T ("TONO AUTOMÁTICO", "AUTOMATIC KEY")); refreshAll(); };
    fixKey = &addKey (tr ("FIJAR", "LOCK"), { 542, 59, 56, 22 }, 10.0f, 1.2f);
    fixKey->isLitFn = [this] { return proc.getFixedKey().has_value(); };
    fixKey->onClick = [this]
    {
        if (proc.getFixedKey()) proc.setFixedKey (std::nullopt);
        else proc.setFixedKey (proc.harmony().key());
        message (proc.getFixedKey() ? T ("TONO FIJADO: LAS SIGUIENTES TOMAS VAN EN ", "KEY LOCKED: NEXT TAKES STAY IN ") + keyName (*proc.getFixedKey(), english())
                                    : T ("TONO AUTOMÁTICO", "AUTOMATIC KEY"));
        refreshAll();
    };
    for (int i = 0; i < maxLayers; ++i)
    {
        auto& k = addKey ([i] { return juce::String (i + 1); }, { 676 + 28.0f * (float) i, 59, 26, 22 }, 11.0f, 0.0f);
        k.isLitFn = [this, i] { return proc.layersMode() ? proc.getCurrentLayer() == i : i == 0; };
        k.isEnabledFn = [this, i] { return proc.layersMode() && i <= proc.numUsedLayers(); };
        k.onClick = [this, i]
        {
            proc.setCurrentLayer (i);
            message (proc.getLayer (i).take != nullptr ? T ("CAPA ", "LAYER ") + juce::String (i + 1) + T (": REC LA VUELVE A GRABAR", ": REC RECORDS IT AGAIN")
                                                     : T ("CAPA ", "LAYER ") + juce::String (i + 1) + T (": PULSA REC Y CANTA OTRA VOZ", ": PRESS REC AND SING ANOTHER VOICE"));
            refreshAll();
        };
        layerKeys.push_back (&k);
    }
    zoomOut = &addKey (fixed ("\xe2\x88\x92"), { 806, 59, 30, 22 }, 13.0f, 0.0f);
    zoomIn = &addKey (fixed ("+"), { 838, 59, 30, 22 }, 13.0f, 0.0f);
    fitKey = &addKey (tr ("TODO", "FIT"), { 870, 59, 42, 22 }, 10.0f, 1.2f);
    auto zoom = [this] (double f)
    {
        const double c = (axis.from + axis.to) * 0.5, span = juce::jlimit (2.0, 512.0, axis.span() * f);
        axis.from = c - span * 0.5;
        axis.to = c + span * 0.5;
        refreshAll();
    };
    zoomOut->onClick = [zoom] { zoom (2.0); };
    zoomIn->onClick = [zoom] { zoom (0.5); };
    fitKey->onClick = [this] { fitTime(); refreshAll(); };

    // ---- ACORDES: arrastrar al DAW
    struct DragDef { KeyButton** key; Caption label; float x, w; HumProcessor::What what; };
    const DragDef drags[] = {
        { &dragChords, tr ("ACORDES", "CHORDS"),   488, 118, HumProcessor::chordsTrack },
        { &dragBass,   tr ("BAJO", "BASS"),        612, 88,  HumProcessor::bassTrack },
        { &dragMelody, tr ("MELODÍA", "MELODY"),   706, 110, HumProcessor::melodyTrack },
        { &dragAll,    tr ("TODO", "ALL"),         822, 90,  HumProcessor::allTracks },
    };
    for (auto& d : drags)
    {
        auto& k = addKey (d.label, { d.x, 225, d.w, 22 }, 10.5f, 1.4f, true);
        const auto what = d.what;
        k.isEnabledFn = [this] { return proc.hasChords(); };
        k.onDragOut = [this, &k, what] { dragOut (&k, what); };
        k.onClick = [this, what] { saveAndReveal (what); };
        *d.key = &k;
    }

    // ---- ACORDE elegido: acciones
    auto hasChords = [this] { return proc.hasChords(); };
    lockKey = &addKey (tr ("FIJAR", "LOCK"), { 186, 381, 54, 22 }, 10.0f, 1.2f);
    lockKey->isLitFn = [this] { return proc.hasChords() && proc.harmony().isLocked (proc.getFocus()); };
    lockKey->isEnabledFn = hasChords;
    lockKey->onClick = [this]
    {
        proc.toggleLock (proc.getFocus());
        message (proc.harmony().isLocked (proc.getFocus()) ? T ("FIJADO: NO CAMBIA AUNQUE CAMBIES EL GÉNERO, EL COLOR O LA TOMA",
                                                                "LOCKED: IT STAYS EVEN IF YOU CHANGE GENRE, COLOUR OR TAKE")
                                                           : T ("ACORDE SUELTO", "CHORD UNLOCKED"));
        refreshAll();
    };
    moreKey = &addKey (tr ("MÁS COMO ESTE", "MORE LIKE THIS"), { 246, 381, 120, 22 }, 10.0f, 1.2f);
    moreKey->isEnabledFn = hasChords;
    moreKey->onClick = [this]
    {
        proc.moreLikeThis (proc.getFocus());
        message (T ("LAS PROPUESTAS SE INCLINAN A ESTE COLOR", "PROPOSALS NOW LEAN TOWARDS THIS COLOUR"));
        refreshAll();
    };
    surpriseKey = &addKey (tr ("SORPRÉNDEME", "SURPRISE ME"), { 372, 381, 104, 22 }, 10.0f, 1.2f);
    surpriseKey->isEnabledFn = hasChords;
    surpriseKey->onClick = [this]
    {
        if (! proc.surprise (proc.getFocus())) message (T ("NO HAY OTRO QUE ENCAJE AQUÍ", "NOTHING ELSE FITS HERE"));
        refreshAll();
    };
    favKey = &addKey (tr ("FAVORITA", "FAVOURITE"), { 482, 381, 78, 22 }, 10.0f, 1.0f);
    favKey->isEnabledFn = hasChords;
    favKey->onClick = [this]
    {
        if (proc.addFavourite())
        {
            message (T ("GUARDADA EN MÍAS", "SAVED TO MINE"));
            libraryView.showMine (true);
        }
        refreshAll();
    };

    // ---- GÉNERO
    {
        const float left = 684.0f, right = 1216.0f, gap = 6.0f, w = (right - left - 4 * gap) / 5.0f;
        for (int i = 0; i < numGenres(); ++i)
        {
            const float x = left + (w + gap) * (float) (i % 5), y = 406.0f + 28.0f * (float) (i / 5);
            auto& k = addKey ([i] { return inhale::upper (genre (i).name (english())); }, { x, y, w, 22 }, 10.0f, 1.0f);
            k.isLitFn = [this, i] { return proc.currentGenre() == i; };
            k.onClick = [this, i]
            {
                proc.chooseGenre (i);
                const auto& d = *genre (i).def;
                message (inhale::upper (genre (i).name (english())) + U ("  \xc2\xb7  ") + juce::String (d.bpmLow) + U ("\xe2\x80\x93")
                         + juce::String (d.bpmHigh) + U (" BPM  \xc2\xb7  ") + juce::String ((int) genre (i).progressions.size())
                         + T (" PROGRESIONES", " PROGRESSIONS"));
                refreshAll();
            };
            genreKeys.push_back (&k);
        }
    }
    color.place (744, 574);
    rich.place (900, 574);
    humanize.place (1050, 574);
    swing.place (1164, 574);

    // ---- ARREGLO · SONIDO
    voices.place (116, 794);
    spread.place (270, 812);
    registro.place (418, 800);
    change.place (538, 800);
    rhythm.place (756, 806);
    sound.place (1006, 806);
    volume.place (1170, 800);

    for (auto* c : std::initializer_list<juce::Component*> { &voices, &registro, &change, &spread, &rhythm, &sound, &volume,
                                                             &color, &rich, &humanize, &swing })
        addAndMakeVisible (c);

    toolbar.setBounds (0, 0, design::W, 46);
    addAndMakeVisible (toolbar);
    toolbar.onLoadFile = [this] { loadFile(); };
    toolbar.onExport = [this] (int w) { exportFile ((HumProcessor::What) w); };
    toolbar.onOpenExportFolder = [] { auto f = HumProcessor::exportFolder(); f.createDirectory(); f.startAsProcess(); };
    toolbar.onClearTake = [this] { proc.clearTake(); fitTime(); refreshAll(); };
    toolbar.onAbout = [this] { about(); };
    toolbar.onScale = [this] (float s) { if (onScale) onScale (s); };
    toolbar.currentScale = [this] { return currentScale; };

    fitTime();
    chordsView.refresh();
}

void Rack::fitTime()
{
    const auto& h = proc.harmony();
    const int bpb = proc.beatsPerBar();
    double a = 1.0e9, b = -1.0e9;
    if (h.numSlots() > 0) { a = h.firstBeat(); b = h.lastBeat(); }
    const double bpmScale = proc.getBpm() / 60.0;
    const int n = proc.layersMode() ? maxLayers : 1;
    for (int l = 0; l < n && h.numSlots() == 0; ++l)            // sin acordes todavía: lo que dura la toma
        if (auto t = proc.getLayer (l).take)
        {
            const double s = h.grid().startBeat + proc.layerOffsetBeats (l);
            a = juce::jmin (a, s);
            b = juce::jmax (b, s + t->seconds() * bpmScale);
        }
    if (a > b) { a = h.grid().startBeat; b = a + 8.0 * bpb; }
    axis.from = std::floor (a / bpb) * bpb;
    axis.to = juce::jmax (axis.from + bpb, std::ceil (b / bpb - 1.0e-6) * bpb);
}

void Rack::refreshAll()
{
    chordsView.refresh();
    for (auto* c : std::initializer_list<juce::Component*> { &voiceView, &libraryView, &cards, &piano, &why })
        c->repaint();
    for (auto& k : keys) k->repaint();
    rec.repaint();
    listen.repaint();
}

void Rack::tick()
{
    toolbar.tick();
    const int lv = langVersion();
    if (lv != lastLang)
    {
        lastLang = lv;
        updateTooltips();
        repaint();
    }

    const int recState = (int) proc.getRecorder().state();
    const bool recActive = recState == Recorder::armed || recState == Recorder::recording;
    const bool analysing = proc.isAnalysing();
    const int version = proc.getVersion();
    const int takes = proc.getTakeNumber(), used = proc.numUsedLayers(), layer = proc.getCurrentLayer();
    const double beat = proc.getPlayBeat();
    const bool playing = beat >= 0.0;

    if (takes != lastTakes || used != lastLayers || (lastAnalysing && ! analysing))
        fitTime();
    if (lastAnalysing && ! analysing)
    {
        if (used > 0 && ! proc.hasChords())
            message (T ("NO SE OYEN NOTAS CLARAS: CANTA MÁS CERCA DEL MICRO O MÁS FUERTE", "NO CLEAR NOTES: SING CLOSER TO THE MIC OR LOUDER"), 6000);
        else if (proc.hasChords())
            message (T ("LISTO: ", "READY: ") + juce::String (proc.harmony().numSlots()) + T (" ACORDES EN ", " CHORDS IN ")
                     + keyName (proc.harmony().key(), english()) + T ("  ·  TOCA UNO PARA VER SUS OPCIONES", "  ·  CLICK ONE TO SEE ITS OPTIONS"), 6000);
    }

    // el cabezal no se sale de la vista
    if (playing && (beat < axis.from || beat > axis.to))
    {
        const double span = axis.span();
        axis.from = std::floor (beat / proc.beatsPerBar()) * proc.beatsPerBar();
        axis.to = axis.from + span;
        chordsView.repaint();
    }

    if (version != lastVersion || takes != lastTakes || used != lastLayers || layer != lastLayer)
        refreshAll();
    else
    {
        if (recActive || recState != lastRecState || analysing || analysing != lastAnalysing || playing || playing != lastPlaying)
            voiceView.repaint();
        if (playing || playing != lastPlaying)
            chordsView.repaint();
        if (recActive || recState != lastRecState)
            rec.repaint();
        if (playing != lastPlaying || proc.isListening())
            listen.repaint();
        if (analysing != lastAnalysing) keyKey->repaint();
    }

    lastVersion = version;
    lastRecState = recState;
    lastAnalysing = analysing;
    lastTakes = takes;
    lastLayers = used;
    lastLayer = layer;
    lastPlaying = playing;
    lastBeat = beat;
}

void Rack::showKeyMenu()
{
    juce::PopupMenu m, modes;
    const auto cur = proc.harmony().key();
    const bool en = english();
    m.addItem (1, T ("Automático (lo que cantas)", "Automatic (from what you sing)"), true, ! proc.getFixedKey().has_value());
    const auto& ranking = proc.harmony().detectedKey().ranking;
    if (! ranking.empty())
    {
        m.addSeparator();
        m.addSectionHeader (T ("LOS QUE MEJOR ENCAJAN", "BEST MATCHES"));
        for (int i = 0; i < (int) ranking.size() && i < 4; ++i)
            m.addItem (500 + i, keyName (ranking[(size_t) i].key, en), true, proc.getFixedKey() && *proc.getFixedKey() == ranking[(size_t) i].key);
    }
    m.addSeparator();
    juce::PopupMenu major, minor;
    for (int t = 0; t < 12; ++t)
    {
        const Key kM { t, Mode::major }, km { t, Mode::minor };
        major.addItem (100 + t, keyName (kM, en), true, proc.getFixedKey() && *proc.getFixedKey() == kM);
        minor.addItem (200 + t, keyName (km, en), true, proc.getFixedKey() && *proc.getFixedKey() == km);
    }
    m.addSubMenu (T ("Mayores", "Major"), major);
    m.addSubMenu (T ("Menores", "Minor"), minor);
    for (int md = 2; md < hum::numModes; ++md)
    {
        juce::PopupMenu sub;
        for (int t = 0; t < 12; ++t)
        {
            const Key k { t, (Mode) md };
            sub.addItem (300 + md * 12 + t, keyName (k, en), true, proc.getFixedKey() && *proc.getFixedKey() == k);
        }
        modes.addSubMenu (modeName ((Mode) md, en), sub);
    }
    m.addSubMenu (T ("Modos", "Modes"), modes);
    juce::ignoreUnused (cur);

    juce::Component::SafePointer<Rack> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (keyKey), [safe, ranking] (int r)
    {
        if (safe == nullptr || r == 0) return;
        std::optional<Key> k;
        if (r == 1) k.reset();
        else if (r >= 500 && r < 504) k = ranking[(size_t) (r - 500)].key;
        else if (r >= 100 && r < 112) k = Key { r - 100, Mode::major };
        else if (r >= 200 && r < 212) k = Key { r - 200, Mode::minor };
        else if (r >= 300) k = Key { (r - 300) % 12, (Mode) ((r - 300) / 12) };
        safe->proc.setFixedKey (k);
        safe->message (k ? T ("TONO: ", "KEY: ") + keyName (*k, english()) : T ("TONO AUTOMÁTICO", "AUTOMATIC KEY"));
        safe->refreshAll();
    });
}

void Rack::updateTooltips()
{
    rec.setTooltip (T ("Graba tu voz: pulsa REC y dale play al DAW (vuelve a pulsar para terminar). Sin DAW, graba al momento.",
                       "Record your voice: press REC and play your DAW (press again to stop). Without a DAW it records right away."));
    listen.setTooltip (T ("Escucha tu voz con los acordes y el bajo (sonido de prueba)", "Hear your voice with the chords and bass (preview sound)"));
    const char* modeTipsEs[] = { "Cantas la melodía y HUM arma los acordes que la acompañan",
                                 "Tu nota es la de arriba de cada acorde: HUM lo arma debajo",
                                 "Tu nota es el bajo: HUM arma el acorde encima",
                                 "Cada tarareo largo es un acorde: HUM busca cuál es y sus opciones",
                                 "Cantas voz por voz (hasta 4 capas) y HUM las junta en el acorde real más cercano" };
    const char* modeTipsEn[] = { "You sing the melody and HUM builds the chords that go with it",
                                 "Your note is the top of each chord: HUM builds it underneath",
                                 "Your note is the bass: HUM builds the chord on top",
                                 "Each long hum is a chord: HUM finds which one and its options",
                                 "You sing voice by voice (up to 4 layers) and HUM fits them to the nearest real chord" };
    for (int i = 0; i < (int) modeKeys.size(); ++i) modeKeys[(size_t) i]->setTooltip (T (modeTipsEs[i], modeTipsEn[i]));
    keyKey->setTooltip (T ("El tono de la canción (clic = elegirlo a mano)", "The song's key (click = choose it yourself)"));
    autoKey->setTooltip (T ("El tono sale de lo que cantas", "The key comes from what you sing"));
    fixKey->setTooltip (T ("Deja el tono fijo para que las siguientes tomas encajen en la misma canción", "Keeps the key so later takes fit the same song"));
    for (auto* k : layerKeys) k->setTooltip (T ("Capa (modo CAPAS): elige cuál grabas · el menú ••• borra una", "Layer (LAYERS mode): pick which one you record · the ••• menu clears one"));
    zoomOut->setTooltip (T ("Alejar", "Zoom out"));
    zoomIn->setTooltip (T ("Acercar", "Zoom in"));
    fitKey->setTooltip (T ("Ver toda la toma", "Show the whole take"));
    dragChords->setTooltip (T ("Arrastra los acordes a FL Studio (u otro DAW) como MIDI · clic = guardar el archivo y mostrarlo",
                               "Drag the chords into FL Studio (or another DAW) as MIDI · click = save the file and show it"));
    dragBass->setTooltip (T ("Arrastra el bajo como MIDI · clic = guardarlo", "Drag the bass as MIDI · click = save it"));
    dragMelody->setTooltip (T ("Arrastra tu melodía como MIDI · clic = guardarla", "Drag your melody as MIDI · click = save it"));
    dragAll->setTooltip (T ("Arrastra un MIDI con las 3 pistas (acordes, bajo y melodía) · clic = guardarlo",
                            "Drag one MIDI file with the 3 tracks (chords, bass and melody) · click = save it"));
    lockKey->setTooltip (T ("Fija este acorde: no cambia aunque cambies el género, el color o la toma", "Lock this chord: it stays even if you change genre, colour or take"));
    moreKey->setTooltip (T ("Las siguientes propuestas se inclinan a este color", "Later proposals lean towards this colour"));
    surpriseKey->setTooltip (T ("Otro acorde que también encaja aquí", "Another chord that also fits here"));
    favKey->setTooltip (T ("Guarda esta progresión en MÍAS (para todas tus canciones)", "Save this progression to MINE (for all your songs)"));
    voiceView.setTooltip (T ("Tus notas · arrastra una nota arriba o abajo para corregirla · clic derecho = más · rueda = moverse · doble clic = ver todo",
                             "Your notes · drag a note up or down to fix it · right-click = more · wheel = scroll · double-click = fit"));
    chordsView.setTooltip (T ("Clic = elegir y oír · doble clic = fijar · clic derecho = opciones · clic en GOLPE = otro ritmo del género",
                              "Click = select and hear · double-click = lock · right-click = options · click HITS = another genre rhythm"));
    libraryView.setTooltip (T ("Progresiones ganadoras del género, ordenadas por cuánto encajan con lo que cantaste · clic = aplicarla",
                               "Winning progressions of the genre, sorted by how well they fit what you sang · click = apply it"));
    cards.setTooltip (T ("Las 3 opciones para este acorde: clic = elegirla y oírla", "The 3 options for this chord: click = pick it and hear it"));
    piano.setTooltip (T ("Las notas del acorde (tu nota en ámbar) · clic = oírlo", "The chord's notes (your note in amber) · click = hear it"));
    voices.setTooltip (T ("Cuántas notas tiene cada acorde", "How many notes each chord has"));
    spread.setTooltip (T ("CERRADA: notas juntas · ABIERTA · AMPLIA: repartidas en el registro", "CLOSE: notes together · OPEN · WIDE: spread across the register"));
    registro.setTooltip (T ("Sube o baja los acordes por octavas", "Moves the chords up or down by octaves"));
    change.setTooltip (T ("Cada cuánto cambia el acorde", "How often the chord changes"));
    rhythm.setTooltip (T ("Cómo se tocan los acordes: sostenidos, siguiendo tu voz, con el ritmo del género, arpegio, rasgueo o stabs",
                          "How the chords are played: held, following your voice, with the genre rhythm, arpeggio, strum or stabs"));
    sound.setTooltip (T ("Sonido para escuchar aquí (al DAW va el MIDI)", "Sound to listen here (MIDI goes to the DAW)"));
    volume.setTooltip (T ("Volumen del sonido de prueba", "Preview sound level"));
    color.setTooltip (T ("Oscuro → luminoso: qué variantes de los acordes prefiere", "Dark → bright: which chord variants it prefers"));
    rich.setTooltip (T ("Simple → rico: de tríadas a acordes con 7ª, 9ª, 11ª y 13ª", "Simple → rich: from triads to 7th, 9th, 11th and 13th chords"));
    humanize.setTooltip (T ("Pequeñas variaciones de tiempo y fuerza, como un músico", "Small timing and velocity variations, like a player"));
    swing.setTooltip (T ("Retrasa las corcheas o semicorcheas de contratiempo", "Delays the off-beat 8ths or 16ths"));
    for (int i = 0; i < (int) genreKeys.size(); ++i)
    {
        const auto& d = *genre (i).def;
        genreKeys[(size_t) i]->setTooltip (inhale::upper (genre (i).name (english())) + ": " + juce::String ((int) genre (i).progressions.size())
                                           + T (" progresiones · ", " progressions · ") + juce::String (d.bpmLow) + "-" + juce::String (d.bpmHigh) + " BPM");
    }
}

void Rack::dragOut (juce::Component* sourceComp, HumProcessor::What what)
{
    const auto f = proc.writeMidiFile (what);
    if (! f.existsAsFile())
    {
        message (T ("TODAVÍA NO HAY ACORDES: CANTA ALGO PRIMERO", "NO CHORDS YET: SING SOMETHING FIRST"));
        return;
    }
    message (T ("SUÉLTALO EN EL DAW: ", "DROP IT IN YOUR DAW: ") + inhale::upper (f.getFileName()));
    if (! juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, sourceComp))
        f.revealToUser();
}

void Rack::saveAndReveal (HumProcessor::What what)
{
    const auto f = proc.writeMidiFile (what);
    if (! f.existsAsFile())
    {
        message (T ("TODAVÍA NO HAY ACORDES", "NO CHORDS YET"));
        return;
    }
    message (T ("GUARDADO (ARRASTRA LA TECLA AL DAW): ", "SAVED (DRAG THE KEY TO YOUR DAW): ") + inhale::upper (f.getFileName()), 6000);
    f.revealToUser();
}

void Rack::exportFile (HumProcessor::What what)
{
    if (! proc.hasChords()) return;
    auto start = HumProcessor::exportFolder();
    chooser = std::make_shared<juce::FileChooser> (T ("Exportar MIDI", "Export MIDI"), start.getChildFile ("hum.mid"), "*.mid");
    juce::Component::SafePointer<Rack> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe, what] (const juce::FileChooser& fc)
    {
        if (safe == nullptr || fc.getResult() == juce::File()) return;
        const auto f = safe->proc.writeMidiFile (what, fc.getResult().withFileExtension ("mid"));
        safe->message (f.existsAsFile() ? T ("EXPORTADO: ", "EXPORTED: ") + inhale::upper (f.getFileName())
                                         : T ("NO SE PUDO EXPORTAR", "COULD NOT EXPORT"));
    });
}

void Rack::loadFile()
{
    chooser = std::make_shared<juce::FileChooser> (T ("Elige un audio de tu voz", "Choose an audio file of your voice"),
                                                    juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.m4a;*.caf;*.ogg");
    juce::Component::SafePointer<Rack> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr || fc.getResult() == juce::File()) return;
        juce::String err;
        if (! safe->proc.loadAudioFile (fc.getResult(), &err)) safe->message (inhale::upper (err), 6000);
        safe->fitTime();
        safe->refreshAll();
    });
}

bool Rack::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (isAudioFile (f)) return true;
    return false;
}

void Rack::fileDragEnter (const juce::StringArray&, int, int)  { voiceView.dropHover = true; voiceView.repaint(); }
void Rack::fileDragExit (const juce::StringArray&)             { voiceView.dropHover = false; voiceView.repaint(); }

void Rack::filesDropped (const juce::StringArray& files, int, int)
{
    voiceView.dropHover = false;
    for (auto& f : files)
        if (isAudioFile (f))
        {
            juce::String err;
            if (! proc.loadAudioFile (juce::File (f), &err)) message (inhale::upper (err), 6000);
            else message (T ("ESCUCHANDO: ", "LISTENING TO: ") + inhale::upper (juce::File (f).getFileName()));
            break;
        }
    fitTime();
    refreshAll();
}

void Rack::about()
{
    juce::String msg;
    msg << "HUM " << JucePlugin_VersionString << "\n" << JucePlugin_Manufacturer << "\n\n"
        << T ("De la voz a los acordes: canta o tararea lo que tienes en la cabeza y HUM lo convierte en acordes MIDI "
              "(con bajo y melodía) en el género que elijas, con más de 1000 progresiones ganadoras para escoger. "
              "Arrastra el MIDI a tu DAW.\n\n"
              "Letra Jost (SIL Open Font License).",
              "From voice to chords: sing or hum what's in your head and HUM turns it into MIDI chords (with bass and "
              "melody) in the genre you pick, with more than 1000 winning progressions to choose from. "
              "Drag the MIDI into your DAW.\n\n"
              "Jost typeface (SIL Open Font License).");
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::NoIcon, T ("Acerca de HUM", "About HUM"), msg, "OK", this);
}
} // namespace hum::ui

// ===================================================================================== editor
HumEditor::HumEditor (HumProcessor& p)
    : AudioProcessorEditor (p), proc (p), rack (p)
{
    using namespace inhale::ui;
    setOpaque (true);
    addAndMakeVisible (rack);
    rack.onScale = [this] (float s) { applyScale (s); };

    float s = proc.uiScale > 0.0f ? proc.uiScale : 0.86f;
    if (proc.uiScale <= 0.0f)
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            s = juce::jmin (s, (d->userBounds.getHeight() - 90.0f) / (float) design::H);
    s = juce::jlimit (0.5f, 1.6f, s);

    setResizable (true, true);
    setResizeLimits (juce::roundToInt (design::W * 0.5f), juce::roundToInt (design::H * 0.5f),
                     juce::roundToInt (design::W * 1.6f), juce::roundToInt (design::H * 1.6f));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) design::W / (double) design::H);
    applyScale (s);
    startTimerHz (30);
}

HumEditor::~HumEditor()
{
    stopTimer();
}

void HumEditor::applyScale (float s)
{
    setSize (juce::roundToInt (inhale::ui::design::W * s), juce::roundToInt (inhale::ui::design::H * s));
}

void HumEditor::paint (juce::Graphics& g)
{
    g.fillAll (inhale::ui::col::bg);
}

void HumEditor::resized()
{
    const float s = (float) getWidth() / (float) inhale::ui::design::W;
    rack.setTransform (juce::AffineTransform::scale (s));
    rack.currentScale = s;
    proc.uiScale = s;
}

void HumEditor::timerCallback()
{
    rack.tick();
}
