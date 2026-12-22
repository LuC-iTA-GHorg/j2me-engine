# Downloads and unpacks into tools\ the portable tools of the engine, checking SHA-256. Nothing is installed
# on the system: everything stays in tools\ (the original archives in tools\_downloads\, ignored by git).
#
#   powershell -ExecutionPolicy Bypass -File tools\setup_tools.ps1             (everything, asks first)
#   powershell -ExecutionPolicy Bypass -File tools\setup_tools.ps1 -Only build (only what build.bat needs)
#   powershell -ExecutionPolicy Bypass -File tools\setup_tools.ps1 -Only test  (only the JDK of the tests)
#   powershell -ExecutionPolicy Bypass -File tools\setup_tools.ps1 -Only compare (only FreeJ2ME-Plus, to compare)
#   ... -Yes   do not ask for confirmation (the list is still printed)
#
# Before any download the script prints, for every file, its name, URL, size and expected SHA-256 and waits
# for "y". After the download it compares the SHA-256 and stops on any difference, before unpacking or
# running anything. The folder J2ME_TOOLS (environment variable) replaces tools\ as destination.
# Groups: "build" = w64devkit (GCC, make, CMake, Ninja), SDL2, SoundFont, tsf.h; "test" = JDK for port\tests;
# "compare" = FreeJ2ME-Plus (a reference emulator, only to compare behaviour; the port never needs it).
# tsf.h (Base = engine) is saved in port\third_party\ of the engine, not in tools\ (it is ignored by git).
# Hashes are the ones GitHub and the vendors publish for each release asset.
param(
	[ValidateSet('all', 'build', 'test', 'compare')] [string] $Only = 'all',
	[switch] $Yes
)
$ErrorActionPreference = 'Stop'
$tools = if ($env:J2ME_TOOLS) { $env:J2ME_TOOLS } else { Split-Path -Parent $MyInvocation.MyCommand.Path }
$dl = Join-Path $tools '_downloads'
$engine = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)

# Kind: sfx7z = self-extracting 7-Zip, zip = archive (Top = folder inside the archive, '' = none), file = a single file.
$items = @(
	@{ Group = 'build'; Name = 'w64devkit 2.10.1 (GCC, make, CMake, Ninja, binutils; Unlicense)'; Dest = 'w64devkit'; Kind = 'sfx7z'
	   Url = 'https://github.com/skeeto/w64devkit/releases/download/v2.10.1/w64devkit-x64-2.10.1.7z.exe'
	   File = 'w64devkit-x64-2.10.1.7z.exe'; Size = 67263552
	   Sha = 'add1edf984ce4d473cfeb7c52e0ab38db73a855bba6c7f564d5e16648eb2896a' },
	@{ Group = 'build'; Name = 'SDL2 2.32.10 for MinGW (zlib)'; Dest = 'SDL2'; Kind = 'zip'; Top = 'SDL2-2.32.10'
	   Url = 'https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-devel-2.32.10-mingw.zip'
	   File = 'SDL2-devel-2.32.10-mingw.zip'; Size = 14260563
	   Sha = 'f15cff5fca62ec9381a016ef1d42a95c638cd72d2f226ba5781c76fe43dbd1ac' },
	@{ Group = 'build'; Name = 'GeneralUser GS v2.0 SoundFont for the MIDI music (GeneralUser GS License)'
	   Music = $true; Dest = 'soundfont\GeneralUser-GS.sf2'; Kind = 'file'
	   Url = 'https://raw.githubusercontent.com/mrbumpy409/GeneralUser-GS/684543d5e5efaef08d02be50dcda8d552478fa60/GeneralUser-GS.sf2'
	   File = 'GeneralUser-GS.sf2'; Size = 32319396
	   Sha = '9575028c7a1f589f5770fccc8cff2734566af40cd26ed836944e9a5152688cfe' },
	@{ Group = 'build'; Name = 'tsf.h, TinySoundFont (MIT), saved in port\third_party\ of the engine'
	   Music = $true; Base = 'engine'; Dest = 'port\third_party\tsf.h'; Kind = 'file'
	   Url = 'https://raw.githubusercontent.com/schellingb/TinySoundFont/853a0a171759f1ddba0de1442133a75912bbeffa/tsf.h'
	   File = 'tsf.h'; Size = 92719
	   Sha = '70d55963c98f60ebb81518eaa1f25d46888d5180eb5f5289fd6b74ffc177d197' },
	# FreeJ2ME-Plus is a NIGHTLY: the release asset is replaced at every new build, so its size and SHA-256 change
	# and this entry goes stale. The check then fails BEFORE unpacking anything; update Size and Sha by hand
	# (after looking at the new file) and delete tools\_downloads\freej2me_plus-nightly.zip.
	@{ Group = 'compare'; Name = 'FreeJ2ME-Plus nightly (GPLv3 emulator, only to compare; the hash changes at every build)'
	   Dest = 'freej2me'; Kind = 'zip'; Top = ''
	   Url = 'https://github.com/TASEmulators/freej2me-plus/releases/download/nightlies/freej2me_plus-nightly.zip'
	   File = 'freej2me_plus-nightly.zip'; Size = 2630278
	   Sha = '297d9f0e80791ffad19bb0578e9c03f2da15261957ea925e957e6b339d19e1a8' },
	@{ Group = 'test'; Name = 'Eclipse Temurin JDK 21.0.12.1+1 (GPLv2 + Classpath Exception), only for port\tests'; Dest = 'jdk'
	   Kind = 'zip'; Top = 'jdk-21.0.12.1+1'
	   Url = 'https://github.com/adoptium/temurin21-binaries/releases/download/jdk-21.0.12.1%2B1/OpenJDK21U-jdk_x64_windows_hotspot_21.0.12.1_1.zip'
	   File = 'OpenJDK21U-jdk_x64_windows_hotspot_21.0.12.1_1.zip'; Size = 205073461
	   Sha = 'f9d6e191ab098c0d416e7d588a24420a8621cd2f4720dab2459b8b7b2d2d8b4e' }
)

