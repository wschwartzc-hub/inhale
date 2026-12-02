#!/usr/bin/env python3
"""Genera los textos de los instaladores a partir de product.env, legal/EULA*.md y las licencias
de terceros, en español e inglés.

  <out>/mac/   recursos del instalador de macOS: es.lproj/ y en.lproj/ (bienvenida, licencia,
               léeme, final, Localizable.strings), fondos, distribution.xml, uninstall.command
  <out>/win/   textos del instalador de Windows: licencias y "cómo empezar" (UTF-8 con BOM)
  <out>/Licencias.txt   licencia completa (español + inglés) y avisos de terceros, en texto plano

Uso:
  python3 installer/make_resources.py --juce RUTA_A_JUCE --out CARPETA [--version 0.1.0]
"""
import argparse, datetime, html, os, re, shutil, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEMPLATES = os.path.join(ROOT, "installer", "templates")


def read_env(path):
    env = {}
    with open(path, encoding="utf-8") as f:
        for line in f:
            if line.lstrip().startswith("#"):
                continue
            m = re.match(r'^([A-Z_]+)="?(.*?)"?\s*$', line.strip())
            if m:
                env[m.group(1)] = m.group(2)
    return env


def project_version():
    with open(os.path.join(ROOT, "CMakeLists.txt"), encoding="utf-8") as f:
        m = re.search(r"project\(\s*Inhale\s+VERSION\s+([0-9.]+)", f.read())
    return m.group(1) if m else "0.1.0"


def fill(text, v):
    return re.sub(r"\{\{([A-Z_]+)\}\}", lambda m: v.get(m.group(1), ""), text)


def rd(*p):
    with open(os.path.join(*p), encoding="utf-8", errors="replace") as f:
        return f.read().strip()


def section(text, start, stop_regex):
    i = text.find(start)
    if i < 0:
        return text
    rest = text[i:]
    m = re.search(stop_regex, rest[len(start):])
    return rest if not m else rest[: len(start) + m.start()]


# --- licencias de terceros ----------------------------------------------------------------------
def third_party(juce, mac):
    m = os.path.join(juce, "modules")
    items = [
        ("JUCE",
         "This product uses the JUCE framework (© Raw Material Software Limited), licensed under the "
         "JUCE 8 End User Licence Agreement (https://juce.com/legal/juce-8-licence/)."),
        ("VST 3 SDK (Steinberg Media Technologies GmbH) — MIT License",
         rd(m, "juce_audio_processors_headless", "format_types", "VST3_SDK", "LICENSE.txt")),
    ]
    if mac:
        items.append(("AudioUnitSDK (Apple Inc.) — Apache License 2.0",
                      rd(m, "juce_audio_plugin_client", "AU", "AudioUnitSDK", "LICENSE.txt")))
    items += [
        ("FLAC (Xiph.Org Foundation) — BSD License",
         rd(m, "juce_audio_formats", "codecs", "flac", "Flac Licence.txt")),
        ("HarfBuzz — MIT License (old)",
         rd(m, "juce_graphics", "fonts", "harfbuzz", "COPYING")),
        ("SheenBidi — Apache License 2.0",
         rd(m, "juce_graphics", "unicode", "sheenbidi", "LICENSE")),
        ("libpng — PNG Reference Library License",
         rd(m, "juce_graphics", "image_formats", "pnglib", "LICENSE")),
        ("Independent JPEG Group (libjpeg)",
         "This software is based in part on the work of the Independent JPEG Group.\n\n"
         + section(rd(m, "juce_graphics", "image_formats", "jpglib", "README"), "LEGAL ISSUES", r"\n[A-Z][A-Z ]+\n=+\n")),
        ("zlib",
         section(rd(m, "juce_core", "zip", "zlib", "README"), "Copyright notice", r"\Z")),
        ("Jost typeface (Owen Earl / indestructible type*) — SIL Open Font License 1.1",
         rd(ROOT, "Resources", "fonts", "OFL.txt")),
    ]
    return items


TP_INTRO = {
    "es": ("Avisos de terceros", "El Software incluye los siguientes componentes de terceros, distribuidos bajo sus propias licencias:"),
    "en": ("Third-party notices", "The Software includes the following third-party components, distributed under their own licenses:"),
}


# --- markdown mínimo → HTML / texto ---------------------------------------------------------------
def md_to_html(md):
    out = []
    for block in md.strip().split("\n\n"):
        lines = block.strip().split("\n")
        if all(l.startswith("- ") for l in lines):
            out.append("<ul>" + "".join(f"<li>{html.escape(l[2:])}</li>" for l in lines) + "</ul>")
        elif lines[0].startswith("# "):
            out.append(f"<h1>{html.escape(lines[0][2:])}</h1>")
        elif lines[0].startswith("## "):
            out.append(f"<h2>{html.escape(lines[0][3:])}</h2>")
        else:
            out.append("<p>" + "<br>".join(html.escape(l) for l in lines) + "</p>")
    return "\n".join(out)


