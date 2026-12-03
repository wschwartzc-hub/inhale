#include "PluginEditor.h"
#include "I18n.h"

namespace inhale::ui
{
namespace
{
    // ventanas de pantalla (coordenadas de diseño)
    const juce::Rectangle<int> takeRect  { 64, 86, 1152, 100 };
    const juce::Rectangle<int> swellRect { 64, 222, 812, 96 };
    const juce::Rectangle<int> stepsRect { 904, 222, 312, 96 };
    const juce::Rectangle<int> descRect  { 712, 540, 498, 26 };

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
        s.R = 31.0f; s.scaleR = 46.0f; s.scaleSize = 11.0f; s.lobes = 9; s.captionDy = 120.0f; s.captionSize = 12.5f;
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
    label (g, "SWELL", 72, 208, 1.0f, Anchor::start);
    label (g, T ("RITMO", "RHYTHM"), 912, 208, 1.0f, Anchor::start);

    for (auto r : { takeRect, swellRect, stepsRect, descRect })
        windowBack (g, r.toFloat());

    emblem (g, 220, 562, 7);
    const auto line = T ("INHALE  ·  GENERADOR DE SWELL  ·  SG-1", "INHALE  ·  SWELL GENERATOR  ·  SG-1");
    float size = 11.0f;
    while (size > 8.5f && textWidth (line, size, 1.4f) > 250.0f) size -= 0.25f;
    text (g, line, 220, 586, size, col::ink, Anchor::middle, 1.4f, true, true);
}

// ===================================================================================== rack
Rack::Rack (InhaleProcessor& p)
    : proc (p),
      toolbar (p), takeDisplay (p), swellDisplay (p), stepsDisplay (p), descWindow (p),
      zoomOut (fixed ("\xe2\x88\x92"), 13.0f, 0.0f),
      zoomIn (fixed ("+"), 13.0f, 0.0f),
      fitKey (tr ("TODO", "FIT"), 10.0f, 1.2f),
      dragKey (tr ("ARRASTRA AL DAW", "DRAG TO DAW"), 10.5f, 1.4f, true),
      rec (fixed ("REC"), 34.0f),
      listen (tr ("ESCUCHAR", "LISTEN"), 34.0f),
      length (p.apvts, pid::length, tr ("DURACIÓN", "LENGTH"), [] {
          Knob::Style s;
          s.R = 58.0f; s.scaleR = 82.0f; s.scaleSize = 13.5f; s.lobes = 12; s.captionDy = 78.0f;
          for (int i = 0; i < numLengths; ++i) s.scale.add (lengthLabel (i));
          s.scaleMedium = true;
          s.scaleTitle = tr ("COMPASES", "BARS");
          s.scaleTitleDy = -97.0f;
          return s; }()),
      size (p.apvts, pid::size, tr ("TAMAÑO", "SIZE"), bigKnob()),
      tone (p.apvts, pid::tone, tr ("TONO", "TONE"), bigKnob()),
      rate (p.apvts, pid::rate, tr ("VELOCIDAD", "RATE"), bigKnob()),
      width (p.apvts, pid::width, tr ("ANCHO", "WIDTH"), bigKnob()),
      roll (p.apvts, pid::roll, tr ("REDOBLE", "ROLL"), smallKnob()),
      pitch (p.apvts, pid::pitch, tr ("AFINACIÓN", "PITCH"), [] {
          auto s = smallKnob();
          s.scale = { juce::String::fromUTF8 ("\xe2\x88\x92" "12"), juce::String::fromUTF8 ("\xe2\x88\x92" "6"), "0", "+6", "+12" };
          return s; }()),
      gate (p.apvts, pid::gate, fixed ("GATE"), smallKnob()),
      mode (p.apvts, pid::mode, labelsOf (numModes, [] (int i) { return modeName (i); }), tr ("MODO", "MODE"),
            rotary (84, 92, 28, 12, 108, 340, 110, 124)),
      pattern (p.apvts, pid::pattern, labelsOf (numPatterns, [] (int i) { return patternName (i); }), tr ("PATRÓN", "PATTERN"),
               rotary (84, 92, 28, 12, 130, 300, 110, 140)),
      space (p.apvts, pid::space, labelsOf (numSpaces, [] (int i) { return spaceName (i); }), tr ("ESPACIO", "SPACE"),
             threeWay (68, 42, 88, 26, 80, 280)),
      source (p.apvts, pid::source, labelsOf (numSources, [] (int i) { return sourceName (i); }), tr ("FUENTE", "SOURCE"),
              threeWay (60, 38, 76, 24, 48, 200)),
      slice (p.apvts, pid::slice, labelsOf (numSlices, [] (int i) { return sliceLabel (i); }), tr ("CORTE", "SLICE"),
             rotary (62, 80, 26, 13, 120, 200, 80, 134, -100, 100)),
      stutter (p.apvts, pid::stutter, fixed ("STUTTER"), tr ("APAGADO", "OFF"))
{
    setSize (design::W, design::H);
    background.setBounds (getLocalBounds());
    background.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (background);

    takeDisplay.setBounds (takeRect);
    swellDisplay.setBounds (swellRect);
    stepsDisplay.setBounds (stepsRect);
    descWindow.setBounds (descRect);
    descWindow.setInterceptsMouseClicks (false, false);
    for (auto* c : std::initializer_list<juce::Component*> { &takeDisplay, &swellDisplay, &stepsDisplay, &descWindow })
        addAndMakeVisible (c);

    zoomOut.setBounds (1110, 59, 30, 22);
    zoomIn.setBounds (1142, 59, 30, 22);
    fitKey.setBounds (1174, 59, 42, 22);
    dragKey.setBounds (716, 195, 160, 22);
    for (auto* k : { &zoomOut, &zoomIn, &fitKey, &dragKey }) addAndMakeVisible (k);
    zoomOut.onClick = [this] { takeDisplay.zoom (0.5); };
    zoomIn.onClick  = [this] { takeDisplay.zoom (2.0); };
    fitKey.onClick  = [this] { takeDisplay.fit(); };
    auto hasTake = [this] { return proc.getTake() != nullptr; };
    zoomOut.isEnabledFn = zoomIn.isEnabledFn = fitKey.isEnabledFn = hasTake;
    dragKey.isEnabledFn = [this] { return proc.getFocusSwell() != nullptr; };
    dragKey.onDragOut = [this] { dragSwellOut (&dragKey); };
    dragKey.onClick = [this] { saveSwellAndReveal(); };
    swellDisplay.onDragOut = [this] { dragSwellOut (&swellDisplay); };
    takeDisplay.onError = [this] (const juce::String& e) { toolbar.showMessage (inhale::upper (e), 6000); };


    // REC · LENGTH · LISTEN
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
    rec.onClick = [this] { proc.toggleRecord(); takeDisplay.fit(); };
    listen.symbol = [this] { return proc.isListening() ? 2 : 1; };
    listen.lamp = [this] { return proc.isListening() ? 1.0f : 0.0f; };
    listen.onClick = [this]
    {
        if (proc.getFocusSwell() == nullptr)
            toolbar.showMessage (proc.getTake() == nullptr ? T ("PRIMERO GRABA O CARGA UNA TOMA", "RECORD OR LOAD A TAKE FIRST")
                                                           : T ("ELIGE UNA PALABRA EN LA TOMA", "PICK A WORD IN THE TAKE"));
        proc.toggleListen();
    };
    rec.place (86, 450);
    length.place (220, 450);
    listen.place (348, 450);

    // MODE · SIZE · TONE · RATE · WIDTH
    mode.place (560, 460);
    size.place (775, 440);
    tone.place (900, 440);
    rate.place (1025, 440);
    width.place (1150, 440);

    // RHYTHM
    pattern.place (180, 750);
    space.place (430, 800);

    // STUTTER
    stutter.place (664, 678);
    source.place (664, 832);
    slice.place (840, 760);
    roll.place (990, 760);
    pitch.place (1095, 760);
    gate.place (1200, 760);

    for (auto* c : std::initializer_list<juce::Component*> { &rec, &length, &listen, &mode, &size, &tone, &rate, &width,
                                                             &pattern, &space, &stutter, &source, &slice, &roll, &pitch, &gate })
        addAndMakeVisible (c);

    toolbar.setBounds (0, 0, design::W, 46);
    addAndMakeVisible (toolbar);
    toolbar.onLoadFile = [this] { loadFile(); };
    toolbar.onExport = [this] { exportSwell(); };
    toolbar.onOpenSwellFolder = [] { auto f = InhaleProcessor::swellFolder(); f.createDirectory(); f.startAsProcess(); };
    toolbar.onClearTake = [this] { proc.clearTake(); takeDisplay.fit(); };
    toolbar.onAbout = [this] { about(); };
    toolbar.onScale = [this] (float s) { if (onScale) onScale (s); };
    toolbar.currentScale = [this] { return currentScale; };
}

void Rack::tick()
{
    toolbar.tick();
    const auto s = proc.currentSettings();
    const int lv = langVersion();
    const bool langChanged = lv != lastLang;

    rate.setDim (! modeUsesRate (s.mode));
    width.setDim (s.space == spaceMono);
    if (langChanged)
    {
        lastLang = lv;
        rate.setTooltip (rateMeaning (s.mode));
        updateTooltips();
        repaint();
    }
    if (s.mode != lastSettings.mode) rate.setTooltip (rateMeaning (s.mode));

    const auto t = proc.getTake();
    const int recState = (int) proc.getRecorder().state();
    const bool recActive = recState == Recorder::armed || recState == Recorder::recording;
    const bool rendering = proc.isRendering(), listening = proc.isListening();
    const bool settingsChanged = ! (s == lastSettings);
    const bool takeChanged = t != lastTake || proc.getSelection() != lastSelection || proc.getFocusWord() != lastFocus;
    const bool renderChanged = proc.getRenderVersion() != lastRenderVersion || rendering != lastRendering;

    if (recActive || recState != lastRecState || takeChanged || settingsChanged || langChanged)
        takeDisplay.repaint();
    if (listening || listening != lastListening || renderChanged || takeChanged || settingsChanged || langChanged)
        swellDisplay.repaint();
    if (settingsChanged || langChanged || proc.getUserMask (0) != lastUserL || proc.getUserMask (1) != lastUserR)
        stepsDisplay.repaint();
    if (s.mode != lastSettings.mode || langChanged)
        descWindow.repaint();
    if (recActive || recState != lastRecState)
        rec.repaint();
    if (listening != lastListening)
        listen.repaint();
    if (takeChanged || renderChanged)
    {
        dragKey.repaint();
        for (auto* k : { &zoomOut, &zoomIn, &fitKey }) k->repaint();
    }
    if (t != lastTake) takeDisplay.fit();

    lastSettings = s;
    lastTake = t;
    lastSelection = proc.getSelection();
    lastFocus = proc.getFocusWord();
    lastRenderVersion = proc.getRenderVersion();
    lastRendering = rendering;
    lastListening = listening;
    lastRecState = recState;
    lastUserL = proc.getUserMask (0);
    lastUserR = proc.getUserMask (1);
}

void Rack::updateTooltips()
{
    zoomOut.setTooltip (T ("Alejar", "Zoom out"));
    zoomIn.setTooltip (T ("Acercar", "Zoom in"));
    fitKey.setTooltip (T ("Ver toda la toma", "Show the whole take"));
    dragKey.setTooltip (T ("Arrastra el swell a una pista del DAW (clic = guardarlo y mostrar el archivo)",
                           "Drag the swell onto a DAW track (click = save it and show the file)"));
    swellDisplay.setTooltip (T ("Clic = escuchar  ·  arrastrar = llevar al DAW", "Click = listen  ·  drag = take it to your DAW"));
    rec.setTooltip (T ("Graba la voz: pulsa REC y dale play al DAW (vuelve a pulsar para terminar)",
                       "Record the vocal: press REC and play your DAW (press again to stop)"));
    listen.setTooltip (T ("Escucha el swell entrando en la palabra", "Hear the swell leading into the word"));
    stepsDisplay.setTooltip (T ("Clic en los pasos = patrón PROPIO", "Click the steps = USER pattern"));
}

void Rack::dragSwellOut (juce::Component* sourceComp)
{
    const auto f = proc.writeSwellFile();
    if (! f.existsAsFile())
    {
        toolbar.showMessage (T ("NO HAY SWELL PARA ARRASTRAR", "NO SWELL TO DRAG"));
        return;
    }
    toolbar.showMessage (T ("SUÉLTALO EN UNA PISTA: ", "DROP IT ON A TRACK: ") + inhale::upper (f.getFileName()));
    if (! juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, sourceComp))
        f.revealToUser();
}

