param([Parameter(Mandatory)][string]$Portable)
# Silent install, upgrade and uninstall of a test-only installer. It uses its own
# AppId, creates no shortcuts and stays below this workspace's local folder.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$id = [Guid]::NewGuid().ToString('N').Substring(0, 12)
$area = Join-Path $root "local/installer-test-$id"
$setup = Join-Path $root "work/installer-test-only-$id.exe"
python -B (Join-Path $PSScriptRoot 'Package-Installer.py') --portable $Portable --output $setup --test-install-root $area | Out-Null
if ($LASTEXITCODE) { throw 'Test installer could not be built' }
$app = Join-Path $area 'app'
$exe = Join-Path $app 'iPhoneAirMirror.exe'
$data = Join-Path $area 'data'

function Invoke-Step([string]$Name, [string]$File, [string[]]$Arguments, [int]$Expected = 0) {
    $process = Start-Process -FilePath $File -ArgumentList $Arguments -PassThru -WindowStyle Hidden
    if (-not $process.WaitForExit(60000)) { $process.Kill(); throw "$Name did not finish" }
    if ($process.ExitCode -ne $Expected) { throw "$Name returned $($process.ExitCode), expected $Expected" }
}
function Install([string]$Name, [int]$Expected = 0) {
    Invoke-Step $Name $setup @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', "/LOG=`"$(Join-Path $area "$Name.log")`"") $Expected
}
function Receive([string]$Name) {
    Invoke-Step $Name $exe @('--hidden', '--mute', '--no-discovery', '--bind', '127.0.0.1', '--port', '0', '--seconds', '1', '--data-dir', "`"$data`"")
}

# An unowned folder in the way must be refused and left alone.
New-Item -ItemType Directory -Path $app -Force | Out-Null
Set-Content -LiteralPath (Join-Path $app 'mine.txt') -Value 'keep'
$unowned = Start-Process -FilePath $setup -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART' -PassThru -WindowStyle Hidden
if (-not $unowned.WaitForExit(60000)) { $unowned.Kill(); throw 'Refusal did not finish' }
if ($unowned.ExitCode -eq 0 -or (Test-Path -LiteralPath $exe)) { throw 'Setup wrote into a folder it does not own' }
Remove-Item -LiteralPath (Join-Path $app 'mine.txt')
Remove-Item -LiteralPath $app

Install 'install'
$expected = (Get-Content -LiteralPath (Join-Path $Portable 'BUILD.json') -Raw | ConvertFrom-Json).sha256
if ((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -ne $expected) { throw 'Installed executable differs from the portable build' }
$grant = (Get-Acl -LiteralPath $exe).Sddl
Receive 'first start'
if ((Get-Acl -LiteralPath $exe).Sddl -ne $grant) { throw 'Setup left the decoder permission to the first start' }
$identity = (Get-FileHash -LiteralPath (Join-Path $data 'identity.dpapi') -Algorithm SHA256).Hash

# Upgrade over a beta layout: its bulky leftovers go, everything else stays.
New-Item -ItemType Directory -Path (Join-Path $app 'source/old') -Force | Out-Null
Set-Content -LiteralPath (Join-Path $app 'source/old/file.txt') -Value 'beta'
Set-Content -LiteralPath (Join-Path $app 'installed-SHA256SUMS.txt') -Value 'beta'
Set-Content -LiteralPath (Join-Path $app 'mine.txt') -Value 'keep'
Install 'upgrade'
if ((Test-Path -LiteralPath (Join-Path $app 'source')) -or (Test-Path -LiteralPath (Join-Path $app 'installed-SHA256SUMS.txt'))) { throw 'Beta leftovers remain after upgrade' }
if (-not (Test-Path -LiteralPath (Join-Path $app 'mine.txt'))) { throw 'Upgrade removed a file it does not own' }
Receive 'start after upgrade'

Invoke-Step 'uninstall' (Join-Path $app 'uninstall/unins000.exe') @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART')
$deadline = [DateTime]::UtcNow.AddSeconds(20)
while ((Test-Path -LiteralPath $exe) -and [DateTime]::UtcNow -lt $deadline) { Start-Sleep -Milliseconds 200 }
if (Test-Path -LiteralPath $exe) { throw 'Uninstall left the application behind' }
if (-not (Test-Path -LiteralPath (Join-Path $app 'mine.txt'))) { throw 'Uninstall removed a file it does not own' }
if ((Get-FileHash -LiteralPath (Join-Path $data 'identity.dpapi') -Algorithm SHA256).Hash -ne $identity) { throw 'User data changed' }
Write-Output "PASS: unowned folder refused; install, start, beta-layout upgrade and uninstall; user files and identity kept. Evidence: $area"
