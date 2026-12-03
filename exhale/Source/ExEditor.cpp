#include "ExEditor.h"
#include "I18n.h"
#include "Catalog.h"

namespace exhale::ui
{
using inhale::T;
using inhale::english;
using inhale::langVersion;
using inhale::Recorder;

namespace
{
    // ventanas de pantalla (coordenadas de diseño)
    const juce::Rectangle<int> takeRect    { 64, 86, 1152, 100 };
    const juce::Rectangle<int> throwRect   { 64, 222, 812, 96 };
    const juce::Rectangle<int> regionsRect { 904, 222, 312, 96 };
    const juce::Rectangle<int> descRect    { 722, 556, 512, 26 };

    Caption tr (const char* es, const char* en)  { return [es, en] { return T (es, en); }; }
    Caption fixed (const char* s)                { return [s] { return juce::String::fromUTF8 (s); }; }

    template <typename Fn>
    Labels labelsOf (int n, Fn fn)
    {
        return [n, fn] { juce::StringArray a; for (int i = 0; i < n; ++i) a.add (fn (i)); return a; };
    }

    Knob::Style bigKnob()
    {
        Knob::Style s;
        s.R = 36.0f; s.scaleR = 55.0f; s.scaleSize = 12.0f; s.lobes = 10; s.captionDy = 76.0f;
        return s;
    }

    Knob::Style smallKnob()
    {
        Knob::Style s;
        s.R = 31.0f; s.scaleR = 46.0f; s.scaleSize = 11.0f; s.lobes = 9; s.captionDy = 72.0f; s.captionSize = 12.5f;
        return s;
    }

    Selector::Style rotary (float r, float L, float w, float size, float captionDy, float boxW, float boxTop, float boxBottom,
                            float a0 = -150.0f, float a1 = 150.0f)
    {
        Selector::Style s;
        s.r = r; s.L = L; s.w = w; s.size = size; s.captionDy = captionDy;
        s.boxW = boxW; s.boxTop = boxTop; s.boxBottom = boxBottom; s.a0 = a0; s.a1 = a1;
        return s;
    }

    Selector::Style threeWay (float r, float spread, float L, float w, float captionDy, float boxW)
    {
        auto s = rotary (r, L, w, 11.5f, captionDy, boxW, r + 30.0f, captionDy + 16.0f, -spread, spread);
        s.three = true;
        return s;
    }

    // teclas de FAMILIA
    constexpr float famLeft = 458.0f, famRight = 1222.0f, famGap = 6.0f, famY = 346.0f, famH = 24.0f;
    float famKeyWidth()   { return (famRight - famLeft - famGap * (numFamilies - 1)) / numFamilies; }

    float famTextSize (int i)
    {
        // el mismo tamaño en los dos idiomas, para que la tecla no salte al cambiarlo
        const auto& n = catalog()[(size_t) i].name;
        float size = 10.5f;
        while (size > 8.5f && juce::jmax (textWidth (juce::String::fromUTF8 (n.es), size, 1.0f),
                                          textWidth (juce::String::fromUTF8 (n.en), size, 1.0f)) > famKeyWidth() - 8.0f)
            size -= 0.25f;
        return size;
    }

