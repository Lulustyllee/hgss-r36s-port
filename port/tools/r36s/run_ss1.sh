#!/bin/sh
# Launcher for the R36S (dArkOS) - Pokemon SoulSilver (US), SINGLE-SCREEN build (PHG_SINGLE_SCREEN=ON).
# Shows ONE DS screen at 2.5x (256x192 -> 640x480). Which one: the top screen, except where the game asks
# for the touch screen (start menu, battle commands / bag / party); intro movie: both, stacked.
# Manual flip to the other screen: SELECT + R (or F6 on a keyboard). Quit to the menu: hold START + SELECT ~1 s.
# Idea/credit for the single-screen concept: ClickingMaster/pokeheartgold-single-screen (MIT).
#
# Data/save are SHARED with the normal two-screen build in ../pokesoulsilver (same device layout:
# /roms/.../pokesoulsilver and /roms/.../pokesoulsilver_ss1 side by side): this script links
# ./pc_data_ss, ./save_ss.bin, ./mods_ss and ./config.ini to the ones next to it. If the filesystem does
# not allow symlinks (exFAT/FAT), copy pc_data_ss and save_ss.bin here by hand (or put the .nds here to extract again).
cd "$(dirname "$0")" || exit 1
: > run.log
SHARED="${PHG_SHARED_DIR:-../pokesoulsilver}"
for f in pc_data_ss save_ss.bin mods_ss config.ini; do
  if [ ! -e "$f" ] && [ -e "$SHARED/$f" ]; then ln -s "$SHARED/$f" "$f" 2>/dev/null || echo "run.sh: could not link $f" >> run.log; fi
done
export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-kmsdrm}"
# Uncomment to use the bundled SDL2 instead of the system one:
#export LD_LIBRARY_PATH="$PWD/libs_fallback:$LD_LIBRARY_PATH"

# Single screen layout (also selectable with [display] layout = single in config.ini). Other values:
# stacked | side_by_side | large_top (two-screen views, no savings).
export PHG_LAYOUT="${PHG_LAYOUT:-single}"

# Performance knobs (all optional):
#  PHG_SHOWFPS=1    fps meter, top-right of the shown screen ("presented/logical"). 0 = off.
#  PHG_PERF=1       log average ms per phase every 300 frames in run.log. 0 = off.
#  PHG_THREADS=N    render threads for the 2D/3D rasterisers (default: CPU count, max 4).
#  PHG_FRAMESKIP=auto|N  auto (default): skip drawing a frame right after an over-budget one (max 2 in a row);
#                   N: draw 1 of every N+1 frames (0 = off, max 3). Game logic stays at 60 Hz.
#  PHG_GPU3D=1      draw the 3D layer on the GPU (OpenGL ES 3.0, own context) and read it back.
#  PHG_GPU3D_ASYNC=1  (with PHG_GPU3D=1) read the 3D image back through PBOs one frame late: no GPU stall.
export PHG_GPU3D="${PHG_GPU3D:-1}"
export PHG_GPU3D_ASYNC="${PHG_GPU3D_ASYNC:-1}"
export PHG_SHOWFPS="${PHG_SHOWFPS:-1}"
export PHG_PERF="${PHG_PERF:-1}"
#export PHG_THREADS=4
export PHG_FRAMESKIP="${PHG_FRAMESKIP:-auto}"
exec ./pokesoulsilver "$@" >> run.log 2>&1