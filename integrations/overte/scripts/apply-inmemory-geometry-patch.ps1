[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [ValidateNotNullOrEmpty()]
    [string]$OverteRoot
)

$ErrorActionPreference = "Stop"
$ExpectedCommit = "3b8f0feff1ef95a14d8d18030dee7601826138ba"
$PatchPath = Join-Path $PSScriptRoot "..\patches\0001-inmemory-geometry-entrypoint.patch"
$PatchPath = (Resolve-Path -LiteralPath $PatchPath).Path

if (-not (Test-Path -LiteralPath (Join-Path $OverteRoot ".git"))) {
    throw "OverteRoot is not a Git working tree: $OverteRoot"
}

$actualCommit = (& git -C $OverteRoot rev-parse HEAD).Trim()
if ($LASTEXITCODE -ne 0) {
    throw "Unable to read the Overte HEAD commit."
}
if ($actualCommit -ne $ExpectedCommit) {
    throw "Overte commit mismatch. Expected $ExpectedCommit, found $actualCommit. Do not apply this patch to another revision."
}

# If the reverse patch check succeeds, this exact patch is already present.
& git -C $OverteRoot apply --reverse --check $PatchPath 2>$null
if ($LASTEXITCODE -eq 0) {
    Write-Host "The UVW in-memory geometry patch is already applied."
    exit 0
}

$status = @(& git -C $OverteRoot status --porcelain --untracked-files=all)
if ($LASTEXITCODE -ne 0) {
    throw "Unable to inspect the Overte working tree."
}
if ($status.Count -gt 0) {
    throw "Overte working tree is not clean. Review local changes before applying the UVW patch; nothing was modified."
}

& git -C $OverteRoot apply --check $PatchPath
if ($LASTEXITCODE -ne 0) {
    throw "Patch preflight failed. Nothing was modified."
}

& git -C $OverteRoot apply $PatchPath
if ($LASTEXITCODE -ne 0) {
    throw "Patch application failed."
}

& git -C $OverteRoot diff --check
if ($LASTEXITCODE -ne 0) {
    throw "Patch applied, but git diff --check reported a problem. Do not build until it is reviewed."
}

Write-Host "Applied UVW in-memory geometry patch to Overte $ExpectedCommit."
Write-Host "Changed files:"
& git -C $OverteRoot status --short
