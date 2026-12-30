#!/bin/bash
# @TITLE@ - port nativo para portateis ARM64, estilo PortMaster
XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}
for controlfolder in /opt/system/Tools/PortMaster /opt/tools/PortMaster "$XDG_DATA_HOME/PortMaster" /roms/ports/PortMaster; do
  [ -f "$controlfolder/control.txt" ] && break
done
if [ -f "$controlfolder/control.txt" ]; then
  source "$controlfolder/control.txt"
  [ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
  get_controls
fi

# A pasta fica ao lado deste arquivo; no muOS os atalhos e as pastas ficam em lugares diferentes.
for dir in "$(dirname "$(readlink -f "$0")")/@DIR@" "/$directory/ports/@DIR@" /mnt/mmc/ports/@DIR@ /mnt/sdcard/ports/@DIR@; do
  [ -f "$dir/@EXE@" ] && break
done
cd "$dir" || exit 1
[ -f run.log ] && mv -f run.log run_anterior.log
exec > run.log 2>&1
echo "Sistema: ${CFW_NAME:-?} ${CFW_VERSION}, aparelho: ${DEVICE_NAME:-?} (${DEVICE_CPU:-?}), $(uname -r)"
echo "Botoes: ${sdl_controllerconfig:-sem mapa do PortMaster}"

RK3326=/sys/class/devfreq/ff400000.gpu # o chip do R36S
case "$CFW_NAME" in *ArkOS*) arkos=1 ;; "") [ -d $RK3326 ] && arkos=1 ;; esac
# Os outros sistemas escolhem sozinhos como mostrar a imagem.
[ -n "$arkos" ] && [ -z "$WAYLAND_DISPLAY$DISPLAY" ] && export SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-kmsdrm}
[ -n "$sdl_controllerconfig" ] && export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"

root() { if [ "$(id -u)" = 0 ]; then sh -c "$1" 2>/dev/null; else sudo -n sh -c "$1" 2>/dev/null; fi; }
# Ajustes medidos no RK3326: o jogo usa pouco processador, e a energia que sobra vai para a parte grafica.
# Em outro chip o sistema decide. Tudo volta ao que era ao sair.
F=() V=() OLD=()
if [ -d $RK3326 ]; then
  F=(/sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq)
  V=(${PHG_CPU_MAX:-1008000})
  if [ -n "$arkos" ]; then
    F+=(/sys/class/devfreq/dmc/min_freq /sys/class/thermal/thermal_zone0/trip_point_0_temp
        /sys/class/thermal/thermal_zone0/sustainable_power)
    V+=(786000000 80000 1100)
  fi
fi
for i in "${!F[@]}"; do
  OLD[$i]=$(cat "${F[$i]}" 2>/dev/null)
  [ -n "${OLD[$i]}" ] && root "echo ${V[$i]} > ${F[$i]}"
done
back() {
  for i in "${!F[@]}"; do [ -n "${OLD[$i]}" ] && root "echo ${OLD[$i]} > ${F[$i]}"; done
  [ -z "$arkos" ] && type pm_finish >/dev/null 2>&1 && pm_finish
}
trap back EXIT
# Em aparelho sem Fn, o menu do port abre com L3 + R3 juntos.
case "$sdl_controllerconfig" in "" | *guide:*) ;; *) sed -i 's/^MenuPad *= *guide *$/MenuPad = leftstick+rightstick/' config.ini ;; esac
export PHG_LAYOUT=single PHG_GPU3D=1 PHG_GPU3D_ASYNC=1 PHG_SCALE_MODE=sharp
# Ao abrir um jogo, alguns sistemas deixam o limite da parte grafica em 200 MHz e nao devolvem: tudo roda pela metade.
# Volta ao maximo do aparelho; o limite baixo nao e restaurado ao sair.
top=$(tr ' ' '\n' < $RK3326/available_frequencies 2>/dev/null | grep -E '^[0-9]+$' | sort -n | tail -1)
[ -n "$top" ] && root "echo $top > $RK3326/max_freq"
[ -x ./@EXE@ ] || chmod +x ./@EXE@ 2>/dev/null || root "chmod +x '$PWD/@EXE@'"
[ -z "$arkos" ] && type pm_platform_helper >/dev/null 2>&1 && pm_platform_helper "$PWD/@EXE@"
./@EXE@
status=$?
[ "$status" -gt 128 ] && [ "$status" -ne 143 ] && echo "O jogo foi encerrado pelo sinal $((status - 128))."
exit $status
