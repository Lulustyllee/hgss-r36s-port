#!/bin/bash
# @TITLE@ - R36S (dArkOS / ArkOS), estilo PortMaster
XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}
for controlfolder in /opt/system/Tools/PortMaster /opt/tools/PortMaster "$XDG_DATA_HOME/PortMaster" /roms/ports/PortMaster; do
  [ -f "$controlfolder/control.txt" ] && break
done
if [ -f "$controlfolder/control.txt" ]; then
  source "$controlfolder/control.txt"
  [ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
  get_controls
fi
cd "$(dirname "$(readlink -f "$0")")/@DIR@" || exit 1
export SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-kmsdrm}
[ -n "$sdl_controllerconfig" ] && export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
export PHG_LAYOUT=single PHG_GPU3D=1 PHG_GPU3D_ASYNC=1 PHG_SCALE_MODE=sharp

# Limita o processador (o jogo usa pouco) para sobrar energia para a parte grafica, e trava a memoria
# no maximo. So mexe no que existe no aparelho; tudo volta ao que era ao sair.
root() { echo ark | sudo -S sh -c "$1" 2>/dev/null; }
F=(/sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq /sys/class/devfreq/dmc/min_freq
   /sys/class/thermal/thermal_zone0/trip_point_0_temp /sys/class/thermal/thermal_zone0/sustainable_power)
V=(${PHG_CPU_MAX:-1008000} 786000000 80000 1100)
OLD=()
for i in 0 1 2 3; do
  OLD[$i]=$(cat "${F[$i]}" 2>/dev/null)
  [ -n "${OLD[$i]}" ] && root "echo ${V[$i]} > ${F[$i]}"
done
back() { for i in 0 1 2 3; do [ -n "${OLD[$i]}" ] && root "echo ${OLD[$i]} > ${F[$i]}"; done; }
trap back EXIT
chmod +x ./@EXE@ 2>/dev/null
[ -f run.log ] && mv -f run.log run_anterior.log
./@EXE@ > run.log 2>&1
