param(
    [Parameter(Mandatory = $true)]
    [string]$Version,

    [Parameter(Mandatory = $false)]
    [string]$BuildRoot = "build",

    [Parameter(Mandatory = $false)]
    [string]$BuildDir = "build/Release",

    [Parameter(Mandatory = $false)]
    [string]$RenderDocBuildDir = "renderdoc-src/x64/Development",

    [Parameter(Mandatory = $false)]
    [string]$RenderDocRoot = "renderdoc-src",

    [Parameter(Mandatory = $false)]
    [string]$RenderDocVersion = "",

    [Parameter(Mandatory = $false)]
    [string]$OutputRoot = "dist"
)

$ErrorActionPreference = "Stop"

if($Version -notmatch '^v[0-9][A-Za-z0-9._+-]*$')
{
    throw "Version must start with v and contain only version characters (no path separators)."
}

function Get-SafeOutputPath([string]$Path)
{
    $full = [IO.Path]::GetFullPath($Path).TrimEnd('\', '/')
    $current = $full
    while($current)
    {
        if((Test-Path -LiteralPath $current) -and
            ((Get-Item -LiteralPath $current -Force).Attributes -band [IO.FileAttributes]::ReparsePoint))
        { throw "Refusing reparse point in output path: $current" }
        $parent = Split-Path -Parent $current
        if($parent -eq $current) { break }
        $current = $parent
    }
    return $full
}
function Assert-OutputChild([string]$Path)
{
    $resolved = Get-SafeOutputPath $Path
    if(-not $resolved.StartsWith($OutputRoot + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase))
    { throw "Output target is outside OutputRoot: $resolved" }
    foreach($source in @($BuildRoot, $BuildDir, $RenderDocRoot, $RenderDocBuildDir, $repoRoot))
    {
        $sourceFull = [IO.Path]::GetFullPath($source).TrimEnd('\', '/')
        if($sourceFull.Equals($resolved, [StringComparison]::OrdinalIgnoreCase) -or
            $sourceFull.StartsWith($resolved + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase))
        { throw "Output target contains input source: $resolved" }
    }
}
$OutputRoot = Get-SafeOutputPath $OutputRoot
$packageName = "renderdoc-mcp-windows-x64-$Version"
$packageDir = Join-Path $OutputRoot $packageName
$archivePath = Join-Path $OutputRoot "$packageName.zip"
$hashPath = Join-Path $OutputRoot "$packageName.sha256"
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path

function Get-ConfiguredRenderDocVersion
{
    param(
        [Parameter(Mandatory = $false)]
        [string]$VersionOverride
    )

    if($VersionOverride)
    {
        return $VersionOverride.Trim()
    }

    $versionFile = Join-Path $repoRoot "renderdoc-version.txt"
    if(-not (Test-Path $versionFile))
    {
        throw "RenderDoc version file not found: $versionFile"
    }

    return (Get-Content -LiteralPath $versionFile -Raw).Trim()
}

function Copy-RequiredFile
{
    param(
        [Parameter(Mandatory = $true)]
        [string]$Source,

        [Parameter(Mandatory = $true)]
        [string]$Target
    )

    if(-not (Test-Path -LiteralPath $Source -PathType Leaf))
    {
        throw "Required file not found: $Source"
    }

    $targetDir = Split-Path -Parent $Target
    if($targetDir)
    {
        New-Item -ItemType Directory -Path $targetDir -Force | Out-Null
    }

    Copy-Item -Force -LiteralPath $Source -Destination $Target
}

if(-not (Test-Path $RenderDocRoot))
{
    throw "RenderDoc root not found: $RenderDocRoot"
}

if(-not (Test-Path $BuildRoot))
{
    throw "Build root not found: $BuildRoot"
}

$RenderDocVersion = Get-ConfiguredRenderDocVersion -VersionOverride $RenderDocVersion

$requiredBuildOutputs = @(
    (Join-Path $BuildDir "renderdoc-mcp.exe"),
    (Join-Path $BuildDir "renderdoc-cli.exe"),
    (Join-Path $BuildDir "renderdoc.dll"),
    (Join-Path $BuildDir "renderdoc.json")
)

foreach($path in $requiredBuildOutputs)
{
    if(-not (Test-Path -LiteralPath $path -PathType Leaf))
    {
        throw "Required build output not found: $path"
    }
}

$filesToCopy = @(
    @{ Source = (Join-Path $RenderDocBuildDir "d3dcompiler_47.dll"); Target = (Join-Path $packageDir "bin\d3dcompiler_47.dll") },
    @{ Source = (Join-Path $RenderDocBuildDir "dbghelp.dll"); Target = (Join-Path $packageDir "bin\dbghelp.dll") },
    @{ Source = (Join-Path $RenderDocBuildDir "symsrv.dll"); Target = (Join-Path $packageDir "bin\symsrv.dll") },
    @{ Source = (Join-Path $RenderDocBuildDir "symsrv.yes"); Target = (Join-Path $packageDir "bin\symsrv.yes") },
    @{ Source = (Join-Path $repoRoot "README.md"); Target = (Join-Path $packageDir "README.md") },
    @{ Source = (Join-Path $repoRoot "README-CN.md"); Target = (Join-Path $packageDir "README-CN.md") },
    @{ Source = (Join-Path $repoRoot "LICENSE"); Target = (Join-Path $packageDir "LICENSE") },
    @{ Source = (Join-Path $repoRoot "install-codex.ps1"); Target = (Join-Path $packageDir "install-codex.ps1") },
    @{ Source = (Join-Path $repoRoot "docs\skill-integration.md"); Target = (Join-Path $packageDir "docs\skill-integration.md") },
    @{ Source = (Join-Path $repoRoot "THIRD-PARTY-NOTICES.md"); Target = (Join-Path $packageDir "THIRD-PARTY-NOTICES.md") },
    @{ Source = (Join-Path $RenderDocRoot "LICENSE.md"); Target = (Join-Path $packageDir "RENDERDOC-LICENSE.md") }
)

# Check every input before removing any previous package or archive.
foreach($file in $filesToCopy)
{
    if(-not (Test-Path -LiteralPath $file.Source -PathType Leaf))
    { throw "Required input not found: $($file.Source)" }
}
foreach($relative in @('skills\renderdoc\SKILL.md', 'skills\renderdoc\agents\openai.yaml',
    'skills\renderdoc\LICENSE', 'skills\renderdoc\THIRD-PARTY-NOTICES.md'))
{
    if(-not (Test-Path -LiteralPath (Join-Path $repoRoot $relative) -PathType Leaf))
    { throw "Required skill input not found: $relative" }
}
if(-not (Test-Path -LiteralPath (Join-Path $BuildRoot 'cmake_install.cmake') -PathType Leaf))
{ throw 'BuildRoot does not contain cmake_install.cmake; configure the release build first.' }
Get-Command cmake -ErrorAction Stop | Out-Null
foreach($output in @($packageDir, $archivePath, $hashPath)) { Assert-OutputChild $output }
New-Item -ItemType Directory -Path $OutputRoot -Force | Out-Null
foreach($output in @($packageDir, $archivePath, $hashPath))
{
    Assert-OutputChild $output
    if(Test-Path -LiteralPath $output) { Remove-Item -LiteralPath $output -Recurse -Force }
}
New-Item -ItemType Directory -Path $packageDir -Force | Out-Null
$installArgs = @('--install', $BuildRoot, '--config', 'Release', '--prefix', $packageDir)
& cmake @installArgs
if($LASTEXITCODE -ne 0) { throw "cmake --install failed with exit code $LASTEXITCODE" }

foreach($file in $filesToCopy)
{
    Copy-RequiredFile -Source $file.Source -Target $file.Target
}

$noticePath = Join-Path $packageDir "THIRD-PARTY-NOTICES.txt"
@"
This package includes renderdoc-mcp, renderdoc-cli, the renderdoc Codex skill,
and selected runtime files from RenderDoc $RenderDocVersion.

Bundled RenderDoc runtime files:
- bin/renderdoc.dll
- bin/renderdoc.json
- bin/d3dcompiler_47.dll
- bin/dbghelp.dll
- bin/symsrv.dll
- bin/symsrv.yes

Bundled Codex assets:
- skills/renderdoc
- install-codex.ps1

Bundled executables:
- bin/renderdoc-mcp.exe
- bin/renderdoc-cli.exe

See LICENSE and RENDERDOC-LICENSE.md for licensing details and acknowledgements.
"@ | Set-Content -Path $noticePath -Encoding ascii

$validateScript = Join-Path $PSScriptRoot "validate-release-package.ps1"
& $validateScript -PackageDir $packageDir -ExpectedRenderDocVersion $RenderDocVersion
if($LASTEXITCODE -ne 0)
{
    throw "Release package validation failed with exit code $LASTEXITCODE"
}

Compress-Archive -Path $packageDir -DestinationPath $archivePath -CompressionLevel Optimal

$hash = (Get-FileHash $archivePath -Algorithm SHA256).Hash.ToLowerInvariant()
"{0} *{1}" -f $hash, ([IO.Path]::GetFileName($archivePath)) | Set-Content -Path $hashPath -Encoding ascii

$resolvedPackageDir = (Resolve-Path $packageDir).Path
$resolvedArchive = (Resolve-Path $archivePath).Path
$resolvedHash = (Resolve-Path $hashPath).Path

Write-Host "Created package directory: $resolvedPackageDir"
Write-Host "Created archive: $resolvedArchive"
Write-Host "Created SHA256 file: $resolvedHash"

if($env:GITHUB_OUTPUT)
{
    "package_dir=$resolvedPackageDir" | Out-File -FilePath $env:GITHUB_OUTPUT -Encoding utf8 -Append
    "archive_path=$resolvedArchive" | Out-File -FilePath $env:GITHUB_OUTPUT -Encoding utf8 -Append
    "hash_path=$resolvedHash" | Out-File -FilePath $env:GITHUB_OUTPUT -Encoding utf8 -Append
    "package_name=$packageName" | Out-File -FilePath $env:GITHUB_OUTPUT -Encoding utf8 -Append
}
