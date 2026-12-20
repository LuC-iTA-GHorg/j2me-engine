<#
test-common.ps1 - helpers shared by run-tests.ps1, run-native-tests.ps1 and run-device-tests.ps1 (dot-sourced).
Find-Cmake reads the -Cmake parameter of the calling script.
#>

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

# Runs a program without a window; stdout goes to $out, stderr to $err (default: $out.err). Returns the exit code.
function Invoke-Quiet([string]$exe, [string[]]$arguments, [string]$out, [string]$err = "$out.err") {
    $opts = @{ FilePath = $exe; NoNewWindow = $true; Wait = $true; PassThru = $true
        RedirectStandardOutput = $out; RedirectStandardError = $err }
    if ($arguments.Count -gt 0) {
        $opts.ArgumentList = $arguments | ForEach-Object { if ($_ -match '\s') { '"' + $_ + '"' } else { $_ } }
    }
    return (Start-Process @opts).ExitCode
}

function Read-Lines([string]$path) {
    $text = [IO.File]::ReadAllText($path, [Text.Encoding]::UTF8)
    return ($text -replace "`r`n", "`n").TrimEnd("`n").Split("`n")
}
