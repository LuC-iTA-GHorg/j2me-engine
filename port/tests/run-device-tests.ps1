<#
run-device-tests.ps1 - tests of the MMAPI, RMS and DeviceControl modules through translated Java programs.

For every tests\device\<Name>.java: javac --release 8 against a jar with the MIDP API (compile only), translate with
j2c (--main <Name>), build with the engine, run, and compare the output with tests\device\<Name>.expected
(or <Name>.run1.expected and <Name>.run2.expected: the program is run twice on the same data folder, to check that
what the first run saved is read by the second). The expected files are written by hand: there is no JVM with
these APIs to compare with.

  powershell -ExecutionPolicy Bypass -File port\tests\run-device-tests.ps1 -Jdk <JDK folder> -MidpApi <jar>
      [-Sdl2 <SDL2 folder>] [-Cmake <cmake.exe>] [-Work <folder>]

-MidpApi is any jar that contains the javax.microedition classes (used by javac only). -Sdl2 builds the engine with
audio output through SDL2 and runs the tests on SDL's "dummy" audio driver (no sound, real time pacing). The record
stores of the runs go to <Work>\data (J2ME_DATADIR); nothing is written inside the repository.
#>
param(
    [Parameter(Mandatory = $true)][string]$Jdk,
    [Parameter(Mandatory = $true)][string]$MidpApi,
    [string]$Sdl2 = "",
    [string]$Cmake = "",
    [string]$Work = (Join-Path $env:TEMP "j2me-device-tests")
)

$ErrorActionPreference = "Stop"
$port = Split-Path -Parent $PSScriptRoot
$tests = Join-Path $PSScriptRoot "device"

function Find-Cmake {
    if ($Cmake) { return $Cmake }
    $onPath = Get-Command cmake -ErrorAction SilentlyContinue
    if ($onPath) { return $onPath.Source }
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $vs = & $vswhere -latest -products * -property installationPath
        $candidate = Join-Path $vs "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
        if (Test-Path $candidate) { return $candidate }
    }
    throw "cmake not found: pass -Cmake <path to cmake.exe>"
}

function Invoke-Quiet([string]$exe, [string[]]$arguments, [string]$out) {
    $opts = @{ FilePath = $exe; NoNewWindow = $true; Wait = $true; PassThru = $true
        RedirectStandardOutput = $out; RedirectStandardError = "$out.err" }
    if ($arguments.Count -gt 0) {
        $opts.ArgumentList = $arguments | ForEach-Object { if ($_ -match '\s') { '"' + $_ + '"' } else { $_ } }
    }
    return (Start-Process @opts).ExitCode
}

function Read-Lines([string]$path) {
    $text = [IO.File]::ReadAllText($path, [Text.Encoding]::UTF8)
    return ($text -replace "`r`n", "`n").TrimEnd("`n").Split("`n")
}

function Compare-Output([string]$name, [string]$actualPath, [string]$expectedPath) {
    $want = Read-Lines $expectedPath
    $got = Read-Lines $actualPath
    for ($i = 0; $i -lt [Math]::Max($want.Count, $got.Count); $i++) {
        if ($i -ge $want.Count -or $i -ge $got.Count -or $want[$i] -cne $got[$i]) {
            return "FAIL ${name}: line $($i + 1): expected [$($want[$i])] got [$($got[$i])]"
        }
    }
    return "ok   $name ($($want.Count) lines)"
}

foreach ($d in @("classes", "jars", "actual", "gen", "logs")) { New-Item -ItemType Directory -Force (Join-Path $Work $d) | Out-Null }
$cm = Find-Cmake
$names = Get-ChildItem $tests -Filter *.java | ForEach-Object { $_.BaseName }

