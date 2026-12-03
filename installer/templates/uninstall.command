#!/bin/bash
# Desinstalador de {{PRODUCT_NAME}} / {{PRODUCT_NAME}} uninstaller.
# Haz doble clic para ejecutarlo; te pedirá tu contraseña de Mac.
# Double-click to run it; it will ask for your Mac password.

# idioma: el primero de la lista de idiomas del sistema
if defaults read -g AppleLanguages 2>/dev/null | sed -n 2p | grep -qi '"es'; then ES=1; else ES=0; fi
msg() { if [ "$ES" = 1 ]; then echo "  $1"; else echo "  $2"; fi; }

clear
echo ""
msg "Desinstalar {{PRODUCT_NAME}}" "Uninstall {{PRODUCT_NAME}}"
echo "  ------------------------------------------------------------"
msg "Se borrarán:" "These will be deleted:"
echo "    /Library/Audio/Plug-Ins/VST3/{{PRODUCT_NAME}}.vst3"
echo "    /Library/Audio/Plug-Ins/Components/{{PRODUCT_NAME}}.component"
echo "    /Applications/{{PRODUCT_NAME}}.app"
echo ""
msg "Tus presets y tus {{EXPORTS}} exportados NO se borran." "Your presets and exported {{EXPORTS}} are NOT deleted."
echo ""
if [ "$ES" = 1 ]; then read -r -p "  ¿Continuar? (s/n) " answer; else read -r -p "  Continue? (y/n) " answer; fi
case "$answer" in
    [sSyY]*) ;;
    *) msg "Cancelado." "Cancelled."; exit 0 ;;
esac

echo ""
msg "Escribe tu contraseña de Mac si te la pide (no se ve mientras escribes):" \
    "Type your Mac password if asked (it stays hidden while you type):"
sudo rm -rf "/Library/Audio/Plug-Ins/VST3/{{PRODUCT_NAME}}.vst3" \
            "/Library/Audio/Plug-Ins/Components/{{PRODUCT_NAME}}.component" \
            "/Applications/{{PRODUCT_NAME}}.app" || { msg "No se pudo desinstalar." "Could not uninstall."; exit 1; }

for part in vst3 au app; do
    sudo pkgutil --forget "{{BUNDLE_ID}}.$part" >/dev/null 2>&1 || true
done
killall -9 AudioComponentRegistrar >/dev/null 2>&1 || true

echo ""
msg "Listo: {{PRODUCT_NAME}} se desinstaló." "Done: {{PRODUCT_NAME}} has been uninstalled."
echo ""
