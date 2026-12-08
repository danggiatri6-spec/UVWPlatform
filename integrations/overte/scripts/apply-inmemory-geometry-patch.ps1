[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [ValidateNotNullOrEmpty()]
    [string]$OverteRoot
)

$ErrorActionPreference = "Stop"
$ExpectedCommit = "3b8f0feff1ef95a14d8d18030dee7601826138ba"
$PatchPaths = @(
    (Join-Path $PSScriptRoot "..\patches\0001-inmemory-geometry-entrypoint.patch"),
    (Join-Path $PSScriptRoot "..\patches\0002-static-avatar-hfm-adapter-target.patch")
)
$PatchPaths = @($PatchPaths | ForEach-Object { (Resolve-Path -LiteralPath $_).Path })

$ExpectedChangedPaths = @(
    "libraries/model-networking/CMakeLists.txt",
    "libraries/entities/CMakeLists.txt",
    "interface/CMakeLists.txt",
    "libraries/model-networking/src/model-networking/ModelCache.h",
    "libraries/model-networking/src/model-networking/ModelCache.cpp",
    "libraries/render-utils/src/Model.h",
    "libraries/render-utils/src/Model.cpp"
)

if (-not (Test-Path -LiteralPath (Join-Path $OverteRoot ".git"))) {
    throw "OverteRoot is not a Git working tree: $OverteRoot"
}

$actualCommit = (& git -C $OverteRoot rev-parse HEAD).Trim()
if ($LASTEXITCODE -ne 0) {
    throw "Unable to read the Overte HEAD commit."
}
if ($actualCommit -ne $ExpectedCommit) {
    throw "Overte commit mismatch. Expected $ExpectedCommit, found $actualCommit. Do not apply this patch set to another revision."
}

$applied = @()
foreach ($patchPath in $PatchPaths) {
    & git -C $OverteRoot apply --reverse --check $patchPath 2>$null
    if ($LASTEXITCODE -eq 0) {
        $applied += $patchPath
    }
}

$status = @(& git -C $OverteRoot status --porcelain --untracked-files=all)
if ($LASTEXITCODE -ne 0) {
    throw "Unable to inspect the Overte working tree."
}

$dirtyPaths = @(
    $status | ForEach-Object {
        if ($_.Length -ge 4) { $_.Substring(3).Trim('"') }
    } | Where-Object { $_ }
)
$unexpectedPaths = @($dirtyPaths | Where-Object { $_ -notin $ExpectedChangedPaths })
if ($unexpectedPaths.Count -gt 0) {
    throw "Overte has unrelated local changes: $($unexpectedPaths -join ', '). Review them before applying the UVW patch set; nothing was modified."
}

if ($applied.Count -eq $PatchPaths.Count) {
    Write-Host "The complete UVW in-memory geometry and static Avatar adapter patch set is already applied."
    exit 0
}

# Preflight every missing patch before applying any of them.
for ($i = 0; $i -lt $PatchPaths.Count; $i++) {
    if ($PatchPaths[$i] -notin $applied) {
        & git -C $OverteRoot apply --check $PatchPaths[$i]
        if ($LASTEXITCODE -ne 0) {
            throw "Patch preflight failed for $([System.IO.Path]::GetFileName($PatchPaths[$i])). Nothing new was applied."
        }
    }
}

for ($i = 0; $i -lt $PatchPaths.Count; $i++) {
    if ($PatchPaths[$i] -notin $applied) {
        & git -C $OverteRoot apply $PatchPaths[$i]
        if ($LASTEXITCODE -ne 0) {
            throw "Patch application failed for $([System.IO.Path]::GetFileName($PatchPaths[$i])). Review the Overte working tree before continuing."
        }
    }
}

& git -C $OverteRoot diff --check
if ($LASTEXITCODE -ne 0) {
    throw "Patch set applied, but git diff --check reported a problem. Do not build until it is reviewed."
}

Write-Host "Applied the UVW in-memory geometry, Avatar HFM, World EntityTree, and Player-to-Avatar resolver patches to Overte $ExpectedCommit."
Write-Host "Configure the Overte build with -DUVW_SOURCE_ROOT=<path-to-UVW> to enable uvw::overte_avatar_adapter, uvw::overte_entity_tree_adapter, and the Interface Player-to-Avatar resolver."
Write-Host "Changed files:"
& git -C $OverteRoot status --short
