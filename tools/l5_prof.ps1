# l5_prof.ps1 - run one profiling build (tools/l5_prof.sh) on the board and read back the per-frame timings.
#   tools\l5_prof.ps1 -Name base [-Sof path\to\bitstream.sof]
# Programs the SRAM only (.sof), loads build\prof\<Name>\rt_demo.bin, waits for the timedemo to finish,
# writes build\prof\<Name>\perf.txt and prints the statistics.  Close tools\mirror.py first.
param(
    [Parameter(Mandatory = $true)][string]$Name,
    [string]$Sof = (Join-Path $env:TEMP "l5_load\doom.sof"),
    [string]$QuartusBin = "D:\verilog_hater\quartus\bin64"
)
$root = Split-Path -Parent $PSScriptRoot
$out = Join-Path $root "build\prof\$Name"
$load = Join-Path $PSScriptRoot "l5_load.ps1"
& (Join-Path $QuartusBin "quartus_pgm.exe") -m jtag -c "USB-Blaster [USB-0]" -o "p;$Sof" | Select-String "^Error"
if ($LASTEXITCODE) { throw "programming failed" }
Start-Sleep 5
& $load -Fw (Join-Path $out "rt_demo.bin") | Select-String "CRC32 mismatch|^Error|exit " | ForEach-Object { $_.Line }
$deadline = (Get-Date).AddMinutes(10)
do {
    Start-Sleep 20
    $s = (& $load -Dump "0xf0000004","1" | Where-Object { $_ -match "^0x" }) -join ""
} until ($s -match "0xd0e000" -or (Get-Date) -gt $deadline)
if ($s -notmatch "0xd0e00000") { throw "timedemo did not finish cleanly: $s" }
& $load -Dump "0x43820000","48001" | Where-Object { $_ -match "^0x" } | Set-Content -Encoding ascii (Join-Path $out "perf.txt")
$clk = (Get-Content -Raw -Encoding UTF8 (Join-Path $root "config\memmap.json") | ConvertFrom-Json).sys_clk_hz
Add-Content -Encoding ascii (Join-Path $out "perf.txt") "clk_hz $clk"
python (Join-Path $PSScriptRoot "l5_prof.py") (Join-Path $out "perf.txt")