# GAME_MUSIC=none (set by the build.bat of a game without MIDI music): neither the SoundFont nor tsf.h
function Test-Wanted($item) {
	if ($item.Music -and $env:GAME_MUSIC -eq 'none') { return $false }
	return ($Only -eq 'all') -or ($item.Group -eq $Only)
}

function Get-Dest($item) {
	$base = if ($item.Base -eq 'engine') { $engine } else { $tools }
	return Join-Path $base $item.Dest
}

function Test-Present($item) {
	return Test-Path (Get-Dest $item)
}

function Show-List($todo) {
	Write-Host "To be installed in $tools (archives in _downloads\; tsf.h in $engine\port\third_party):"
	foreach ($t in $todo) {
		$have = Test-Path (Join-Path $dl $t.File)
		Write-Host ("  - {0}`n      size {1:N1} MB{2}" -f $t.Name, ($t.Size / 1MB), $(if ($have) { ', already downloaded' } else { '' }))
		Write-Host "      URL     $($t.Url)"
		Write-Host "      SHA-256 $($t.Sha)"
	}
}

function Get-Archive($t) {
	$arc = Join-Path $dl $t.File
	if (-not (Test-Path $arc)) {
		Write-Host "Downloading $($t.File)..."
		# curl.exe (Windows 10 1803+) is much faster than Invoke-WebRequest on large files
		& curl.exe -L --fail --silent --show-error -o $arc $t.Url
		if ($LASTEXITCODE -ne 0) { throw "download failed: $($t.Url)" }
	}
	$h = (Get-FileHash -Algorithm SHA256 $arc).Hash.ToLower()
	if ($h -ne $t.Sha) {
		throw "SHA-256 mismatch for $($t.File): $h (expected $($t.Sha)). The file stays in _downloads for inspection; nothing was unpacked."
	}
	Write-Host "  SHA-256 verified: $($t.File)"
	return $arc
}

function Expand-ZipTo($arc, $t) {
	$tmp = Join-Path $dl ('_x_' + $t.Dest)
	if (Test-Path $tmp) { Remove-Item -Recurse -Force $tmp }
	New-Item -ItemType Directory -Force $tmp | Out-Null
	# bsdtar of Windows 10+ also reads zip files and is much faster; otherwise Expand-Archive
	$bsdtar = Join-Path $env:SystemRoot 'System32\tar.exe'
	$ok = $false
	if (Test-Path $bsdtar) { & $bsdtar -xf $arc -C $tmp; $ok = $LASTEXITCODE -eq 0 }
	if (-not $ok) { Expand-Archive -Path $arc -DestinationPath $tmp -Force }
	$src = if ($t.Top) { Join-Path $tmp $t.Top } else { $tmp }
	Move-Item $src (Get-Dest $t)
	if (Test-Path $tmp) { Remove-Item -Recurse -Force $tmp }
}

function Install-Item($t) {
	$arc = Get-Archive $t
	$dest = Get-Dest $t
	switch ($t.Kind) {
		'file' {
			New-Item -ItemType Directory -Force (Split-Path -Parent $dest) | Out-Null
			Copy-Item $arc $dest
		}
		'zip' { Expand-ZipTo $arc $t }
		'sfx7z' {
			# self-extracting 7-Zip archive: -o destination folder, -y no questions
			$p = Start-Process -FilePath $arc -ArgumentList "-o`"$tools`"", '-y' -Wait -PassThru -NoNewWindow
			if ($p.ExitCode -ne 0) { throw "extraction failed: $($t.File)" }
		}
	}
	Write-Host "  installed in $($t.Dest)"
}

$todo = @($items | Where-Object { (Test-Wanted $_) -and -not (Test-Present $_) })
if ($todo.Count -eq 0) {
	Write-Host 'Tools already present: nothing to download.'
	exit 0
}
Show-List $todo
$need = @($todo | Where-Object { -not (Test-Path (Join-Path $dl $_.File)) })
if ($need.Count -gt 0 -and -not $Yes) {
	$ans = Read-Host 'Download the files listed above? (y/N)'
	# With no input at all Read-Host returns nothing, and nothing -notmatch is false: the text "" means no
	if ([string]$ans -notmatch '^[yY]') { Write-Host 'Cancelled.'; exit 1 }
}
New-Item -ItemType Directory -Force $dl | Out-Null
foreach ($t in $todo) { Install-Item $t }
Write-Host 'Done.'