    juce::String knobCaption (const ExhaleProcessor& p, int k)
    {
        const auto f = p.currentFx();
        const auto n = knobName (f.family, f.effect, k);
        return n.isEmpty() ? juce::String::fromUTF8 ("\xe2\x80\x94") : n;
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
    g.fillAll (col::bg);
    panelUnit (g, { 0, 46, 1280, 284 }, true, true);
    panelUnit (g, { 0, 330, 400, 280 }, true, false);
    panelUnit (g, { 400, 330, 880, 280 }, false, true);
    panelUnit (g, { 0, 610, 560, 300 }, true, false);
    panelUnit (g, { 560, 610, 720, 300 }, false, true);

    label (g, T ("TOMA", "TAKE"), 72, 72, 1.0f, Anchor::start);
    label (g, "THROW", 72, 208, 1.0f, Anchor::start);
    label (g, T ("REGIONES", "REGIONS"), 912, 208, 1.0f, Anchor::start);

    for (auto r : { takeRect, throwRect, regionsRect, descRect })
        windowBack (g, r.toFloat());

    emblem (g, 220, 562, 7);
    const auto line = T ("EXHALE  ·  GENERADOR DE THROWS  ·  TG-1", "EXHALE  ·  THROW GENERATOR  ·  TG-1");
    float size = 11.0f;
    while (size > 8.5f && textWidth (line, size, 1.4f) > 250.0f) size -= 0.25f;
    text (g, line, 220, 586, size, col::ink, Anchor::middle, 1.4f, true, true);

    label (g, T ("AL DAW", "TO DAW"), 660, 652, 0.75f, Anchor::middle, 12.0f);
    const auto head = T ("AUTOMATIZACIÓN", "AUTOMATION");
    const float hw = textWidth (head, 12.0f, 1.8f) * 0.5f + 14.0f;
    label (g, head, 995, 652, 0.75f, Anchor::middle, 12.0f);
    g.setColour (col::ink.withAlpha (0.22f));
    g.fillRect (760.0f, 652.0f, 995.0f - hw - 760.0f, 1.0f);
    g.fillRect (995.0f + hw, 652.0f, 1230.0f - 995.0f - hw, 1.0f);
}

// ===================================================================================== rack
Rack::Rack (ExhaleProcessor& p)
    : proc (p),
      toolbar (p), takeView (p), throwView (p), regionList (p), descWindow (p),
      zoomOut (fixed ("\xe2\x88\x92"), 13.0f, 0.0f),
      zoomIn (fixed ("+"), 13.0f, 0.0f),
      fitKey (tr ("TODO", "FIT"), 10.0f, 1.2f),
      wrapKey ([this] { return proc.apvts.getRawParameterValue (pid::wrap)->load() > 0.5f ? T ("VUELTA", "WRAP") : T ("LINEAL", "LINEAR"); },
               10.5f, 1.4f),
      fullKey (tr ("PISTA COMPLETA", "FULL TRACK"), 10.5f, 1.4f, true),
      dragKey (tr ("ARRASTRA AL DAW", "DRAG TO DAW"), 10.5f, 1.4f, true),
      rec (fixed ("REC"), 34.0f),
      listen (tr ("ESCUCHAR", "LISTEN"), 34.0f),
      tail (p.apvts, pid::tail, tr ("COLA", "TAIL"), [] {
          Knob::Style s;
          s.R = 58.0f; s.scaleR = 82.0f; s.scaleSize = 13.5f; s.lobes = 12; s.captionDy = 78.0f;
          for (int i = 0; i < numTails; ++i) s.scale.add (tailLabel (i, true));
          s.scaleMedium = true;
          s.scaleTitle = tr ("COMPASES", "BARS");
          s.scaleTitleDy = -97.0f;
          s.a0 = -120.0f; s.a1 = 120.0f;
          return s; }()),
      effect (p.apvts, pid::effect, labelsOf (8, [&p] (int i) { return effectName (p.currentFx().family, i); }),
              tr ("EFECTO", "EFFECT"), rotary (78, 88, 27, 11.5f, 110, 340, 110, 124)),
      pattern (p.apvts, pid::pattern, labelsOf (numPatterns, [] (int i) { return patternName (i); }), tr ("PATRÓN", "PATTERN"),
               rotary (84, 92, 28, 12, 130, 300, 110, 140)),
      space (p.apvts, pid::space, labelsOf (numSpaces, [] (int i) { return spaceName (i); }), tr ("ESPACIO", "SPACE"),
             threeWay (68, 42, 88, 26, 80, 280)),
      withVoice (p.apvts, pid::withVoice, tr ("CON VOZ", "WITH VOICE"), tr ("SOLO EFECTO", "EFFECT ONLY")),
      fadeIn (p.apvts, pid::fadeIn, tr ("ENTRADA", "FADE IN"), smallKnob()),
      fadeOut (p.apvts, pid::fadeOut, tr ("SALIDA", "FADE OUT"), smallKnob()),
      duck (p.apvts, pid::duck, fixed ("DUCK"), smallKnob()),
      mix (p.apvts, pid::mix, tr ("MEZCLA", "MIX"), smallKnob())
{
    setSize (design::W, design::H);
    background.setBounds (getLocalBounds());
    background.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (background);

    // ---- pantallas
    takeView.setBounds (takeRect);
    throwView.setBounds (throwRect);
    regionList.setBounds (regionsRect);
    descWindow.setBounds (descRect);
    descWindow.setInterceptsMouseClicks (false, false);
    for (auto* c : std::initializer_list<juce::Component*> { &takeView, &throwView, &regionList, &descWindow })
        addAndMakeVisible (c);
    takeView.onMessage = [this] (const juce::String& m) { message (m, 5000); };
    throwView.onDragOut = [this] { dragOut (&throwView, false); };
    throwView.onEmptyClick = [this]
    {
        message (proc.getTake() == nullptr ? T ("PRIMERO GRABA O CARGA UNA TOMA", "RECORD OR LOAD A TAKE FIRST")
                                           : proc.getSlots().empty() ? T ("ARRASTRA SOBRE LA VOZ PARA MARCAR UNA REGIÓN", "DRAG OVER THE VOICE TO MARK A REGION")
                                                                     : T ("CREANDO EL THROW…", "BUILDING THE THROW…"));
    };

    // ---- teclas
    zoomOut.setBounds (1110, 59, 30, 22);
    zoomIn.setBounds (1142, 59, 30, 22);
    fitKey.setBounds (1174, 59, 42, 22);
    wrapKey.setBounds (426, 195, 110, 22);
    fullKey.setBounds (546, 195, 160, 22);
    dragKey.setBounds (716, 195, 160, 22);
    for (auto* k : { &zoomOut, &zoomIn, &fitKey, &wrapKey, &fullKey, &dragKey }) addAndMakeVisible (k);
    zoomOut.onClick = [this] { takeView.zoom (0.5); };
    zoomIn.onClick  = [this] { takeView.zoom (2.0); };
    fitKey.onClick  = [this] { takeView.fit(); };
    auto hasTake = [this] { return proc.getTake() != nullptr; };
    zoomOut.isEnabledFn = zoomIn.isEnabledFn = fitKey.isEnabledFn = fullKey.isEnabledFn = hasTake;
    wrapKey.isLitFn = [this] { return proc.apvts.getRawParameterValue (pid::wrap)->load() > 0.5f; };
    wrapKey.onClick = [this]
    {
        if (auto* prm = proc.apvts.getParameter (pid::wrap))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->getValue() > 0.5f ? 0.0f : 1.0f);
            prm->endChangeGesture();
        }
        wrapKey.repaint();
        takeView.repaint();
    };
    fullKey.onDragOut = [this] { dragOut (&fullKey, true); };
    fullKey.onClick = [this] { saveAndReveal (true); };
    dragKey.isEnabledFn = [this] { return proc.getRender (proc.getFocus()) != nullptr; };
    dragKey.onDragOut = [this] { dragOut (&dragKey, false); };
    dragKey.onClick = [this] { saveAndReveal (false); };

