# The three answers of check_jar.ps1 about one JAR: Compatible, Not tested, Not compatible (docs\JAR-CHECK.md).
# Get-JarAnswer returns Verdict, What (game and version), Text (lines for the player) and Info (jar_info.ps1).

# Lines of the port's list: "<kind> | <value> | ...", as arrays; empty lines and lines that start with # are comments.
function Read-VersionList([string] $kind) {
	foreach ($line in [IO.File]::ReadAllLines($env:GAME_VERSIONS)) {
		$fields = @($line.Split('|') | ForEach-Object { $_.Trim() })
		if (-not $line.StartsWith('#') -and $fields[0] -eq $kind) { , $fields }
	}
}

function ConvertTo-Letters([string] $text) {
	return ($text.ToLowerInvariant() -replace '[^a-z0-9]', '')
}

function Test-NameHas($info, [string] $title) {
	return (ConvertTo-Letters $info.Manifest['MIDlet-Name']).Contains((ConvertTo-Letters $title))
}

# The class of the MIDlet must be there. A repacked copy may have another name or start another class, so two of these
# three are enough: the name of the game, the class in the manifest, the files of the game.
function Test-IsGame($info, [string] $title, [string] $class, [string] $files) {
	if (-not $info.Names.Contains("$class.class")) { return $false }
	$missing = @($files.Split(' ') | Where-Object { -not $info.Names.Contains($_) })
	$signs = @((Test-NameHas $info $title), ($info.Midlets -ccontains $class), ($missing.Count -eq 0))
	return @($signs | Where-Object { $_ }).Count -ge 2
}

# .NET does not compare the CRC of the entries; tar.exe of Windows 10 does. Only its message about a CRC counts.
function Test-CrcError([string] $path) {
	$tar = Join-Path $env:SystemRoot 'System32\tar.exe'
	if (-not (Test-Path -LiteralPath $tar)) { return $false }
	$start = New-Object Diagnostics.ProcessStartInfo $tar, "-xOf `"$path`""
	$start.UseShellExecute = $false
	$start.RedirectStandardOutput = $true
	$start.RedirectStandardError = $true
	$process = [Diagnostics.Process]::Start($start)
	$errors = $process.StandardError.ReadToEndAsync()
	$process.StandardOutput.BaseStream.CopyTo([IO.Stream]::Null)
	return $errors.Result -match 'CRC'
}

function New-Answer($info, [string] $verdict, [string] $what, [string[]] $text) {
	return @{ Info = $info; Verdict = $verdict; What = $what; Text = $text }
}

function New-Refusal($info, [string] $what, [string] $reason, [string] $advice) {
	return New-Answer $info 'Not compatible' $what @("Why: $reason", "What to do: $advice")
}

function Get-UnreadableAnswer($info) {
	$advice = "use a complete copy of $($env:GAME_TITLE) for Java phones, a .jar file."
	if ([IO.Path]::GetExtension($info.Path) -eq '.jad') {
		return New-Refusal $info 'this is a .jad file' 'a .jad only describes a game, the game itself is in a .jar.' 'use the .jar file.'
	}
	return New-Refusal $info 'this file cannot be read' 'it is damaged, only partly downloaded, or not a JAR at all.' $advice
}

# A readable zip that is not this game: the other game of the same engine, another phone game, or no phone game.
function Get-OtherGameAnswer($info, [string] $what) {
	$title = $env:GAME_TITLE
	foreach ($other in @(Read-VersionList 'other')) {
		if (Test-IsGame $info $other[1] $other[2] $other[3]) {
			return New-Refusal $info $what "this is $($other[1]), and this port only plays $title." "use the $($other[1]) port: $($other[4])"
		}
	}
	$advice = "use a copy of $title. The README lists the versions that were tested."
	if ($info.Midlets.Count -eq 0) {
		$inner = @($info.Names | Where-Object { $_ -like '*.jar' })
		if ($inner.Count -gt 0) {
			$name = ConvertTo-Shown $inner[0]
			return New-Refusal $info 'this is an archive, not the game' "the game is inside it: $name" "extract $name and use that file."
		}
		return New-Refusal $info 'this is not a Java phone game' 'it has no MIDlet, the program that a Java phone starts.' $advice
	}
	if (Test-NameHas $info $title) {
		return New-Refusal $info $what "the name is similar, but the program inside is not the $title that this port plays." $advice
	}
	return New-Refusal $info $what "this is another game, and this port only plays $title." $advice
}

# Reason for which the port refuses this version of the right game, or nothing.
function Get-RefusedReason($info) {
	foreach ($rule in @(Read-VersionList 'refuse-name')) {
		if ([string]$info.Manifest['MIDlet-Name'] -like $rule[1]) { return $rule[2] }
	}
	foreach ($rule in @(Read-VersionList 'refuse-uses')) {
		if (@($info.Classes | Where-Object { $_.Contains($rule[1]) }).Count -gt 0) { return $rule[2] }
	}
}

function Get-JarAnswer($info) {
	if (-not $info.Readable) { return Get-UnreadableAnswer $info }
	foreach ($known in @(Read-VersionList 'tested')) {
		if (@($info.Fingerprint, $info.Sha256) -contains $known[1]) {
			return New-Answer $info 'Compatible' $known[2] @('This copy was tested with this port.')
		}
	}
	$name = ConvertTo-Shown $info.Manifest['MIDlet-Name']
	$version = ConvertTo-Shown $info.Manifest['MIDlet-Version']
	$what = if ($version) { "$name, version $version" } else { $name }
	if (-not (Test-IsGame $info $env:GAME_TITLE $env:GAME_MIDLET $env:GAME_FILES)) { return Get-OtherGameAnswer $info $what }
	$reason = Get-RefusedReason $info
	if ($reason) {
		return New-Refusal $info $what $reason "use another version of $($env:GAME_TITLE). The README lists the ones that were tested."
	}
	if (Test-CrcError $info.Path) { return Get-UnreadableAnswer $info }
	return New-Answer $info 'Not tested' $what @("This is $($env:GAME_TITLE), but this exact copy is not in the list of the tested ones.",
		'It may work, work only in part, or fail to build or to start. Your file is not changed.')
}
