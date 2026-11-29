param(
    [switch]$Restore,
    [switch]$GameAnimationOrder,
    [string]$Fixture,
    [ValidatePattern('^[A-Za-z0-9_-]{1,80}$')][string]$Target
)
$ErrorActionPreference = 'Stop'
$animationRepo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
$animationPlugin = 'D:\Hypergryph Launcher\games\Endfield Game\plugin'
$animationProbeFolder = if ($GameAnimationOrder) { 'game-animation-order' } else { 'native-animation-probe' }
$animationInstall = Join-Path $animationPlugin "diagnostics\$animationProbeFolder"
$animationDll = Join-Path $animationPlugin 'eff.dll'
$animationReceiptPath = Join-Path $animationInstall 'deployment.json'
$animationProcesses = @(Get-Process -Name Endfield,EndfieldGame,NTEGame -ErrorAction SilentlyContinue)
if ($animationProcesses.Count) { throw 'Exit the game normally before deploying/restoring the animation probe.' }
function AnimationDigest([string]$Path) { (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant() }
function VerifyAnimationProduction([string]$Path) {
    & python (Join-Path $animationRepo 'tools\diagnostics\verify_production_dll.py') $Path
    if ($LASTEXITCODE -ne 0) { throw "Expected a verified production DLL: $Path" }
}
if ($Restore) {
    $animationReceipt = Get-Content -LiteralPath $animationReceiptPath -Raw | ConvertFrom-Json
    if ((AnimationDigest $animationReceipt.backup) -ne $animationReceipt.originalSha256) { throw 'Original DLL backup digest changed.' }
    VerifyAnimationProduction $animationReceipt.backup
    Copy-Item -LiteralPath $animationReceipt.backup -Destination $animationDll -Force
    if ((AnimationDigest $animationDll) -ne $animationReceipt.originalSha256) { throw 'DLL restoration digest differs.' }
    $animationReceipt.status = 'restored'
    $animationReceipt | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $animationReceiptPath -Encoding utf8
    Write-Host "Restored production DLL: $animationDll"
    exit 0
}
$animationBuildFolder = if ($GameAnimationOrder) { 'game-animation-order' } else { 'animation-probe' }
$animationBuild = Join-Path $animationRepo "bin\resource-directory-entry-format3-$animationBuildFolder\eff.dll"
if ($GameAnimationOrder -and $Fixture) { throw '-Fixture applies only to the native Clip probe.' }
$animationFixture = if ($GameAnimationOrder) { $null } elseif ($Fixture) {
    (Resolve-Path -LiteralPath $Fixture).Path
} else { Join-Path $animationRepo 'diagnostics\native-animation-20261113\mixed-animation.ab' }
$animationMarker = if ($GameAnimationOrder) { '[GAME-ANIMATION-ORDER-PROBE]' } else { '[NATIVE-ANIMATION-PROBE]' }
if ($GameAnimationOrder -and !$Target) { throw '-Target requires a character token from its logical Prefab path.' }
foreach ($animationFile in @($animationBuild, $animationFixture, $animationDll) | Where-Object { $_ }) {
    if (-not (Test-Path -LiteralPath $animationFile -PathType Leaf)) { throw "Missing probe input: $animationFile" }
}
if (-not [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($animationBuild)).Contains($animationMarker)) {
    throw 'Selected DLL does not contain the opt-in animation probe.'
}
New-Item -ItemType Directory -Force -Path $animationInstall | Out-Null
$animationPrevious = if (Test-Path -LiteralPath $animationReceiptPath) { Get-Content -LiteralPath $animationReceiptPath -Raw | ConvertFrom-Json } else { $null }
if ($animationPrevious -and $animationPrevious.status -eq 'installed') {
    $animationBackup = $animationPrevious.backup
    $animationOriginalDigest = $animationPrevious.originalSha256
    if ((AnimationDigest $animationBackup) -ne $animationOriginalDigest) { throw 'Original production backup changed.' }
} else {
    VerifyAnimationProduction $animationDll
    $animationBackup = Join-Path $animationInstall ('production-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff') + '.dll')
    Copy-Item -LiteralPath $animationDll -Destination $animationBackup
    $animationOriginalDigest = AnimationDigest $animationBackup
}
$animationExpected = AnimationDigest $animationBuild
try {
    $animationInstalledAsset = $null
    $animationAssetDigest = $null
    if ($GameAnimationOrder) {
        $animationInstalledAsset = Join-Path $animationInstall 'target.txt'
        [IO.File]::WriteAllText($animationInstalledAsset, $Target)
        $animationAssetDigest = AnimationDigest $animationInstalledAsset
    } else {
        $animationInstalledAsset = Join-Path $animationInstall 'mixed-animation.ab'
        Copy-Item -LiteralPath $animationFixture -Destination $animationInstalledAsset -Force
        $animationAssetDigest = AnimationDigest $animationFixture
        if ((AnimationDigest $animationInstalledAsset) -ne $animationAssetDigest) {
            throw 'Installed animation fixture digest differs.'
        }
    }
    Copy-Item -LiteralPath $animationBuild -Destination $animationDll -Force
    if ((AnimationDigest $animationDll) -ne $animationExpected) { throw 'Installed animation probe DLL digest differs.' }
    [ordered]@{
        status = 'installed'; installedAt = (Get-Date).ToString('o'); backup = $animationBackup
        originalSha256 = $animationOriginalDigest; probeSha256 = $animationExpected
        source = $animationBuild; target = $animationDll; asset = $animationInstalledAsset
        assetSha256 = $animationAssetDigest; characterTarget = $Target; productionReleaseAllowed = $false
    } | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $animationReceiptPath -Encoding utf8
} catch {
    Copy-Item -LiteralPath $animationBackup -Destination $animationDll -Force
    throw
}
Write-Host "Installed opt-in native animation probe: $animationDll"
Write-Host "Receipt: $animationReceiptPath"