    // ---- REC · COLA · ESCUCHAR
    rec.lampDy = listen.lampDy = -62.0f;
    rec.captionDy = listen.captionDy = 78.0f;
    rec.symbol = [] { return 0; };
    rec.lamp = [this]
    {
        const auto ms = juce::Time::getMillisecondCounter();
        if (proc.isRecording()) return (ms / 400) % 2 == 0 ? 1.0f : 0.35f;
        if (proc.isArmed()) return (ms / 700) % 2 == 0 ? 0.8f : 0.0f;
        return 0.0f;
    };
    rec.onClick = [this] { proc.toggleRecord(); takeView.fit(); };
    listen.symbol = [this] { return proc.isListening() ? 2 : 1; };
    listen.lamp = [this] { return proc.isListening() ? 1.0f : 0.0f; };
    listen.onClick = [this]
    {
        if (proc.getRender (proc.getFocus()) == nullptr && ! proc.isListening())
        {
            throwView.onEmptyClick();
            return;
        }
        proc.toggleListen();
    };
    rec.place (86, 450);
    tail.place (220, 450);
    listen.place (348, 450);

    // ---- EFECTO · 4 perillas del efecto
    effect.place (566, 478);
    effect.onChoose = [this] (int i) { proc.chooseEffect (proc.currentFx().family, i); };
    for (int i = 0; i < 4; ++i)
    {
        fxKnobs[i] = std::make_unique<Knob> (p.apvts, pid::knobs[i], [this, i] { return knobCaption (proc, i); }, bigKnob());
        fxKnobs[i]->place (788.0f + 130.0f * (float) i, 462.0f);
    }

    // ---- PATRÓN · ESPACIO
    pattern.place (180, 750);
    space.place (430, 800);

