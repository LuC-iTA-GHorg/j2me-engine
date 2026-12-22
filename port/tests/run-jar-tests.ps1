<#
run-jar-tests.ps1 - tests of the check of the player's JAR (tools\check_jar.ps1, docs\JAR-CHECK.md).

Makes small JARs of an invented game and of others, damaged files and folders with difficult names, and runs the real
tools\check_jar.ps1 on them; the last cases start a small build.bat with the command line that Explorer uses for a
dropped file. No game, compiler or JDK needed.

  powershell -ExecutionPolicy Bypass -File port\tests\run-jar-tests.ps1 [-Work <folder>]
#>
param([string]$Work = (Join-Path $env:TEMP "j2me-engine-jar-tests"))

$ErrorActionPreference = "Stop"
$tools = Join-Path (Split-Path -Parent (Split-Path -Parent $PSScriptRoot)) "tools"
. (Join-Path $tools "jar_info.ps1")
$script:failed = 0
$script:cases = New-Object Collections.ArrayList

# A JAR with a manifest (none if $name is empty) and entries given as @{ name = text }.
function New-Jar([string]$path, [string]$name, [string]$class, $entries, [string]$version = "1.0") {
    New-Item -ItemType Directory -Force (Split-Path -Parent $path) | Out-Null
    $file = [IO.File]::Open($path, "Create", "ReadWrite")
    $zip = New-Object IO.Compression.ZipArchive($file, [IO.Compression.ZipArchiveMode]::Create)
    $all = @{} + $entries
    if ($name) { $all["META-INF/MANIFEST.MF"] = "MIDlet-1: $name, /i.png, $class`r`nMIDlet-Name: $name`r`nMIDlet-Version: $version`r`n" }
    foreach ($key in ($all.Keys | Sort-Object)) {
        $stream = $zip.CreateEntry($key, [IO.Compression.CompressionLevel]::NoCompression).Open()
        $bytes = [Text.Encoding]::UTF8.GetBytes($all[$key])
        $stream.Write($bytes, 0, $bytes.Length)
        $stream.Dispose()
    }
    $zip.Dispose()
    $file.Dispose()
    return $path
}

# Starts a command line exactly as given, with $answer typed. The cases run side by side, as many as there are processors;
# each one has its own copy of the accepted JAR ($env:GAME_STAGED). Complete-Cases waits for them and compares.
function Start-Case([string]$case, [string]$exe, [string]$line, [int]$code, [string]$text, [string]$answer = "") {
    while (@($script:cases | Where-Object { -not $_.Process.HasExited }).Count -ge [Environment]::ProcessorCount) { Start-Sleep -Milliseconds 20 }
    $env:GAME_STAGED = Join-Path $Work "staged\$($script:cases.Count)\game.jar"
    $start = New-Object Diagnostics.ProcessStartInfo $exe, $line
    $start.UseShellExecute = $false
    $start.RedirectStandardInput = $true
    $start.RedirectStandardOutput = $true
    $start.WorkingDirectory = $Work
    $process = [Diagnostics.Process]::Start($start)
    $process.StandardInput.WriteLine($answer)
    $process.StandardInput.Close()
    $output = $process.StandardOutput.ReadToEndAsync()
    [void]$script:cases.Add(@{ Name = $case; Process = $process; Output = $output; Code = $code; Text = $text; Staged = $env:GAME_STAGED })
}

function Complete-Cases {
    foreach ($c in $script:cases) {
        $c.Process.WaitForExit()
        $output = $c.Output.Result
        $exit = $c.Process.ExitCode
        $staged = Test-Path -LiteralPath $c.Staged
        if ($exit -eq $c.Code -and $output.Contains($c.Text) -and $staged -eq ($c.Code -eq 0)) { Write-Output "ok   $($c.Name)"; continue }
        $script:failed++
        Write-Output "FAIL $($c.Name): exit $exit, expected $($c.Code) and [$($c.Text)]; JAR copied: $staged; output:`n$output"
    }
}