void Rack::saveSwellAndReveal()
{
    const auto f = proc.writeSwellFile();
    if (! f.existsAsFile())
    {
        toolbar.showMessage (T ("NO HAY SWELL TODAVÍA", "NO SWELL YET"));
        return;
    }
    toolbar.showMessage (T ("GUARDADO: ", "SAVED: ") + inhale::upper (f.getFileName()), 6000);
    f.revealToUser();
}

void Rack::exportSwell()
{
    if (proc.getFocusSwell() == nullptr) return;
    auto start = InhaleProcessor::swellFolder();
    start.createDirectory();
    chooser = std::make_shared<juce::FileChooser> (T ("Exportar el swell", "Export the swell"), start.getChildFile ("swell.wav"), "*.wav");
    juce::Component::SafePointer<Rack> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr || fc.getResult() == juce::File()) return;
        const auto f = safe->proc.writeSwellFile (fc.getResult().withFileExtension ("wav"));
        safe->toolbar.showMessage (f.existsAsFile() ? T ("EXPORTADO: ", "EXPORTED: ") + inhale::upper (f.getFileName())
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
        if (! safe->proc.loadAudioFile (fc.getResult(), &err)) safe->toolbar.showMessage (inhale::upper (err), 6000);
        safe->takeDisplay.fit();
    });
}

