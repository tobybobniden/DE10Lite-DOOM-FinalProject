# l5_record.ps1 - read back the play recording (firmware from tools/l5_record.sh) and print the analysis.
#   tools\l5_record.ps1            close tools\mirror.py first (it holds the JTAG link)
$root = Split-Path -Parent $PSScriptRoot
$out = Join-Path $root "build\prof\play"
$load = Join-Path $PSScriptRoot "l5_load.ps1"
$head = & $load -Dump "0x43820000","1" | Where-Object { $_ -match "^0x" }
$frames = [Convert]::ToUInt32(($head -split ": 0x")[1].Trim().Substring(0, 8), 16)
$words = 1 + 8 * [Math]::Min($frames, 60000)
& $load -Dump "0x43820000","$words" | Where-Object { $_ -match "^0x" } | Set-Content -Encoding ascii (Join-Path $out "record.txt")
$clk = (Get-Content -Raw -Encoding UTF8 (Join-Path $root "config\memmap.json") | ConvertFrom-Json).sys_clk_hz
Add-Content -Encoding ascii (Join-Path $out "record.txt") "clk_hz $clk"
python (Join-Path $PSScriptRoot "l5_record.py") (Join-Path $out "record.txt")
