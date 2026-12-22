<#
run-native-tests.ps1 - tests of the media, M3G and RMS modules that need no Java: the MIDI file reader, the sequencer
and mixer (silent timing), the Nokia ringing tones, the M3G loader checks, the PNG reader (plain and Adam7) and writer, the SoundFont tool
(j2sf2), the record store and its file format. Also builds midirender (MIDI to WAV)
and compare_audio (a game with the whole and the reduced SoundFont).

  powershell -ExecutionPolicy Bypass -File port\tests\run-native-tests.ps1 [-Cmake <cmake.exe>] [-Work <folder>]

Generated files go to -Work (default: a folder in %TEMP%); nothing is written inside the repository.
#>
param(
    [string]$Cmake = "",
    [string]$Work = (Join-Path $env:TEMP "j2me-native-tests")
)

$ErrorActionPreference = "Stop"
$port = Split-Path -Parent $PSScriptRoot

. (Join-Path $PSScriptRoot "test-common.ps1")

New-Item -ItemType Directory -Force $Work | Out-Null
$cm = Find-Cmake
$build = Join-Path $Work "build"
$log = Join-Path $Work "build-log.txt"
$enginePort = $port -replace '\\', '/'
$src = Join-Path $PSScriptRoot "native"
if ((Invoke-Quiet $cm @("-S", $src, "-B", $build, "-DENGINE_PORT=$enginePort") $log) -ne 0) { throw "configure failed (see $log)" }
if ((Invoke-Quiet $cm @("--build", $build, "--config", "Release") "$log.build") -ne 0) { throw "build failed (see $log.build)" }
$warnings = (Select-String -Path "$log.build" -Pattern "warning C\d+|error C\d+|warning:|error:" | Measure-Object).Count

$failed = 0
foreach ($t in @("smf_test", "seq_test", "tone_test", "m3g_test", "png_test", "sf2_test")) {
    $exe = (Get-ChildItem -Recurse -Filter "$t.exe" $build | Select-Object -First 1).FullName
    if (-not $exe -and $t -eq "sf2_test") { Write-Output "sf2_test skipped: no third_party\tsf.h"; continue }
    $out = Join-Path $Work "$t.txt"
    $rc = Invoke-Quiet $exe @($Work) $out
    Get-Content $out | ForEach-Object { Write-Output $_ }
    if ($rc -ne 0) { $failed++ }
}
$rmsDir = Join-Path $Work "rms"
if (Test-Path $rmsDir) { Remove-Item -Recurse -Force $rmsDir }
$exe = (Get-ChildItem -Recurse -Filter "rms_test.exe" $build | Select-Object -First 1).FullName
$out = Join-Path $Work "rms_test.txt"
if ((Invoke-Quiet $exe @($rmsDir) $out) -ne 0) { $failed++ }
Get-Content $out | ForEach-Object { Write-Output $_ }
Write-Output "compiler warnings: $warnings"
if ($failed -gt 0) { Write-Output "$failed native test program(s) failed"; exit 1 }
Write-Output "native tests passed"