def md_to_text(md):
    t = re.sub(r"^# (.*)$", lambda m: m.group(1).upper() + "\n" + "=" * len(m.group(1)), md, flags=re.M)
    t = re.sub(r"^## (.*)$", lambda m: m.group(1) + "\n" + "-" * len(m.group(1)), t, flags=re.M)
    return t


def page(title, body, lang):
    css = rd(TEMPLATES, "style.css")
    return (f'<!DOCTYPE html>\n<html lang="{lang}"><head><meta charset="utf-8">'
            f'<meta name="color-scheme" content="light dark"><title>{html.escape(title)}</title>'
            f"<style>{css}</style></head><body>\n{body}\n</body></html>\n")


def eula(lang, v):
    name = "EULA.md" if lang == "es" else "EULA.en.md"
    with open(os.path.join(ROOT, "legal", name), encoding="utf-8") as f:
        return fill(f.read(), v).strip()


def write(path, text, encoding="utf-8"):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding=encoding, newline="\n" if encoding != "utf-8-sig" else "\r\n") as f:
        f.write(text)


STRINGS = {
    "es": {
        "SU_TITLE": "{{PRODUCT_NAME}} {{VERSION}}",
        "VST3_TITLE": "VST3",
        "VST3_DESCRIPTION": "Plugin VST3 para Ableton Live, FL Studio, Cubase, Reaper, Studio One, Bitwig y otros. Se instala en /Library/Audio/Plug-Ins/VST3.",
        "AU_TITLE": "Audio Unit (AU)",
        "AU_DESCRIPTION": "Plugin Audio Unit para Logic Pro, GarageBand, MainStage y otros. Se instala en /Library/Audio/Plug-Ins/Components.",
        "APP_TITLE": "App independiente",
        "APP_DESCRIPTION": "{{PRODUCT_NAME}} como aplicación, para probarlo sin abrir un DAW. Se instala en Aplicaciones.",
    },
    "en": {
        "SU_TITLE": "{{PRODUCT_NAME}} {{VERSION}}",
        "VST3_TITLE": "VST3",
        "VST3_DESCRIPTION": "VST3 plugin for Ableton Live, FL Studio, Cubase, Reaper, Studio One, Bitwig and others. Installed in /Library/Audio/Plug-Ins/VST3.",
        "AU_TITLE": "Audio Unit (AU)",
        "AU_DESCRIPTION": "Audio Unit plugin for Logic Pro, GarageBand, MainStage and others. Installed in /Library/Audio/Plug-Ins/Components.",
        "APP_TITLE": "Standalone app",
        "APP_DESCRIPTION": "{{PRODUCT_NAME}} as an application, to try it without opening a DAW. Installed in Applications.",
    },
}