    // ---- CON VOZ · ENTRADA · SALIDA · DUCK · MEZCLA
    withVoice.place (660, 766);
    withVoice.forcedOn = [this] { return proc.currentFx().insert(); };
    fadeIn.place (815, 768);
    fadeOut.place (935, 768);
    duck.place (1055, 768);
    mix.place (1175, 768);

    for (auto* c : std::initializer_list<juce::Component*> { &rec, &tail, &listen, &effect, &pattern, &space, &withVoice,
                                                             &fadeIn, &fadeOut, &duck, &mix })
        addAndMakeVisible (c);
    for (auto& k : fxKnobs) addAndMakeVisible (*k);

    // ---- FAMILIA (encima del selector de efecto, que llega un poco a su altura)
    for (int i = 0; i < numFamilies; ++i)
    {
        auto k = std::make_unique<KeyButton> ([i] { return familyName (i); }, famTextSize (i), 1.0f);
        const float kw = famKeyWidth();
        k->setBounds (juce::Rectangle<float> (famLeft + (float) i * (kw + famGap), famY, kw + 1.5f, famH + 2.0f).toNearestInt());
        k->isLitFn = [this, i] { return proc.currentFx().family == i; };
        k->onClick = [this, i] { if (proc.currentFx().family != i) proc.chooseEffect (i, 0); };
        addAndMakeVisible (*k);
        familyKeys.push_back (std::move (k));
    }

    toolbar.setBounds (0, 0, design::W, 46);
    addAndMakeVisible (toolbar);
    toolbar.onLoadFile = [this] { loadFile(); };
    toolbar.onExport = [this] { exportFile (false); };
    toolbar.onExportFull = [this] { exportFile (true); };
    toolbar.onOpenExportFolder = [] { auto f = ExhaleProcessor::exportFolder(); f.createDirectory(); f.startAsProcess(); };
    toolbar.onClearTake = [this] { proc.clearTake(); takeView.fit(); };
    toolbar.onAbout = [this] { about(); };
    toolbar.onScale = [this] (float s) { if (onScale) onScale (s); };
    toolbar.currentScale = [this] { return currentScale; };
}

void Rack::tick()
{
    toolbar.tick();
    const auto fx = proc.currentFx();
    const bool insert = fx.insert();
    const int lv = langVersion();
    const bool langChanged = lv != lastLang;
    const bool fxChanged = fx != lastFx;
    const bool familyChanged = fx.family != lastFx.family || fx.effect != lastFx.effect;

    tail.setDim (insert);
    duck.setDim (insert);
    pattern.setDim (! fx::info (fx.family, fx.effect).usesPattern);
    for (int i = 0; i < 4; ++i) fxKnobs[i]->setDim (knobName (fx.family, fx.effect, i).isEmpty());

    if (langChanged)
    {
        lastLang = lv;
        updateTooltips();
        repaint();
    }

    const auto t = proc.getTake();
    const int recState = (int) proc.getRecorder().state();
    const bool recActive = recState == Recorder::armed || recState == Recorder::recording;
    const bool rendering = proc.isRendering(), listening = proc.isListening();
    const bool wrap = proc.apvts.getRawParameterValue (pid::wrap)->load() > 0.5f;
    const double bpm = proc.getBpm();

    std::vector<std::pair<juce::int64, juce::int64>> bounds;
    for (auto& s : proc.getSlots()) bounds.emplace_back (s.region.start, s.region.end);
    const int focus = proc.getFocus(), count = (int) bounds.size();
    const bool regionsChanged = bounds != lastBounds || focus != lastFocus || count != lastCount;
    const bool takeChanged = t != lastTake;
    const bool renderChanged = proc.getRenderVersion() != lastRenderVersion || rendering != lastRendering;
    const bool bpmChanged = std::abs (bpm - lastBpm) > 1e-6;

    if (recActive || recState != lastRecState || takeChanged || regionsChanged || fxChanged || renderChanged
        || listening || listening != lastListening || wrap != lastWrap || bpmChanged)
        takeView.repaint();
    if (listening || listening != lastListening || renderChanged || takeChanged || regionsChanged || fxChanged || bpmChanged)
        throwView.repaint();
    if (regionsChanged || fxChanged || takeChanged)
        regionList.repaint();
    if (familyChanged)
    {
        descWindow.repaint();
        effect.repaint();
        for (auto& k : familyKeys) k->repaint();
        for (auto& k : fxKnobs) k->repaint();
    }
    if (insert != lastFx.insert() || fxChanged) withVoice.repaint();
    if (recActive || recState != lastRecState)
        rec.repaint();
    if (listening != lastListening)
        listen.repaint();
    if (wrap != lastWrap) wrapKey.repaint();
    if (takeChanged || renderChanged || regionsChanged)
        for (auto* k : { &zoomOut, &zoomIn, &fitKey, &fullKey, &dragKey }) k->repaint();
    if (takeChanged) takeView.fit();

    lastFx = fx;
    lastTake = t;
    lastBounds = std::move (bounds);
    lastFocus = focus;
    lastCount = count;
    lastRenderVersion = proc.getRenderVersion();
    lastRendering = rendering;
    lastListening = listening;
    lastRecState = recState;
    lastWrap = wrap;
    lastBpm = bpm;
}

