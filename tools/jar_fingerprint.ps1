# Prints the "tested" lines of a port's versions.txt for the JARs in a folder (only that folder, not the ones inside it):
#   powershell -ExecutionPolicy Bypass -File tools\jar_fingerprint.ps1 <folder>
# Before each line, comments give every file with that fingerprint, its SHA-256 and its vendor. It only reads. Whether a
# copy was tried is for a person to know: keep the lines of the copies that were played with the port, drop the others.
param([Parameter(Mandatory = $true)] [string] $Folder)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'jar_info.ps1')

$jars = @(Get-ChildItem -LiteralPath $Folder -File | Where-Object { $_.Extension -eq '.jar' } | Sort-Object Name)
if ($jars.Count -eq 0) { Write-Output "No .jar file in $Folder"; exit 1 }
$infos = @(foreach ($jar in $jars) { Read-JarInfo $jar.FullName })
foreach ($bad in ($infos | Where-Object { -not $_.Readable })) {
	Write-Output "# unreadable: $(Split-Path -Leaf $bad.Path): $($bad.Problem)"
}
foreach ($group in ($infos | Where-Object { $_.Readable } | Group-Object { $_.Fingerprint })) {
	foreach ($info in $group.Group) {
		Write-Output "# $(Split-Path -Leaf $info.Path)  SHA-256 $($info.Sha256)  vendor $(ConvertTo-Shown $info.Manifest['MIDlet-Vendor'])"
	}
	$first = $group.Group[0]
	$label = "$(ConvertTo-Shown $first.Manifest['MIDlet-Name']), version $(ConvertTo-Shown $first.Manifest['MIDlet-Version'])"
	Write-Output "tested | $($first.Fingerprint) | $label"
}
