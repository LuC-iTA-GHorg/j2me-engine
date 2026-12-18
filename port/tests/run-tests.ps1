<#
run-tests.ps1 - equivalence tests of the translator and the runtime.

For every tests\java\<Name>.java: javac --release 8, run it with `java` (expected output), translate the
classes with j2c (--main <Name>), build the C with CMake and the runtime, run it, compare stdout line by line.

  powershell -ExecutionPolicy Bypass -File port\tests\run-tests.ps1 -Jdk <JDK folder> [-Cmake <cmake.exe>] [-Work <folder>]

The JDK folder is the one that contains bin\javac.exe (17 or newer). Generated files go to -Work (default: a
folder in %TEMP%); nothing is written inside the repository.
#>
param(
    [Parameter(Mandatory = $true)][string]$Jdk,
    [string]$Cmake = "",
    [string]$Work = (Join-Path $env:TEMP "j2me-engine-tests"),
    [string[]]$Only = @()
)

$ErrorActionPreference = "Stop"
$port = Split-Path -Parent $PSScriptRoot
$tests = Join-Path $PSScriptRoot "java"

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

# Runs a program without a window; stdout and stderr go to files. Returns the exit code.
function Invoke-Quiet([string]$exe, [string[]]$arguments, [string]$out, [string]$err) {
    $opts = @{ FilePath = $exe; NoNewWindow = $true; Wait = $true; PassThru = $true
        RedirectStandardOutput = $out; RedirectStandardError = $err }
    if ($arguments.Count -gt 0) {
        $opts.ArgumentList = $arguments | ForEach-Object { if ($_ -match '\s') { '"' + $_ + '"' } else { $_ } }
    }
    $p = Start-Process @opts
    return $p.ExitCode
}

function Read-Lines([string]$path) {
    $text = [IO.File]::ReadAllText($path, [Text.Encoding]::UTF8)
    return ($text -replace "`r`n", "`n").TrimEnd("`n").Split("`n")
}

function Build-Java([string]$name) {
    $classes = Join-Path $Work "classes\$name"
    New-Item -ItemType Directory -Force $classes | Out-Null
    $log = Join-Path $Work "logs\$name.javac.txt"
    $rc = Invoke-Quiet (Join-Path $Jdk "bin\javac.exe") @("--release", "8", "-nowarn", "-encoding", "UTF-8", "-d", $classes,
        (Join-Path $tests "$name.java")) $log "$log.err"
    if ($rc -ne 0) { throw "javac failed for $name (see $log.err)" }
    $jar = Join-Path $Work "jars\$name.jar"
    $rc = Invoke-Quiet (Join-Path $Jdk "bin\jar.exe") @("cf", $jar, "-C", $classes, ".") "$log.jar" "$log.jar.err"
    if ($rc -ne 0) { throw "jar failed for $name" }
    $expected = Join-Path $Work "expected\$name.txt"
    Invoke-Quiet (Join-Path $Jdk "bin\java.exe") @("-Dstdout.encoding=UTF-8", "-cp", $classes, $name) $expected "$expected.err" | Out-Null
    return $jar
}

function Build-Engine([string]$cm) {
    $b = Join-Path $Work "build-engine"
    $log = Join-Path $Work "logs\engine.txt"
    $rc = Invoke-Quiet $cm @("-S", $port, "-B", $b) $log "$log.err"
    if ($rc -eq 0) { $rc = Invoke-Quiet $cm @("--build", $b, "--config", "Release", "--target", "j2c") "$log.build" "$log.build.err" }
    if ($rc -ne 0) { throw "building j2c failed (see $log.build)" }
    return (Get-ChildItem -Recurse -Filter j2c.exe $b | Select-Object -First 1).FullName
}

function Build-Tests([string]$cm, [string[]]$names) {
    $b = Join-Path $Work "build-tests"
    $log = Join-Path $Work "logs\tests.txt"
    $gen = (Join-Path $Work "gen") -replace '\\', '/'
    $rc = Invoke-Quiet $cm @("-S", $PSScriptRoot, "-B", $b, "-DENGINE_PORT=$($port -replace '\\', '/')", "-DGEN_ROOT=$gen",
        "-DTESTS=$($names -join ';')") $log "$log.err"
    if ($rc -eq 0) { $rc = Invoke-Quiet $cm @("--build", $b, "--config", "Release") "$log.build" "$log.build.err" }
    $warnings = Select-String -Path "$log.build" -Pattern "warning C\d+|error C\d+|warning:|error:" | Measure-Object
    if ($rc -ne 0) { throw "building the tests failed (see $log.build)" }
    return @{ Dir = $b; Warnings = $warnings.Count }
}

function Compare-Test([string]$name, [string]$exe) {
    $actual = Join-Path $Work "actual\$name.txt"
    $rc = Invoke-Quiet $exe @() $actual "$actual.err"
    $want = Read-Lines (Join-Path $Work "expected\$name.txt")
    $got = Read-Lines $actual
    for ($i = 0; $i -lt [Math]::Max($want.Count, $got.Count); $i++) {
        if ($i -ge $want.Count -or $i -ge $got.Count -or $want[$i] -cne $got[$i]) {
            return "FAIL $name (exit $rc): line $($i + 1): expected [$($want[$i])] got [$($got[$i])]"
        }
    }
    if ($rc -ne 0) { return "FAIL ${name}: exit code $rc (see $actual.err)" }
    return "ok   $name ($($want.Count) lines)"
}

foreach ($d in @("classes", "jars", "expected", "actual", "gen", "logs")) { New-Item -ItemType Directory -Force (Join-Path $Work $d) | Out-Null }
$cm = Find-Cmake
$names = Get-ChildItem $tests -Filter *.java | ForEach-Object { $_.BaseName } | Where-Object { $Only.Count -eq 0 -or $Only -contains $_ }
$j2c = Build-Engine $cm
foreach ($n in $names) {
    $jar = Build-Java $n
    $gen = Join-Path $Work "gen\$n"
    if (Test-Path $gen) { Remove-Item -Recurse -Force $gen }
    New-Item -ItemType Directory -Force $gen | Out-Null
    $log = Join-Path $Work "logs\$n.j2c.txt"
    if ((Invoke-Quiet $j2c @($jar, "--out", $gen, "--main", $n) $log "$log.err") -ne 0) { throw "j2c failed for $n (see $log.err)" }
}
$built = Build-Tests $cm $names
$failed = 0
foreach ($n in $names) {
    $exe = (Get-ChildItem -Recurse -Filter "test_$n.exe" $built.Dir | Select-Object -First 1).FullName
    $line = Compare-Test $n $exe
    if ($line.StartsWith("FAIL")) { $failed++ }
    Write-Output $line
}
Write-Output "compiler warnings: $($built.Warnings)"
Write-Output "$($names.Count - $failed) of $($names.Count) tests passed"
if ($failed -gt 0) { exit 1 }