void Rack::updateTooltips()
{
    zoomOut.setTooltip (T ("Alejar", "Zoom out"));
    zoomIn.setTooltip (T ("Acercar", "Zoom in"));
    fitKey.setTooltip (T ("Ver toda la toma", "Show the whole take"));
    wrapKey.setTooltip (T ("VUELTA: la cola que pasa del final de la toma vuelve a sonar al principio (como en un loop). LINEAL: sigue de largo.",
                           "WRAP: a tail running past the end of the take comes back in at the start (like a loop). LINEAR: it just runs on."));
    fullKey.setTooltip (T ("Arrastra la voz con todas las regiones a una pista del DAW (clic = guardarla y mostrar el archivo)",
                           "Drag the vocal with every region onto a DAW track (click = save it and show the file)"));
    dragKey.setTooltip (T ("Arrastra el throw de la región elegida a una pista del DAW (clic = guardarlo y mostrar el archivo)",
                           "Drag the selected region's throw onto a DAW track (click = save it and show the file)"));
    throwView.setTooltip (T ("Clic = escuchar  ·  arrastrar = llevar al DAW", "Click = listen  ·  drag = take it to your DAW"));
    takeView.setTooltip (T ("Arrastra sobre la voz para marcar una región (hasta 8)  ·  doble clic = la palabra entera  ·  clic derecho = más",
                            "Drag over the voice to mark a region (up to 8)  ·  double-click = the whole word  ·  right-click = more"));
    regionList.setTooltip (T ("Clic = elegir la región  ·  clic derecho = quitarla", "Click = select the region  ·  right-click = remove it"));
    rec.setTooltip (T ("Graba la voz: pulsa REC y dale play al DAW (vuelve a pulsar para terminar)",
                       "Record the vocal: press REC and play your DAW (press again to stop)"));
    listen.setTooltip (T ("Escucha la región con su efecto, en su contexto", "Hear the region with its effect, in context"));
    tail.setTooltip (T ("Cuánto puede durar la cola del efecto, en compases", "How long the effect's tail may run, in bars"));
    pattern.setTooltip (T ("Ritmo de los ecos, el trémolo, el rebote y el glitch", "Rhythm for echoes, tremolo, bounce and glitch"));
    space.setTooltip (T ("MONO, ANCHO o PING-PONG entre los lados", "MONO, WIDE or PING-PONG between the sides"));
    withVoice.setTooltip (T ("Qué se arrastra al DAW: solo el efecto o la región con su efecto (las inserciones siempre llevan la voz)",
                             "What you drag into your DAW: just the effect or the region with it (inserts always carry the voice)"));
    fadeIn.setTooltip (T ("Rampa de entrada del efecto al empezar la región", "Effect ramp-in at the start of the region"));
    fadeOut.setTooltip (T ("Rampa de salida del efecto al acabar la región", "Effect ramp-out at the end of the region"));
    duck.setTooltip (T ("Baja la cola mientras sigue cantando la voz", "Ducks the tail while the vocal keeps going"));
    mix.setTooltip (T ("Volumen del efecto", "Effect level"));
    for (int i = 0; i < numFamilies; ++i)
    {
        const auto& b = catalog()[(size_t) i].blurb;
        familyKeys[(size_t) i]->setTooltip (b.empty() ? juce::String() : juce::String::fromUTF8 (english() && b.en != nullptr ? b.en : b.es));
    }
}