function Test-Check([string]$case, [string]$arguments, [int]$code, [string]$text, [string]$answer = "") {
    $env:BUILD_ARGS = $arguments
    Start-Case $case "powershell.exe" "-NoProfile -ExecutionPolicy Bypass -File `"$tools\check_jar.ps1`"" $code $text $answer
}

function Set-Port {
    $env:GAME_ROOT = Join-Path $Work "port"
    $env:GAME_TITLE = "Test Bloxx"
    $env:GAME_MIDLET = "Game"
    $env:GAME_FILES = "r0 l0"
    $env:GAME_VERSIONS = Join-Path $env:GAME_ROOT "versions.txt"
    $env:GAME_DATA = ""
    $env:BUILD_CMDLINE = ""
    New-Item -ItemType Directory -Force $env:GAME_ROOT | Out-Null
}

function Test-Answers([string]$good, $game) {
    Test-Check "tested copy" "`"$good`"" 0 "Compatible: Test Bloxx, version 1.0"
    $same = New-Jar "$Work\j\same.jar" "Renamed" "Other" $game "9.9"
    Test-Check "only the manifest differs" $same 0 "Compatible: Test Bloxx, version 1.0"
    $more = New-Jar "$Work\j\more.jar" "Test Bloxx(TM)" "Game" ($game + @{ "extra.txt" = "x" }) "2.0"
    Test-Check "unknown copy, yes" $more 0 "Not tested: Test Bloxx(TM), version 2.0" "y"
    Test-Check "unknown copy, no" $more 1 "Stopped. Nothing was downloaded or built." "n"
    Test-Check "unknown copy, only Enter" $more 1 "Stopped."
    $wrapped = New-Jar "$Work\j\wrapped.jar" "Test Bloxx" "Wrapper" ($game + @{ "Wrapper.class" = "w" })
    Test-Check "repacked with another MIDlet" $wrapped 0 "Not tested:" "yes"
    $sister = New-Jar "$Work\j\sister.jar" "Sister" "Sis" @{ "Sis.class" = "s"; "q" = "q" }
    Test-Check "the other port's game" $sister 1 "use the Sister Bloxx port: https://example.org/sister"
    Test-Check "refused name" (New-Jar "$Work\j\n.jar" "3D Test Bloxx" "Game" ($game + @{ z = "1" })) 1 "Why: it is the 3D edition"
    $uses = New-Jar "$Work\j\u.jar" "Test Bloxx" "Game" ($game + @{ "a.class" = "xx com/maker/3d/Figure" })
    Test-Check "refused library" $uses 1 "Why: it needs another library"
    Test-Check "similar name" (New-Jar "$Work\j\s.jar" "Test Bloxx 2" "Two" @{ "Two.class" = "2" }) 1 "the name is similar"
    $packed = New-Jar "$Work\j\packed.jar" "Another name" "pkg.Game" @{ "pkg/Game.class" = "p"; "r0" = "r"; "l0" = "l" }
    $env:GAME_MIDLET = "pkg/Game"
    Test-Check "MIDlet in a package, another name" $packed 0 "Not tested: Another name" "y"
    $env:GAME_MIDLET = "Game"
    Test-Check "another game" (New-Jar "$Work\j\o.jar" "Snake" "Game" @{ "Game.class" = "s" }) 1 "Why: this is another game"
    Test-Check "a program without MIDlet" (New-Jar "$Work\j\pc.jar" "" "" @{ "Main.class" = "m" }) 1 "this is not a Java phone game"
    Test-Check "an archive with the game inside" (New-Jar "$Work\j\a.zip" "" "" @{ "in/game.jar" = "g" }) 1 "extract in/game.jar"
}

function Test-Damaged([string]$good) {
    $bytes = [IO.File]::ReadAllBytes($good)
    [IO.File]::WriteAllBytes("$Work\j\cut.jar", $bytes[0..([int]($bytes.Length / 2))])
    Test-Check "half a file" "$Work\j\cut.jar" 1 "Not compatible: this file cannot be read"
    [IO.File]::WriteAllText("$Work\j\page.jar", "<html>not found</html>")
    Test-Check "not a zip" "$Work\j\page.jar" 1 "Not compatible: this file cannot be read"
    [IO.File]::WriteAllBytes("$Work\j\empty.jar", @())
    Test-Check "empty file" "$Work\j\empty.jar" 1 "Not compatible: this file cannot be read"
    [IO.File]::WriteAllText("$Work\j\game.jad", "MIDlet-Name: Test Bloxx")
    Test-Check "a .jad" "$Work\j\game.jad" 1 "use the .jar file"
    $at = [Text.Encoding]::ASCII.GetString($bytes).IndexOf("game class")
    $bytes[$at] = 0x58
    [IO.File]::WriteAllBytes("$Work\j\crc.jar", $bytes)
    Test-Check "one wrong byte (CRC)" "$Work\j\crc.jar" 1 "Not compatible: this file cannot be read" "y"
}