# "Cómo empezar" que el instalador de Windows muestra al terminar
WIN_AFTER = {
    "es": """{{PRODUCT_NAME}} {{VERSION}} quedó instalado.

DÓNDE QUEDÓ
  Plugin VST3:  C:\\Program Files\\Common Files\\VST3\\{{PRODUCT_NAME}}.vst3
  App:          menú Inicio → {{PRODUCT_NAME}}
  Tus presets:  Documentos\\{{COMPANY_NAME}}\\{{PRODUCT_NAME}}\\Presets
  Swells:       Música\\{{PRODUCT_NAME}} Swells

CÓMO ENCONTRARLO EN TU DAW
  Ableton Live, Cubase, Reaper, Studio One, Bitwig: se detecta solo al abrir; si no, vuelve a escanear plugins.
  FL Studio: Options → Manage plugins → Find more plugins.
  Fabricante: {{COMPANY_NAME}}.

EN 4 PASOS
  1. Pon {{PRODUCT_NAME}} como efecto en tu pista de voz.
  2. Pulsa REC y dale play a tu DAW: graba la toma mientras suena (vuelve a pulsar REC para terminar).
     También puedes soltar un archivo de audio en la pantalla TOMA.
  3. Haz clic en una palabra (con Mayús eliges varias).
  4. Elige MODO, PATRÓN y ESPACIO. Con IN encendido el swell suena antes de cada palabra al reproducir;
     o arrástralo a una pista con ARRASTRA AL DAW.

El idioma de la interfaz se cambia con EN | ES en la barra de arriba.
Para desinstalar: Configuración → Aplicaciones → {{PRODUCT_NAME}} → Desinstalar. Tus presets y swells no se borran.
""",
    "en": """{{PRODUCT_NAME}} {{VERSION}} is installed.

WHERE IT WENT
  VST3 plugin:  C:\\Program Files\\Common Files\\VST3\\{{PRODUCT_NAME}}.vst3
  App:          Start menu → {{PRODUCT_NAME}}
  Your presets: Documents\\{{COMPANY_NAME}}\\{{PRODUCT_NAME}}\\Presets
  Swells:       Music\\{{PRODUCT_NAME}} Swells

FINDING IT IN YOUR DAW
  Ableton Live, Cubase, Reaper, Studio One, Bitwig: found automatically on launch; otherwise rescan plugins.
  FL Studio: Options → Manage plugins → Find more plugins.
  Manufacturer: {{COMPANY_NAME}}.

IN 4 STEPS
  1. Put {{PRODUCT_NAME}} as an effect on your vocal track.
  2. Press REC and play your DAW: it records the take as it plays (press REC again to stop).
     You can also drop an audio file onto the TAKE display.
  3. Click a word (hold Shift to pick several).
  4. Choose MODE, PATTERN and SPACE. With IN on, the swell plays before every word on playback;
     or drag it onto a track with DRAG TO DAW.

Switch the interface language with EN | ES in the top bar.
To uninstall: Settings → Apps → {{PRODUCT_NAME}} → Uninstall. Your presets and swells are kept.
""",
}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--juce", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--version", default=None)
    a = ap.parse_args()

    env = read_env(os.path.join(ROOT, "product.env"))
    v = dict(env)
    v["VERSION"] = a.version or project_version()
    v["YEAR"] = str(datetime.date.today().year)
    v.setdefault("JURISDICTION_LAW_EN", v.get("JURISDICTION_LAW", ""))
    v.setdefault("JURISDICTION_COURTS_EN", v.get("JURISDICTION_COURTS", ""))

    def contact(lang):
        bits = []
        if env.get("CONTACT_EMAIL"):
            bits.append(("correo: " if lang == "es" else "email: ") + env["CONTACT_EMAIL"])
        if env.get("WEBSITE"):
            bits.append(("sitio web: " if lang == "es" else "website: ") + env["WEBSITE"])
        if not bits:
            return ""
        if lang == "es":
            return "## 14. Contacto\n\nPara cualquier asunto relacionado con este contrato, escribe al Titular (" + ", ".join(bits) + ")."
        return "## 14. Contact\n\nFor anything related to this agreement, contact the Owner (" + ", ".join(bits) + ")."

    out = os.path.abspath(a.out)
    mac, win = os.path.join(out, "mac"), os.path.join(out, "win")
    os.makedirs(mac, exist_ok=True)
    os.makedirs(win, exist_ok=True)

    tp_mac, tp_win = third_party(a.juce, True), third_party(a.juce, False)
    full_text = ""

    for lang in ("es", "en"):
        vl = dict(v)
        vl["CONTACT_SECTION"] = contact(lang)
        md = eula(lang, vl)
        title, intro = TP_INTRO[lang]

        # macOS: páginas del instalador en <lang>.lproj
        lproj = os.path.join(mac, f"{lang}.lproj")
        tp_html = "".join(f"<h3>{html.escape(n)}</h3><pre>{html.escape(t)}</pre>" for n, t in tp_mac)
        write(os.path.join(lproj, "license.html"),
              page(title, md_to_html(md) + f"<hr><h2>{title}</h2><p>{intro}</p>" + tp_html, lang))
        for name in ("welcome", "readme", "conclusion"):
            write(os.path.join(lproj, f"{name}.html"),
                  page(vl["PRODUCT_NAME"], fill(rd(TEMPLATES, lang, f"{name}.html"), vl), lang))
        strings = "".join(f'"{k}" = "{fill(s, vl)}";\n' for k, s in STRINGS[lang].items())
        write(os.path.join(lproj, "Localizable.strings"), strings, encoding="utf-16")

        # Windows: licencia y "cómo empezar" en texto (UTF-8 con BOM para Inno Setup)
        tp_txt = f"\n\n\n{title.upper()}\n{'=' * len(title)}\n\n{intro}\n"
        for n, t in tp_win:
            tp_txt += f"\n\n{n}\n{'-' * len(n)}\n\n{t}\n"
        write(os.path.join(win, f"license_{lang}.txt"), md_to_text(md) + tp_txt, encoding="utf-8-sig")
        write(os.path.join(win, f"after_{lang}.txt"), fill(WIN_AFTER[lang], vl), encoding="utf-8-sig")

        full_text += md_to_text(md) + "\n\n\n"

    # licencia completa en texto plano (para el .dmg y la carpeta de la app)
    title, intro = TP_INTRO["en"]
    full_text += f"{title.upper()} / AVISOS DE TERCEROS\n{'=' * 40}\n\n{intro}\n"
    for n, t in tp_mac:
        full_text += f"\n\n{n}\n{'-' * len(n)}\n\n{t}\n"
    write(os.path.join(out, "Licencias.txt"), full_text)
    write(os.path.join(win, "Licenses.txt"), full_text, encoding="utf-8-sig")

    # macOS: fondos, distribution.xml y desinstalador
    for img in ("background.png", "background-dark.png", "background@2x.png", "background-dark@2x.png"):
        shutil.copy(os.path.join(ROOT, "installer", "assets", img), os.path.join(mac, img))
    write(os.path.join(mac, "distribution.xml"),
          fill(rd(TEMPLATES, "distribution.xml"), {k: html.escape(val) for k, val in v.items()}) + "\n")
    write(os.path.join(mac, "uninstall.command"), fill(rd(TEMPLATES, "uninstall.command"), v) + "\n")

    print("recursos listos en", out, "· versión", v["VERSION"])


if __name__ == "__main__":
    sys.exit(main())
