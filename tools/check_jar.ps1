# Tells a player whether their JAR works with a port, before anything is downloaded or built. No network, nothing changed
# outside the build folder. Called by build.bat when GAME_VERSIONS is set; works on environment variables:
#   GAME_TITLE, GAME_MIDLET   name of the game and class of its MIDlet
#   GAME_FILES                entries that every version of the game has, separated by spaces (e.g. "r0 l0")
#   GAME_VERSIONS             the port's list of versions (format: docs\JAR-CHECK.md)
#   GAME_ROOT, GAME_DATA      folder of the port; folder (or file) with the JAR, instead of the port's folder
#   BUILD_ARGS, BUILD_DIR     arguments of the port's build.bat as typed, and the folder they were typed in
#   BUILD_CMDLINE             command line that started cmd.exe
#   GAME_STAGED               where to copy the accepted JAR for the build
# Exit code: 0 = copied, go on; 1 = stop, the reason has been printed.
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'jar_info.ps1')
. (Join-Path $PSScriptRoot 'jar_answer.ps1')
$root = [IO.Path]::GetFullPath($env:GAME_ROOT)
if ($env:BUILD_DIR) { Set-Location -LiteralPath $env:BUILD_DIR }

# Files named on the command line. A JAR dropped on build.bat comes without quotes when its path has no space, and
# then "&" cuts the arguments: the command line of cmd.exe (cmd /c ""<build.bat>" <arguments>") still has it whole.
function Get-NamedFiles {
	$text = $env:BUILD_ARGS
	if ($env:BUILD_CMDLINE -match '/c\s+""([^"]+)"(.*)"\s*$') {
		$rest = $Matches[2]
		if ($Matches[1] -eq (Join-Path $root 'build.bat')) { $text = $rest }
	}
	foreach ($m in [regex]::Matches([string]$text, '"([^"]*)"|[^\s"]+')) {
		$value = $m.Value.Trim('"')
		if ($value -and @('debug', 'clean', 'msvc') -notcontains $value) { $value }
	}
}

function Stop-Check([string[]] $lines) {
	Write-Host ''
	$lines | ForEach-Object { Write-Host $_ }
	exit 1
}

function Get-JarsOf([string] $folder) {
	return @(Get-ChildItem -LiteralPath $folder -File | Where-Object { $_.Extension -eq '.jar' } | Sort-Object Name |
		ForEach-Object { $_.FullName })
}

function Select-Candidates {
	$named = @(Get-NamedFiles)
	if ($named.Count -gt 1) { Stop-Check 'Please give one file at a time.' }
	$place = if ($named.Count -eq 1) { $named[0] } elseif ($env:GAME_DATA) { $env:GAME_DATA } else { $root }
	if (Test-Path -LiteralPath $place -PathType Leaf) { return , @((Resolve-Path -LiteralPath $place).ProviderPath) }
	if (-not (Test-Path -LiteralPath $place)) { Stop-Check "File not found: $place" }
	$jars = Get-JarsOf $place
	if ($jars.Count -eq 0) {
		Stop-Check "No game found in $place", '',
			"Drag your own copy of $($env:GAME_TITLE) (a .jar file, with any name) and drop it on build.bat,",
			'or copy it into this folder and start build.bat again.'
	}
	return , $jars
}

function Write-Answer($answer) {
	$color = @{ Compatible = 'Green'; 'Not tested' = 'Yellow'; 'Not compatible' = 'Red' }[$answer.Verdict]
	Write-Host ''
	Write-Host "$($answer.Verdict): $($answer.What)" -ForegroundColor $color
	Write-Host "  $($answer.Info.Path)"
	$answer.Text | ForEach-Object { Write-Host $_ }
}

# One file: its answer. Several: the only one that can be built, or a list and a request to choose.
function Select-Answer([string[]] $jars) {
	$answers = @(foreach ($jar in $jars) { Get-JarAnswer (Read-JarInfo $jar) })
	if ($answers.Count -eq 1) { return $answers[0] }
	$usable = @($answers | Where-Object { $_.Verdict -ne 'Not compatible' })
	if (@($usable | ForEach-Object { $_.Info.Fingerprint } | Select-Object -Unique).Count -eq 1) { return $usable[0] }
	Write-Host ''
	Write-Host 'There is more than one JAR here:'
	foreach ($a in $answers) { Write-Host "  $(Split-Path -Leaf $a.Info.Path)  -  $($a.Verdict): $($a.What)" }
	if ($usable.Count -gt 0) { Stop-Check 'Drag the one you want to play and drop it on build.bat.' }
	Stop-Check 'None of them works with this port. Drop one of them on build.bat to read why.'
}

$answer = Select-Answer (Select-Candidates)
Write-Answer $answer
if ($answer.Verdict -eq 'Not compatible') { exit 1 }
if ($root -match '[&%^;]') {
	Stop-Check "But the port cannot be built in this folder: $root",
		'The build tools do not work with & % ^ or ; in its path. Rename the folder or move it, and try again.'
}
if ($answer.Verdict -eq 'Not tested') {
	Write-Host 'Try it anyway? (y/N) ' -NoNewline
	if ([Console]::In.ReadLine() -notmatch '^\s*y') { Stop-Check 'Stopped. Nothing was downloaded or built.' }
}
New-Item -ItemType Directory -Force (Split-Path -Parent $env:GAME_STAGED) | Out-Null
[IO.File]::Copy($answer.Info.Path, $env:GAME_STAGED, $true)
Write-Host ''
exit 0