void Rack::about()
{
    juce::String msg;
    msg << "INHALE " << JucePlugin_VersionString << "\n" << JucePlugin_Manufacturer << "\n\n"
        << T ("Crea el swell que entra antes de cada palabra: graba la voz, elige las palabras y el swell suena en su lugar.\n\n"
              "Letra Jost (SIL Open Font License).",
              "Builds the swell that leads into every word: record the vocal, pick the words and the swell plays in place.\n\n"
              "Jost typeface (SIL Open Font License).");
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::NoIcon, T ("Acerca de INHALE", "About INHALE"), msg, "OK", this);
}
} // namespace inhale::ui

// ===================================================================================== editor
InhaleEditor::InhaleEditor (InhaleProcessor& p)
    : AudioProcessorEditor (p), proc (p), rack (p)
{
    setOpaque (true);
    addAndMakeVisible (rack);
    rack.onScale = [this] (float s) { applyScale (s); };

    float s = proc.uiScale > 0.0f ? proc.uiScale : 0.86f;
    if (proc.uiScale <= 0.0f)
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            s = juce::jmin (s, (d->userBounds.getHeight() - 90.0f) / (float) inhale::ui::design::H);
    s = juce::jlimit (0.5f, 1.6f, s);

    setResizable (true, true);
    setResizeLimits (juce::roundToInt (inhale::ui::design::W * 0.5f), juce::roundToInt (inhale::ui::design::H * 0.5f),
                     juce::roundToInt (inhale::ui::design::W * 1.6f), juce::roundToInt (inhale::ui::design::H * 1.6f));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) inhale::ui::design::W / (double) inhale::ui::design::H);
    applyScale (s);
    startTimerHz (30);
}

InhaleEditor::~InhaleEditor()
{
    stopTimer();
}

void InhaleEditor::applyScale (float s)
{
    setSize (juce::roundToInt (inhale::ui::design::W * s), juce::roundToInt (inhale::ui::design::H * s));
}

void InhaleEditor::paint (juce::Graphics& g)
{
    g.fillAll (inhale::ui::col::bg);
}

void InhaleEditor::resized()
{
    const float s = (float) getWidth() / (float) inhale::ui::design::W;
    rack.setTransform (juce::AffineTransform::scale (s));
    rack.currentScale = s;
    proc.uiScale = s;
}

void InhaleEditor::timerCallback()
{
    rack.tick();
}
