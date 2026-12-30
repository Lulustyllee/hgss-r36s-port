# Single-screen mode: credits

The single-screen mode of this port (`-DPHG_SINGLE_SCREEN=ON`, layout `single`) is based on the idea and
the design study of **ClickingMaster** and his project
[pokeheartgold-single-screen](https://github.com/ClickingMaster/pokeheartgold-single-screen) (MIT licence,
a fork of ctrl-cheeb-del/pokeheartgold, itself a fork of pret/pokeheartgold) and its frontend
[ssrecomp](https://github.com/ClickingMaster/ssrecomp).

What comes from there: the `SINGLE_SCREEN` build define, the principle that the build tells the frontend which DS
screen matters (there: a tagged `SingleScreenBuildInfo` struct and the POWCNT display-select bit driven by
`SingleScreen_ShowSubEngine()`), and the list of scenes (start menu, battle command panel / bag / party, intro
movie...) that need a particular screen. The code of that fork is NOT copied here: it rewrites ~58 files on a
different base; this port only implements the signal (`include/single_screen.h`, `gPhgSingleReq`) and the frontend.

MIT licence of the original: Copyright (c) ClickingMaster. Permission is granted, free of charge, to use, copy,
modify and distribute, provided the copyright notice and this permission notice are kept.