void Rack::dragOut (juce::Component* sourceComp, bool fullTrack)
{
    const auto f = fullTrack ? proc.writeFullTrackFile() : proc.writeRegionFile (proc.getFocus());
    if (! f.existsAsFile())
    {
        message (fullTrack ? T ("NO HAY TOMA PARA ARRASTRAR", "NO TAKE TO DRAG") : T ("NO HAY THROW PARA ARRASTRAR", "NO THROW TO DRAG"));
        return;
    }
    message (T ("SUÉLTALO EN UNA PISTA: ", "DROP IT ON A TRACK: ") + inhale::upper (f.getFileName()));
    if (! juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, sourceComp))
        f.revealToUser();
}

void Rack::saveAndReveal (bool fullTrack)
{
    const auto f = fullTrack ? proc.writeFullTrackFile() : proc.writeRegionFile (proc.getFocus());
    if (! f.existsAsFile())
    {
        message (fullTrack ? T ("NO HAY TOMA TODAVÍA", "NO TAKE YET") : T ("NO HAY THROW TODAVÍA", "NO THROW YET"));
        return;
    }
    message (T ("GUARDADO: ", "SAVED: ") + inhale::upper (f.getFileName()), 6000);
    f.revealToUser();
}

void Rack::exportFile (bool fullTrack)
{
    if (fullTrack ? proc.getTake() == nullptr : proc.getRender (proc.getFocus()) == nullptr) return;
    auto start = ExhaleProcessor::exportFolder();
    start.createDirectory();
    chooser = std::make_shared<juce::FileChooser> (fullTrack ? T ("Exportar la pista completa", "Export the full track")
                                                             : T ("Exportar el throw", "Export the throw"),
                                                   start.getChildFile (fullTrack ? "exhale.wav" : "throw.wav"), "*.wav");
    juce::Component::SafePointer<Rack> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe, fullTrack] (const juce::FileChooser& fc)
    {
        if (safe == nullptr || fc.getResult() == juce::File()) return;
        const auto target = fc.getResult().withFileExtension ("wav");
        const auto f = fullTrack ? safe->proc.writeFullTrackFile (target) : safe->proc.writeRegionFile (safe->proc.getFocus(), target);
        safe->message (f.existsAsFile() ? T ("EXPORTADO: ", "EXPORTED: ") + inhale::upper (f.getFileName())
                                        : T ("NO SE PUDO EXPORTAR", "COULD NOT EXPORT"));
    });
}

void Rack::loadFile()
{
    chooser = std::make_shared<juce::FileChooser> (T ("Elige un archivo de audio", "Choose an audio file"),
                                                    juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.m4a;*.caf");
    juce::Component::SafePointer<Rack> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr || fc.getResult() == juce::File()) return;
        juce::String err;
        if (! safe->proc.loadAudioFile (fc.getResult(), &err)) safe->message (inhale::upper (err), 6000);
        safe->takeView.fit();
    });
}

void Rack::about()
{
    juce::String msg;
    msg << "EXHALE " << JucePlugin_VersionString << "\n" << JucePlugin_Manufacturer << "\n\n"
        << T ("Pone efectos momentáneos (throws) en palabras sueltas de una toma: marca hasta 8 regiones, elige el efecto de "
              "cada una entre 72 y arrástralo a tu DAW, o déjalo sonar en su lugar con IN.\n\n"
              "Letra Jost (SIL Open Font License).",
              "Puts momentary effects (throws) on single words of a take: mark up to 8 regions, pick each one's effect out of 72 "
              "and drag it into your DAW, or let it play in place with IN.\n\n"
              "Jost typeface (SIL Open Font License).");
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::NoIcon, T ("Acerca de EXHALE", "About EXHALE"), msg, "OK", this);
}
} // namespace exhale::ui

// ===================================================================================== editor
ExhaleEditor::ExhaleEditor (ExhaleProcessor& p)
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

ExhaleEditor::~ExhaleEditor()
{
    stopTimer();
}

void ExhaleEditor::applyScale (float s)
{
    setSize (juce::roundToInt (inhale::ui::design::W * s), juce::roundToInt (inhale::ui::design::H * s));
}

void ExhaleEditor::paint (juce::Graphics& g)
{
    g.fillAll (inhale::ui::col::bg);
}

void ExhaleEditor::resized()
{
    const float s = (float) getWidth() / (float) inhale::ui::design::W;
    rack.setTransform (juce::AffineTransform::scale (s));
    rack.currentScale = s;
    proc.uiScale = s;
}

void ExhaleEditor::timerCallback()
{
    rack.tick();
}