# A folder with copies of the given JARs (name in the folder = source).
function New-Folder([string]$name, $files) {
    $folder = (New-Item -ItemType Directory -Force "$Work\places\$name").FullName
    foreach ($key in $files.Keys) { Copy-Item $files[$key] (Join-Path $folder $key) }
    return $folder
}

function Test-Places([string]$good) {
    $same = "$Work\j\same.jar"
    $snake = "$Work\j\o.jar"
    Test-Check "no JAR" "" 1 "No game found in"
    Test-Check "missing file" "`"$Work\j\no such.jar`"" 1 "File not found:"
    Test-Check "two files" "a.jar b.jar" 1 "one file at a time"
    $env:GAME_DATA = New-Folder "one" @{ "one.jar" = $good }
    Test-Check "GAME_DATA, mode words are not files" "debug" 0 "Compatible:"
    $env:GAME_DATA = New-Folder "same" @{ "one.jar" = $good; "snake.jar" = $snake; "two.jar" = $same }
    Test-Check "the only game among several files" "" 0 "one.jar"
    $env:GAME_DATA = New-Folder "two" @{ "one.jar" = $good; "more.jar" = "$Work\j\more.jar" }
    Test-Check "two different copies" "" 1 "Drag the one you want to play"
    $env:GAME_DATA = New-Folder "none" @{ "snake.jar" = $snake; "pc.jar" = "$Work\j\pc.jar" }
    Test-Check "several files, none good" "" 1 "None of them works"
    $env:GAME_DATA = ""
}

# cmd /c ""<build.bat>" <path>": Explorer quotes a dropped path only when it has a space.
function Test-Drops([string]$good) {
    $bat = Join-Path $env:GAME_ROOT "build.bat"
    $lines = @("@echo off", "setlocal DisableDelayedExpansion", "set BUILD_ARGS=%*", "setlocal EnableDelayedExpansion",
        "set `"BUILD_CMDLINE=!cmdcmdline!`"", "powershell -NoProfile -ExecutionPolicy Bypass -File `"$tools\check_jar.ps1`"", "exit %ERRORLEVEL%")
    [IO.File]::WriteAllLines($bat, $lines)
    foreach ($name in "plain", "with space", "a&b", "a & b", "wow!", "it(1)", "copy (2) & more!", "100%", "x^y", "a,b;c=d", "[1]", "per$([char]0xF2)") {
        $folder = New-Item -ItemType Directory -Force -Path "$Work\drop\$name"
        $jar = Join-Path $folder.FullName "$name.jar"
        [IO.File]::Copy($good, $jar, $true)
        $path = if ($name.Contains(" ")) { "`"$jar`"" } else { $jar }
        Start-Case "dropped: $name" "cmd.exe" "/c `"`"$bat`" $path`"" 0 "Compatible:"
    }
}

if (Test-Path $Work) { Remove-Item -Recurse -Force $Work }
Set-Port
$game = @{ "Game.class" = "game class"; "r0" = "r"; "l0" = "l" }
$good = New-Jar "$Work\j\good game.jar" "Test Bloxx" "Game" $game
[IO.File]::WriteAllLines($env:GAME_VERSIONS, @("# comment", "tested | $((Read-JarInfo $good).Fingerprint) | Test Bloxx, version 1.0",
    "other | Sister Bloxx | Sis | q | https://example.org/sister", "refuse-name | 3D Test Bloxx* | it is the 3D edition.",
    "refuse-uses | com/maker/ | it needs another library."))
Test-Answers $good $game
Test-Damaged $good
Test-Places $good
Test-Drops $good
Complete-Cases
Write-Output "$($script:cases.Count) cases, $($script:failed) failures"
if ($script:failed -gt 0) { exit 1 }
