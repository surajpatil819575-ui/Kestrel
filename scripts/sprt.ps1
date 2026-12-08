param(
    [ValidateSet("vvstc", "vstc", "stc", "ltc")]
    [string]$TimeControl = "vstc",
    [string]$DevEngine = "$PSScriptRoot\..\build\release\kestrel.exe",
    [string]$BaseEngine = "$PSScriptRoot\..\baselines\kestrel-main.exe",
    [int]$Concurrency = 4,
    [string]$OpeningBook = ""
)

$ErrorActionPreference = "Stop"

$tcMap = @{
    "vvstc" = "0.2+0.02"
    "vstc"  = "0.5+0.05"
    "stc"   = "10+0"
    "ltc"   = "60+0.6"
}
$tc = $tcMap[$TimeControl]

if (-not (Get-Command fastchess -ErrorAction SilentlyContinue)) {
    Write-Error "fastchess not found in PATH. Install fastchess from https://github.com/Disservin/fastchess/releases"
    exit 1
}
if (-not (Test-Path $DevEngine)) {
    Write-Error "Dev engine not found: $DevEngine (run .\build.ps1 -Mode release first)"
    exit 1
}
if (-not (Test-Path $BaseEngine)) {
    Write-Error "Baseline engine not found: $BaseEngine (copy your main branch binary there first)"
    exit 1
}

$argsList = @(
    "-engine", "cmd=$DevEngine", "name=Kestrel-Dev",
    "-engine", "cmd=$BaseEngine", "name=Kestrel-Base",
    "-each", "tc=$tc", "proto=uci",
    "-rounds", "5000", "-repeat", "-recover",
    "-concurrency", "$Concurrency",
    "-sprt", "elo0=0", "elo1=5", "alpha=0.05", "beta=0.05"
)

if ($OpeningBook -and (Test-Path $OpeningBook)) {
    $ext = [System.IO.Path]::GetExtension($OpeningBook).TrimStart('.')
    $argsList += @("-openings", "file=$OpeningBook", "format=$ext", "order=random")
}

Write-Host "Running fastchess SPRT ($TimeControl = $tc)..."
& fastchess @argsList
