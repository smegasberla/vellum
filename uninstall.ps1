<#
.SYNOPSIS
  Uninstall Vellum UI from a Windows install prefix.

.DESCRIPTION
  Removes exactly the files recorded by install.ps1 in
  <prefix>\lib\vellum\install-manifest.txt, then prunes empty directories.
  Files that were not installed by install.ps1 are never touched.

.PARAMETER Prefix
  Install prefix. Defaults to $env:LOCALAPPDATA\Vellum.

.PARAMETER Force
  Succeed even when no install manifest exists.

.PARAMETER DryRun
  Print what would be removed without deleting anything.

.EXAMPLE
  .\uninstall.ps1 -Prefix "$env:LOCALAPPDATA\Vellum"

.EXAMPLE
  .\uninstall.ps1 -Prefix C:\Vellum -DryRun
#>
[CmdletBinding()]
param(
    [string]$Prefix = "$env:LOCALAPPDATA\Vellum",
    [switch]$Force,
    [switch]$DryRun
)

$ErrorActionPreference = "Stop"

if (-not $Prefix -or $Prefix.Trim() -eq "") {
    Write-Host "error: -Prefix must not be empty" -ForegroundColor Red
    exit 2
}
$Prefix = [IO.Path]::GetFullPath($Prefix).TrimEnd('\')
$Manifest = Join-Path $Prefix "lib\vellum\install-manifest.txt"

if (-not (Test-Path $Manifest)) {
    if ($Force) {
        Write-Host "No install manifest at $Manifest; nothing to do."
        exit 0
    }
    Write-Host "error: no install manifest at $Manifest" -ForegroundColor Red
    Write-Host "Use -Prefix to select the install prefix, or -Force to treat this as a no-op."
    exit 1
}

$prefixWithSep = $Prefix + '\'
$removed = 0
$skipped = 0

foreach ($line in Get-Content -LiteralPath $Manifest) {
    $rel = $line.Trim()
    if ($rel -eq "" -or $rel.StartsWith("#")) { continue }
    if ([IO.Path]::IsPathRooted($rel)) {
        Write-Host "  warning: refusing absolute manifest entry: $rel" -ForegroundColor Yellow
        $skipped++
        continue
    }
    $target = [IO.Path]::GetFullPath((Join-Path $Prefix $rel))
    if (-not $target.StartsWith($prefixWithSep, [StringComparison]::OrdinalIgnoreCase)) {
        Write-Host "  warning: refusing path outside prefix: $rel" -ForegroundColor Yellow
        $skipped++
        continue
    }
    if (Test-Path -LiteralPath $target) {
        if ($DryRun) {
            Write-Host "  [dry-run] remove $target"
        }
        else {
            Remove-Item -LiteralPath $target -Force
            Write-Host "  removed $rel"
        }
        $removed++
    }
}

if ($DryRun) {
    Write-Host "  [dry-run] remove $Manifest"
}
else {
    Remove-Item -LiteralPath $Manifest -Force
    Write-Host "  removed lib\vellum\install-manifest.txt"
}

# Prune directories that install.ps1 may have created, but only when empty.
$prune = @(
    (Join-Path $Prefix "lib\vellum"),
    (Join-Path $Prefix "lib\pkgconfig"),
    (Join-Path $Prefix "lib"),
    (Join-Path $Prefix "include"),
    $Prefix
)
foreach ($dir in $prune) {
    if (-not (Test-Path -LiteralPath $dir)) { continue }
    $children = @(Get-ChildItem -LiteralPath $dir -Force)
    if ($children.Count -ne 0) { continue }
    if ($DryRun) {
        Write-Host "  [dry-run] rmdir $dir"
    }
    else {
        Remove-Item -LiteralPath $dir -Force
        Write-Host "  removed empty directory $dir"
    }
}

Write-Host ""
if ($DryRun) {
    Write-Host "Dry run: would remove $removed file(s) from $Prefix ($skipped skipped)."
}
else {
    Write-Host "Removed $removed file(s) from $Prefix ($skipped skipped)."
}
