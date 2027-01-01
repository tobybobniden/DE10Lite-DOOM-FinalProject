# play.ps1 - open the interactive virtual DE10-Lite DOOM window (WSLg), building it first if needed.
#   .\tools\play.ps1            board-like speed (25 fps cap, the L3 bench figure)
#   .\tools\play.ps1 -Fps 0     uncapped
#   .\tools\play.ps1 -Fps 6     feel the pre-optimization speed
#   .\tools\play.ps1 -KeyLog    print every key event the window receives (input troubleshooting)
# The Windows path goes straight to `wsl --cd` (UTF-16 internally): reading a path back from
# wsl/wslpath output would pass through the console code page and garble non-ASCII folder names.
param([double]$Fps = 25, [switch]$KeyLog)
$root = (Resolve-Path "$PSScriptRoot\..").Path
$envs = if ($KeyLog) { "DE10_PLAY_DEBUG=1 " } else { "" }
wsl -d Ubuntu-22.04 --cd "$root" -- bash -c "make -s -C sw play -j6 && ${envs}build/l1/doom_play -iwad wad/doom1.wad --fps $Fps"
