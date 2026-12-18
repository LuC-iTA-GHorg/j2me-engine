# Downloads and unpacks into tools\ the portable tools of the engine, checking SHA-256. Nothing is installed
# on the system: everything stays in tools\ (the original archives in tools\_downloads\, ignored by git).
#
#   powershell -ExecutionPolicy Bypass -File tools\setup_tools.ps1             (everything, asks first)
#   powershell -ExecutionPolicy Bypass -File tools\setup_tools.ps1 -Only build (only what build.bat needs)
#   powershell -ExecutionPolicy Bypass -File tools\setup_tools.ps1 -Only test  (only the JDK of the tests)
#   ... -Yes   do not ask for confirmation (the list is still printed)
#
# Before any download the script prints, for every file, its name, URL, size and expected SHA-256 and waits
# for "y". After the download it compares the SHA-256 and stops on any difference, before unpacking or
# running anything. The folder J2ME_TOOLS (environment variable) replaces tools\ as destination.
# Groups: "build" = w64devkit (GCC, make, CMake, Ninja), SDL2, SoundFont; "test" = JDK for port\tests.
# Hashes are the ones GitHub and the vendors publish for each release asset.
param(
	[ValidateSet('all', 'build', 'test')] [string] $Only = 'all',
	[switch] $Yes
)
$ErrorActionPreference = 'Stop'
$tools = if ($env:J2ME_TOOLS) { $env:J2ME_TOOLS } else { Split-Path -Parent $MyInvocation.MyCommand.Path }
$dl = Join-Path $tools '_downloads'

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
	@{ Group = 'build'; Name = 'SoundFont for the MIDI music'; Dest = 'soundfont'; Kind = 'file'
	   Pending = 'not chosen yet: the audio (MMAPI) module decides the SoundFont, then its URL, size and SHA-256 go here' },
	@{ Group = 'test'; Name = 'Eclipse Temurin JDK 21.0.12.1+1 (GPLv2 + Classpath Exception), only for port\tests'; Dest = 'jdk'
	   Kind = 'zip'; Top = 'jdk-21.0.12.1+1'
	   Url = 'https://github.com/adoptium/temurin21-binaries/releases/download/jdk-21.0.12.1%2B1/OpenJDK21U-jdk_x64_windows_hotspot_21.0.12.1_1.zip'
	   File = 'OpenJDK21U-jdk_x64_windows_hotspot_21.0.12.1_1.zip'; Size = 205073461
	   Sha = 'f9d6e191ab098c0d416e7d588a24420a8621cd2f4720dab2459b8b7b2d2d8b4e' }
)

function Test-Wanted($item) {
	return ($Only -eq 'all') -or ($item.Group -eq $Only)
}

function Test-Present($item) {
	return Test-Path (Join-Path $tools $item.Dest)
}

function Show-List($todo) {
	Write-Host "To be installed in $tools (archives in _downloads\):"
	foreach ($t in $todo) {
		if ($t.Pending) { Write-Host ("  - {0}`n      PENDING, skipped: {1}" -f $t.Name, $t.Pending); continue }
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
	Move-Item $src (Join-Path $tools $t.Dest)
	if (Test-Path $tmp) { Remove-Item -Recurse -Force $tmp }
}

function Install-Item($t) {
	$arc = Get-Archive $t
	$dest = Join-Path $tools $t.Dest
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
$real = @($todo | Where-Object { -not $_.Pending })
if ($real.Count -eq 0) { Write-Host 'Nothing to download yet.'; exit 0 }
$need = @($real | Where-Object { -not (Test-Path (Join-Path $dl $_.File)) })
if ($need.Count -gt 0 -and -not $Yes) {
	$ans = Read-Host 'Download the files listed above? (y/N)'
	if ($ans -notmatch '^[yY]') { Write-Host 'Cancelled.'; exit 1 }
}
New-Item -ItemType Directory -Force $dl | Out-Null
foreach ($t in $real) { Install-Item $t }
Write-Host 'Done.'
