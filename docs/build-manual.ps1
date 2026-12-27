<#
.SYNOPSIS
  Builds the RackMorph user manual (PDF) from the Markdown chapters in docs/manual.

.DESCRIPTION
  Pandoc converts the chapters (in file name order) to Typst, Typst renders the PDF.
  Needs `pandoc` and `typst` on PATH:  winget install Typst.Typst JohnMacFarlane.Pandoc

.EXAMPLE
  ./docs/build-manual.ps1                 # -> docs/build/RackMorph-Manual.pdf
  ./docs/build-manual.ps1 -Typ            # also keep the intermediate .typ (for debugging the layout)
#>
[CmdletBinding()]
param(
    [string] $Output = (Join-Path $PSScriptRoot 'build/RackMorph-Manual.pdf'),
    [switch] $Typ
)

$ErrorActionPreference = 'Stop'

# A shell opened before the winget install does not have the new PATH yet.
if ($IsWindows -or $env:OS -eq 'Windows_NT') {
    $env:Path = [Environment]::GetEnvironmentVariable('Path', 'Machine') + ';' + [Environment]::GetEnvironmentVariable('Path', 'User')
}
foreach ($tool in 'pandoc', 'typst') {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) {
        throw "'$tool' not found on PATH. Install with: winget install Typst.Typst JohnMacFarlane.Pandoc"
    }
}

$manualDir = Join-Path $PSScriptRoot 'manual'
$root = Split-Path $PSScriptRoot -Parent
$outDir = Split-Path $Output -Parent
New-Item -ItemType Directory -Force -Path $outDir | Out-Null

# Version: single source of truth is project(... VERSION x.y.z) in CMakeLists.txt.
$cmake = Get-Content (Join-Path $root 'CMakeLists.txt') -Raw
$version = if ($cmake -match 'project\(\s*\w+\s+VERSION\s+([\d\.]+)') { $Matches[1] } else { 'unknown' }
$date = Get-Date -Format 'd MMMM yyyy'

# Chapters: NN-name.md, in order. README.md is the repository index page and is not part of the PDF.
$chapters = Get-ChildItem $manualDir -Filter '*.md' | Where-Object { $_.Name -match '^\d\d-' } | Sort-Object Name | ForEach-Object { $_.Name }
if (-not $chapters) { throw "No chapters found in $manualDir" }

# The .typ lives next to the chapters so the relative image paths ('images/...') resolve for Typst (git-ignored).
$typFile = Join-Path $manualDir '_manual.typ'
$pandocArgs = @(
    '--from', 'gfm+yaml_metadata_block+tex_math_dollars',
    '--to', 'typst',
    '--standalone',
    '--metadata-file', 'metadata.yaml',
    '--metadata', "version=$version",
    '--metadata', "date=$date",
    '--include-in-header', (Join-Path $PSScriptRoot 'manual/style.typ'),
    '--lua-filter', (Join-Path $PSScriptRoot 'links.lua'),
    '--resource-path', $manualDir,
    '--output', $typFile
) + $chapters

Push-Location $manualDir   # image paths in the chapters are relative to docs/manual
try {
    pandoc @pandocArgs
    if ($LASTEXITCODE -ne 0) { throw 'pandoc failed' }
} finally { Pop-Location }

typst compile --root $root $typFile $Output
if ($LASTEXITCODE -ne 0) { throw 'typst failed' }

if (-not $Typ) { Remove-Item $typFile -ErrorAction SilentlyContinue }
Write-Host "Built $Output (version $version)"
