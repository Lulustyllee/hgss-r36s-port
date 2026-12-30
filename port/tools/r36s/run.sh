#!/bin/sh
# Launcher for the R36S (dArkOS). Put heartgold.nds (your own ROM) next to this
# script; the first run extracts it to ./pc_data. Log: ./run.log
cd "$(dirname "$0")" || exit 1
export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-kmsdrm}"
# Uncomment to use the bundled SDL2 instead of the system one:
#export LD_LIBRARY_PATH="$PWD/libs_fallback:$LD_LIBRARY_PATH"

# Performance knobs (all optional):
#  PHG_PERF=1       log average ms per phase every 300 frames in run.log
#                   (line "perf: frame ... | logic | 3d | 2d | conv | present | snd | sleep").
#                   Set to 0 to disable.
#  PHG_THREADS=N    render threads for the 2D/3D software rasterisers (default: CPU
#                   count, max 4; 1 = single thread, the old behaviour).
#  PHG_FRAMESKIP=auto|N  auto (default): skip drawing a frame right after an over-budget one (max 2 in a row);
#                   N: draw only 1 of every N+1 frames (0 = off; max 3). Game logic stays at 60 Hz.
#  PHG_GPU3D=1      draw the 3D layer on the GPU (OpenGL ES 3.0, own context) and read it back;
#                   software rasteriser stays as fallback (frames with shadow / wireframe
#                   polygons, or if the context cannot be created: see run.log "gpu3d-gl"). EXPERIMENTAL:
#                   default 0 until validated on the device. Compare with PHG_PERF "3d" ms.
export PHG_GPU3D="${PHG_GPU3D:-0}"
#  PHG_GPU3D_ASYNC=1  (with PHG_GPU3D=1) read the 3D image back through PBOs one frame late: no GPU stall.
#export PHG_GPU3D_ASYNC=0
export PHG_PERF="${PHG_PERF:-1}"
#export PHG_THREADS=4
export PHG_FRAMESKIP="${PHG_FRAMESKIP:-auto}"
export PHG_SHOWFPS="${PHG_SHOWFPS:-1}"
exec ./pokeheartgold "$@" > run.log 2>&1