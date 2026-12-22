param([ValidateSet('dist','work')][string]$Destination = 'dist')
# One command for a release: portable app, matching source, installer, checksums.
# Every output is new; nothing is installed, launched, signed or uploaded.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
python -B (Join-Path $PSScriptRoot 'Package-Share.py') --destination $Destination
if ($LASTEXITCODE) { throw 'Packaging failed' }
$version = (Select-String -LiteralPath (Join-Path $root 'Cargo.toml') -Pattern '^version = "(.+)"').Matches[0].Groups[1].Value
$base = Join-Path $root "$Destination/iPhoneAirMirror-$version"
if ($Destination -eq 'dist') {
    python -B (Join-Path $PSScriptRoot 'Package-Installer.py') --portable $base --output "$base-windows-x64-setup.exe"
    if ($LASTEXITCODE) { throw 'Installer packaging failed' }
}
$lines = Get-Item "$base-windows-x64-setup.exe", "$base-windows-x64-portable.zip", "$base-source.zip" -ErrorAction Ignore |
    ForEach-Object { '{0}  {1}' -f (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant(), $_.Name }
[IO.File]::WriteAllText("$base-SHA256SUMS.txt", ($lines -join "`n") + "`n")
$lines
