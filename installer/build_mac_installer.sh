#!/bin/bash
# Arma el instalador de macOS (.pkg) y el disco (.dmg) a partir de los plugins ya compilados.
#
# Uso (desde la raíz del proyecto, después de compilar en Release):
#   JUCE_DIR=build/_deps/juce-src bash installer/build_mac_installer.sh            -> INHALE
#   JUCE_DIR=build/_deps/juce-src bash installer/build_mac_installer.sh exhale     -> EXHALE
#   JUCE_DIR=build/_deps/juce-src bash installer/build_mac_installer.sh hum        -> HUM
#
# Variables opcionales:
#   PRODUCT                 inhale (por defecto), exhale o hum; también se puede pasar como primer argumento
#   ARTEFACTS_DIR           carpeta con VST3/, AU/ y Standalone/ (por defecto build/Inhale_artefacts/Release,
#                           build/exhale/Exhale_artefacts/Release para EXHALE o build/hum/Hum_artefacts/Release para HUM)
#   OUT_DIR                 dónde dejar el resultado (por defecto dist/)
#   DEVELOPER_ID_APP        "Developer ID Application: Nombre (TEAMID)"  -> firma los plugins y la app
#   DEVELOPER_ID_INSTALLER  "Developer ID Installer: Nombre (TEAMID)"    -> firma el .pkg
#   NOTARY_APPLE_ID, NOTARY_PASSWORD, NOTARY_TEAM_ID                    -> notariza con Apple
# Sin certificados se firma "ad-hoc": funciona, pero macOS pedirá permiso la primera vez.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PRODUCT="${1:-${PRODUCT:-inhale}}"

# Cada plugin: su carpeta (product.env y CMakeLists.txt), su proyecto de CMake y dónde quedan sus binarios.
# EXHALE y HUM toman de su product.env el nombre y el identificador; el resto (contacto, leyes) viene del de la raíz.
case "$PRODUCT" in
    inhale) PRODUCT_DIR="$ROOT";        CMAKE_PROJECT="Inhale"; DEFAULT_ART="$ROOT/build/Inhale_artefacts/Release" ;;
    exhale) PRODUCT_DIR="$ROOT/exhale"; CMAKE_PROJECT="Exhale"; DEFAULT_ART="$ROOT/build/exhale/Exhale_artefacts/Release" ;;
    hum)    PRODUCT_DIR="$ROOT/hum";    CMAKE_PROJECT="Hum";    DEFAULT_ART="$ROOT/build/hum/Hum_artefacts/Release" ;;
    *) echo "Producto desconocido: $PRODUCT (usa inhale, exhale o hum)"; exit 1 ;;
esac

# shellcheck disable=SC1091
source "$ROOT/product.env"
if [ "$PRODUCT_DIR" != "$ROOT" ]; then
    # shellcheck disable=SC1091
    source "$PRODUCT_DIR/product.env"
fi