# the translator
$b = Join-Path $Work "build-engine"
$log = Join-Path $Work "logs\engine.txt"
$cfg = @("-S", $port, "-B", $b)
if ($Sdl2) { $cfg += "-DCMAKE_PREFIX_PATH=$($Sdl2 -replace '\\', '/')" }
if ((Invoke-Quiet $cm $cfg $log) -ne 0) { throw "configuring the engine failed (see $log)" }
if ((Invoke-Quiet $cm @("--build", $b, "--config", "Release", "--target", "j2c") "$log.build") -ne 0) { throw "building j2c failed" }
$j2c = (Get-ChildItem -Recurse -Filter j2c.exe $b | Select-Object -First 1).FullName

foreach ($n in $names) {
    $classes = Join-Path $Work "classes\$n"
    New-Item -ItemType Directory -Force $classes | Out-Null
    $log = Join-Path $Work "logs\$n.txt"
    $rc = Invoke-Quiet (Join-Path $Jdk "bin\javac.exe") @("--release", "8", "-nowarn", "-encoding", "UTF-8", "-cp", $MidpApi, "-d", $classes,
        (Join-Path $tests "$n.java")) "$log.javac"
    if ($rc -ne 0) { throw "javac failed for $n (see $log.javac.err)" }
    $jar = Join-Path $Work "jars\$n.jar"
    if ((Invoke-Quiet (Join-Path $Jdk "bin\jar.exe") @("cf", $jar, "-C", $classes, ".") "$log.jar") -ne 0) { throw "jar failed for $n" }
    $gen = Join-Path $Work "gen\$n"
    if (Test-Path $gen) { Remove-Item -Recurse -Force $gen }
    New-Item -ItemType Directory -Force $gen | Out-Null
    if ((Invoke-Quiet $j2c @($jar, "--out", $gen, "--main", $n) "$log.j2c") -ne 0) { throw "j2c failed for $n (see $log.j2c.err)" }
}

$b2 = Join-Path $Work "build-tests"
$log = Join-Path $Work "logs\tests.txt"
$gen = (Join-Path $Work "gen") -replace '\\', '/'
$cfg = @("-S", $tests, "-B", $b2, "-DENGINE_PORT=$($port -replace '\\', '/')", "-DGEN_ROOT=$gen", "-DTESTS=$($names -join ';')")
if ($Sdl2) { $cfg += "-DCMAKE_PREFIX_PATH=$($Sdl2 -replace '\\', '/')" }
if ((Invoke-Quiet $cm $cfg $log) -ne 0) { throw "configuring the tests failed (see $log)" }
if ((Invoke-Quiet $cm @("--build", $b2, "--config", "Release") "$log.build") -ne 0) { throw "building the tests failed (see $log.build)" }
$warnings = (Select-String -Path "$log.build" -Pattern "warning C\d+|error C\d+|warning:|error:" | Measure-Object).Count
if ($Sdl2) {
    Copy-Item (Join-Path $Sdl2 "lib\x64\SDL2.dll") (Join-Path $b2 "Release") -Force
    $env:SDL_AUDIODRIVER = "dummy"
}

$data = Join-Path $Work "data"
if (Test-Path $data) { Remove-Item -Recurse -Force $data }
$env:J2ME_DATADIR = $data
$failed = 0
foreach ($n in $names) {
    $exe = (Get-ChildItem -Recurse -Filter "test_$n.exe" $b2 | Select-Object -First 1).FullName
    $runs = if (Test-Path (Join-Path $tests "$n.run1.expected")) { @("run1", "run2") } else { @("") }
    foreach ($run in $runs) {
        $tag = if ($run) { "$n.$run" } else { $n }
        $actual = Join-Path $Work "actual\$tag.txt"
        $rc = Invoke-Quiet $exe @() $actual
        $line = Compare-Output $tag $actual (Join-Path $tests "$tag.expected")
        if ($rc -ne 0) { $line = "FAIL ${tag}: exit code $rc (see $actual.err)" }
        if ($line.StartsWith("FAIL")) { $failed++ }
        Write-Output $line
    }
}
Write-Output "compiler warnings: $warnings"
Write-Output "$($names.Count) device test program(s), $failed failed run(s)"
if ($failed -gt 0) { exit 1 }
