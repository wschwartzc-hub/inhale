#!/usr/bin/env python3
"""Genera los textos de los instaladores a partir de product.env, legal/EULA*.md y las licencias
de terceros, en español e inglés.

  <out>/mac/   recursos del instalador de macOS: es.lproj/ y en.lproj/ (bienvenida, licencia,
               léeme, final, Localizable.strings), fondos, distribution.xml, uninstall.command
  <out>/win/   textos del instalador de Windows: licencias y "cómo empezar" (UTF-8 con BOM)
  <out>/Licencias.txt   licencia completa (español + inglés) y avisos de terceros, en texto plano

Sirve para los tres plugins: --product inhale (el de siempre, si no se indica), --product exhale o --product hum.

Uso:
  python3 installer/make_resources.py --juce RUTA_A_JUCE --out CARPETA [--version 0.1.0] [--product exhale|hum]
"""
import argparse, datetime, html, os, re, shutil, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEMPLATES = os.path.join(ROOT, "installer", "templates")

# Lo que cambia de un plugin a otro. Las plantillas compartidas (distribution.xml, uninstall.command,
# style.css) están en installer/templates; las páginas y el "cómo empezar" de cada plugin, en su carpeta
# de plantillas (<carpeta>/es y <carpeta>/en).
PRODUCTS = {
    "inhale": {
        "env": ["product.env"],
        "cmake": ("CMakeLists.txt", "Inhale"),
        "templates": TEMPLATES,
        "assets": os.path.join(ROOT, "installer", "assets"),
        # qué exporta el plugin (licencia y desinstalador)
        "vars": {"EXPORTS": "swells", "EXPORT_FOLDER": "INHALE Swells", "EXPORT_FORMAT": "WAV"},
        "lang": {"es": {"EXPORT_ITEM": "un swell"}, "en": {"EXPORT_ITEM": "a swell"}},
    },
    "exhale": {
        # el product.env de exhale/ se suma al de la raíz (contacto y jurisdicción son los mismos)
        "env": ["product.env", os.path.join("exhale", "product.env")],
        "cmake": (os.path.join("exhale", "CMakeLists.txt"), "Exhale"),
        "templates": os.path.join(ROOT, "installer", "exhale", "templates"),
        "assets": os.path.join(ROOT, "installer", "exhale", "assets"),
        "vars": {"EXPORTS": "throws", "EXPORT_FOLDER": "EXHALE Throws", "EXPORT_FORMAT": "WAV"},
        "lang": {"es": {"EXPORT_ITEM": "un throw o la pista completa"},
                 "en": {"EXPORT_ITEM": "a throw or the full track"}},
    },
    "hum": {
        # igual que exhale: el product.env de hum/ se suma al de la raíz
        "env": ["product.env", os.path.join("hum", "product.env")],
        "cmake": (os.path.join("hum", "CMakeLists.txt"), "Hum"),
        "templates": os.path.join(ROOT, "installer", "hum", "templates"),
        "assets": os.path.join(ROOT, "installer", "hum", "assets"),
        # HUM exporta MIDI, no audio. EXPORTS de "vars" es para el desinstalador; la licencia usa el de "lang".
        "vars": {"EXPORTS": "MIDI", "EXPORT_FOLDER": "HUM MIDI", "EXPORT_FORMAT": "MIDI"},
        "lang": {"es": {"EXPORTS": "acordes y archivos MIDI", "EXPORT_ITEM": "los acordes, el bajo o la melodía"},
                 "en": {"EXPORTS": "chords and MIDI files", "EXPORT_ITEM": "the chords, the bass or the melody"}},
        # HUM compila el lector de Ogg Vorbis de JUCE (JUCE_USE_OGGVORBIS=1) para cargar tomas .ogg
        "oggvorbis": True,
    },
}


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


def project_version(prod):
    cmake, project = prod["cmake"]
    with open(os.path.join(ROOT, cmake), encoding="utf-8") as f:
        m = re.search(r"project\(\s*" + project + r"\s+VERSION\s+([0-9.]+)", f.read())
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
def third_party(juce, mac, oggvorbis=False):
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
    ]
    if oggvorbis:
        items.append(("Ogg Vorbis (Xiph.Org Foundation) — BSD License",
                      section(rd(m, "juce_audio_formats", "codecs", "oggvorbis", "Ogg Vorbis Licence.txt"),
                              "Copyright (c)", r"\Z")))
    items += [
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


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--juce", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--version", default=None)
    ap.add_argument("--product", choices=sorted(PRODUCTS), default="inhale")
    a = ap.parse_args()
    prod = PRODUCTS[a.product]
    templates = prod["templates"]

    env = {}
    for path in prod["env"]:
        env.update(read_env(os.path.join(ROOT, path)))
    v = dict(env)
    v.update(prod["vars"])
    v["VERSION"] = a.version or project_version(prod)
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

    ogg = prod.get("oggvorbis", False)
    tp_mac, tp_win = third_party(a.juce, True, ogg), third_party(a.juce, False, ogg)
    full_text = ""

    for lang in ("es", "en"):
        vl = dict(v)
        vl.update(prod["lang"][lang])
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
                  page(vl["PRODUCT_NAME"], fill(rd(templates, lang, f"{name}.html"), vl), lang))
        strings = "".join(f'"{k}" = "{fill(s, vl)}";\n' for k, s in STRINGS[lang].items())
        write(os.path.join(lproj, "Localizable.strings"), strings, encoding="utf-16")

        # Windows: licencia y "cómo empezar" en texto (UTF-8 con BOM para Inno Setup)
        tp_txt = f"\n\n\n{title.upper()}\n{'=' * len(title)}\n\n{intro}\n"
        for n, t in tp_win:
            tp_txt += f"\n\n{n}\n{'-' * len(n)}\n\n{t}\n"
        write(os.path.join(win, f"license_{lang}.txt"), md_to_text(md) + tp_txt, encoding="utf-8-sig")
        with open(os.path.join(templates, lang, "after.txt"), encoding="utf-8") as f:
            write(os.path.join(win, f"after_{lang}.txt"), fill(f.read(), vl), encoding="utf-8-sig")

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
        shutil.copy(os.path.join(prod["assets"], img), os.path.join(mac, img))
    write(os.path.join(mac, "distribution.xml"),
          fill(rd(TEMPLATES, "distribution.xml"), {k: html.escape(val) for k, val in v.items()}) + "\n")
    write(os.path.join(mac, "uninstall.command"), fill(rd(TEMPLATES, "uninstall.command"), v) + "\n")

    print(v["PRODUCT_NAME"] + ": recursos listos en", out, "· versión", v["VERSION"])


if __name__ == "__main__":
    sys.exit(main())
