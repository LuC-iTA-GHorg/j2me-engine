# Reads what identifies a game JAR: manifest, MIDlet classes, names of the entries, SHA-256 and fingerprint.
# Dot-sourced by check_jar.ps1 (the answer of a port's build.bat) and jar_fingerprint.ps1 (lines for versions.txt).
#
# The fingerprint of the game files is defined in docs\JAR-CHECK.md, section 4. Entry names without the UTF-8 flag are read
# as ISO 8859-1, so it does not depend on the PC's language.
# No Add-Type (some antivirus programs block the DLL it compiles): the assembly comes with Windows.
[void][Reflection.Assembly]::LoadWithPartialName('System.IO.Compression')

function ConvertTo-Hex([byte[]] $bytes) {
	return [BitConverter]::ToString($bytes).Replace('-', '').ToLowerInvariant()
}

# Text of a JAR as it may be shown: no control characters (the file is untrusted), at most 80 characters.
function ConvertTo-Shown([string] $text) {
	$clean = ($text -replace '\p{C}', ' ').Trim()
	if ($clean.Length -gt 80) { $clean = $clean.Substring(0, 80) + '...' }
	return $clean
}

function Read-Entry($entry) {
	$memory = New-Object IO.MemoryStream
	$stream = $entry.Open()
	try { $stream.CopyTo($memory) } finally { $stream.Dispose() }
	if ($memory.Length -ne $entry.Length) { throw "wrong length: $($entry.FullName)" }
	return , $memory.ToArray()
}

# The .jar files of a folder (not of the folders inside it), by name.
function Get-JarsOf([string] $folder) {
	return @(Get-ChildItem -LiteralPath $folder -File | Where-Object { $_.Extension -eq '.jar' } | Sort-Object Name |
		ForEach-Object { $_.FullName })
}

# "<MIDlet-Name>, version <MIDlet-Version>", as shown to the player and written in a port's list.
function Get-JarLabel($info) {
	$name = ConvertTo-Shown $info.Manifest['MIDlet-Name']
	$version = ConvertTo-Shown $info.Manifest['MIDlet-Version']
	if ($version) { return "$name, version $version" }
	return $name
}

# Main attributes of a manifest (names in any case; a line that starts with a space continues the one before).
function ConvertFrom-Manifest([byte[]] $bytes) {
	$text = [Text.Encoding]::UTF8.GetString($bytes).TrimStart([char]0xFEFF) -replace "`r`n?", "`n" -replace "`n ", ''
	$values = @{}
	foreach ($line in $text.Split("`n")) {
		$colon = $line.IndexOf(':')
		if ($colon -gt 0) { $values[$line.Substring(0, $colon).Trim()] = $line.Substring($colon + 1).Trim() }
	}
	return $values
}

# "MIDlet-<n>: name, icon, class": the classes of all the MIDlets of the suite.
function Get-MidletClasses($manifest) {
	foreach ($key in $manifest.Keys) {
		if ($key -match '^MIDlet-\d+$') { $manifest[$key].Split(',')[-1].Trim() }
	}
}

function Read-JarEntries($zip, $info) {
	$sha = [Security.Cryptography.SHA256]::Create()
	$lines = New-Object Collections.Generic.List[string]
	foreach ($entry in $zip.Entries) {
		$name = $entry.FullName
		if ($name.EndsWith('/')) { continue }
		$bytes = Read-Entry $entry
		[void]$info.Names.Add($name)
		if ($name -eq 'META-INF/MANIFEST.MF') { $info.Manifest = ConvertFrom-Manifest $bytes }
		if ($name -like 'META-INF/*') { continue }
		if ($name -like '*.class') { $info.Classes.Add([Text.Encoding]::ASCII.GetString($bytes)) }
		$lines.Add((ConvertTo-Hex $sha.ComputeHash($bytes)) + '  ' + $name + "`n")
	}
	$sorted = $lines.ToArray()
	[Array]::Sort($sorted, [StringComparer]::Ordinal)
	$info.Fingerprint = ConvertTo-Hex $sha.ComputeHash([Text.Encoding]::UTF8.GetBytes(-join $sorted))
}

# Everything about one file. Readable is false when it is not a zip file or an entry cannot be unpacked.
function Read-JarInfo([string] $path) {
	$info = @{ Path = $path; Readable = $false; Manifest = @{}; Midlets = @(); Fingerprint = ''; Sha256 = ''
		Names = New-Object Collections.Generic.HashSet[string]; Classes = New-Object Collections.Generic.List[string] }
	$file = $null
	try {
		$file = [IO.File]::Open($path, 'Open', 'Read', 'ReadWrite')
		$info.Sha256 = ConvertTo-Hex ([Security.Cryptography.SHA256]::Create().ComputeHash($file))
		$file.Position = 0
		$zip = New-Object IO.Compression.ZipArchive($file, [IO.Compression.ZipArchiveMode]::Read, $true, [Text.Encoding]::GetEncoding(28591))
		Read-JarEntries $zip $info
		$info.Midlets = @(Get-MidletClasses $info.Manifest)
		$info.Readable = $true
	} catch {
		$info.Problem = $_.Exception.GetBaseException().Message
	} finally {
		if ($file) { $file.Dispose() }
	}
	return $info
}