VERSION="$(sed -nE "s/^project\\($CMAKE_PROJECT VERSION ([0-9.]+).*/\\1/p" "$PRODUCT_DIR/CMakeLists.txt")"
[ -n "$VERSION" ] || { echo "No encontré la versión de $CMAKE_PROJECT en $PRODUCT_DIR/CMakeLists.txt"; exit 1; }
ART="${ARTEFACTS_DIR:-$DEFAULT_ART}"
OUT="${OUT_DIR:-$ROOT/dist}"
JUCE_DIR="${JUCE_DIR:-$ROOT/build/_deps/juce-src}"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

VST3="$ART/VST3/$PRODUCT_NAME.vst3"
AU="$ART/AU/$PRODUCT_NAME.component"
APP="$ART/Standalone/$PRODUCT_NAME.app"
SAFE_NAME="${PRODUCT_NAME// /-}"
PKG_OUT="$OUT/$SAFE_NAME-$VERSION-macOS.pkg"
DMG_OUT="$OUT/$SAFE_NAME-$VERSION-macOS.dmg"

echo "==> $PRODUCT_NAME $VERSION"
for b in "$VST3" "$AU" "$APP"; do
    [ -d "$b" ] || { echo "Falta $b (¿compilaste en Release?)"; exit 1; }
done
mkdir -p "$OUT" "$WORK/pkgs"

# --- 1. Copiar y firmar ------------------------------------------------------------------------
sign_bundle() {
    local bundle="$1" entitlements="${2:-}"
    xattr -cr "$bundle"
    if [ -n "${DEVELOPER_ID_APP:-}" ]; then
        if [ -n "$entitlements" ]; then
            codesign --force --options runtime --timestamp --entitlements "$entitlements" --sign "$DEVELOPER_ID_APP" "$bundle"
        else
            codesign --force --options runtime --timestamp --sign "$DEVELOPER_ID_APP" "$bundle"
        fi
    else
        codesign --force --deep --sign - "$bundle"
    fi
    codesign --verify --deep --strict --verbose=1 "$bundle"
}

for part in vst3 au app; do mkdir -p "$WORK/root-$part"; done
ditto "$VST3" "$WORK/root-vst3/$PRODUCT_NAME.vst3"
ditto "$AU"   "$WORK/root-au/$PRODUCT_NAME.component"
ditto "$APP"  "$WORK/root-app/$PRODUCT_NAME.app"

echo "==> Firmando (${DEVELOPER_ID_APP:-ad-hoc})"
sign_bundle "$WORK/root-vst3/$PRODUCT_NAME.vst3"
sign_bundle "$WORK/root-au/$PRODUCT_NAME.component"
sign_bundle "$WORK/root-app/$PRODUCT_NAME.app" "$ROOT/installer/entitlements-app.plist"

# --- 2. Paquetes de cada componente -------------------------------------------------------------
make_component() {
    local part="$1" location="$2" scripts="${3:-}"
    local plist="$WORK/$part.plist"
    pkgbuild --analyze --root "$WORK/root-$part" "$plist" >/dev/null
    # que el instalador no "reubique" el plugin si encuentra otra copia en otro lado
    plutil -replace 0.BundleIsRelocatable -bool NO "$plist"
    local args=(--root "$WORK/root-$part" --component-plist "$plist"
                --identifier "$BUNDLE_ID.$part" --version "$VERSION" --install-location "$location")
    if [ -n "$scripts" ]; then
        chmod +x "$scripts"/*
        args+=(--scripts "$scripts")
    fi
    pkgbuild "${args[@]}" "$WORK/pkgs/$part.pkg"
}

echo "==> Paquetes"
make_component vst3 "/Library/Audio/Plug-Ins/VST3"
make_component au   "/Library/Audio/Plug-Ins/Components" "$ROOT/installer/scripts/au"
make_component app  "/Applications"

# --- 3. Textos (español e inglés), licencia y distribution.xml ----------------------------------
python3 "$ROOT/installer/make_resources.py" --product "$PRODUCT" --juce "$JUCE_DIR" --out "$WORK/gen" --version "$VERSION"
RES="$WORK/gen/mac"
mv "$RES/distribution.xml" "$WORK/distribution.xml"
mv "$RES/uninstall.command" "$WORK/uninstall.command"

# fondo nítido en pantallas Retina: un TIFF con la versión normal y la @2x
for bg in background background-dark; do
    if command -v tiffutil >/dev/null 2>&1 &&
       tiffutil -cathidpicheck "$RES/$bg.png" "$RES/$bg@2x.png" -out "$RES/$bg.tiff" >/dev/null 2>&1; then
        rm -f "$RES/$bg.png"
        sed -i '' "s|file=\"$bg.png\" mime-type=\"image/png\"|file=\"$bg.tiff\" mime-type=\"image/tiff\"|" "$WORK/distribution.xml"
    fi
    rm -f "$RES/$bg@2x.png"
done

# --- 4. Instalador final ------------------------------------------------------------------------
echo "==> Instalador"
pb_args=(--distribution "$WORK/distribution.xml" --resources "$RES" --package-path "$WORK/pkgs")
if [ -n "${DEVELOPER_ID_INSTALLER:-}" ]; then
    pb_args+=(--sign "$DEVELOPER_ID_INSTALLER" --timestamp)
fi
rm -f "$PKG_OUT"
productbuild "${pb_args[@]}" "$PKG_OUT"

notarize() {
    local file="$1"
    if [ -n "${NOTARY_APPLE_ID:-}" ] && [ -n "${NOTARY_PASSWORD:-}" ] && [ -n "${NOTARY_TEAM_ID:-}" ]; then
        echo "==> Notarizando $(basename "$file")"
        xcrun notarytool submit "$file" --apple-id "$NOTARY_APPLE_ID" --password "$NOTARY_PASSWORD" \
                                --team-id "$NOTARY_TEAM_ID" --wait
        xcrun stapler staple "$file"
    fi
}

if [ -n "${DEVELOPER_ID_INSTALLER:-}" ]; then
    pkgutil --check-signature "$PKG_OUT"
    notarize "$PKG_OUT"
fi

# --- 5. Disco .dmg con instalador, desinstalador y licencias -------------------------------------
echo "==> Disco"
DMG_DIR="$WORK/dmg"
mkdir -p "$DMG_DIR"
cp "$PKG_OUT" "$DMG_DIR/Instalar $PRODUCT_NAME.pkg"
cp "$WORK/uninstall.command" "$DMG_DIR/Desinstalar $PRODUCT_NAME.command"
chmod +x "$DMG_DIR/Desinstalar $PRODUCT_NAME.command"
cp "$WORK/gen/Licencias.txt" "$DMG_DIR/Licencias - Licenses.txt"

rm -f "$DMG_OUT"
# En los Mac de GitHub hdiutil a veces responde "Resource busy" (otro proceso tiene un disco montado);
# se reintenta unas veces antes de rendirse.
dmg_ok=0
for attempt in 1 2 3 4 5; do
    if hdiutil create -volname "$PRODUCT_NAME $VERSION" -srcfolder "$DMG_DIR" -fs HFS+ -format UDZO -ov "$DMG_OUT" >/dev/null; then
        dmg_ok=1
        break
    fi
    echo "hdiutil falló (intento $attempt), reintento en $((attempt * 5)) s"
    rm -f "$DMG_OUT"
    sleep $((attempt * 5))
done
[ "$dmg_ok" = 1 ] || { echo "No pude crear $DMG_OUT"; exit 1; }

if [ -n "${DEVELOPER_ID_APP:-}" ]; then
    codesign --force --timestamp --sign "$DEVELOPER_ID_APP" "$DMG_OUT"
    notarize "$DMG_OUT"
fi

echo "==> Listo:"
ls -la "$OUT"
