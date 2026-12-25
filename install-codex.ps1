param(
    [string]$PackageRoot = $PSScriptRoot,
    [string]$CodexHome = '',
    [string]$InstallRoot = '',
    [switch]$SkipPathUpdate,
    [switch]$SkipSkillInstall,
    [switch]$Force
)

$ErrorActionPreference = 'Stop'
$mcpName = 'renderdoc-mcp'
$utf8 = New-Object System.Text.UTF8Encoding($false, $true)

# Reject junctions/symlinks in existing ancestors, then use absolute, normalized paths
# for every overlap check and filesystem mutation (including cleanup and rollback).
function Get-SafePath([string]$Path)
{
    $full = [IO.Path]::GetFullPath($Path).TrimEnd('\', '/')
    if($full -eq [IO.Path]::GetPathRoot($full).TrimEnd('\', '/')) { throw "Refusing filesystem root: $Path" }
    $current = $full
    while($current)
    {
        if(Test-Path -LiteralPath $current)
        {
            if((Get-Item -Force -LiteralPath $current).Attributes -band [IO.FileAttributes]::ReparsePoint)
            { throw "Refusing reparse point in path: $current" }
        }
        $parent = Split-Path -Parent $current
        if($parent -eq $current) { break }
        $current = $parent
    }
    return $full
}
function Test-Inside([string]$Child, [string]$Parent)
{
    return $Child.StartsWith($Parent.TrimEnd('\', '/') + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)
}
function Test-Overlap([string]$First, [string]$Second)
{
    return $First.Equals($Second, [StringComparison]::OrdinalIgnoreCase) -or (Test-Inside $First $Second) -or (Test-Inside $Second $First)
}
function Remove-Checked([string]$Path, [string]$Parent)
{
    $resolved = Get-SafePath $Path
    if(-not (Test-Inside $resolved (Get-SafePath $Parent))) { throw "Cleanup target outside expected parent: $resolved" }
    if(Test-Overlap $resolved $PackageRoot) { throw "Cleanup target overlaps package source: $resolved" }
    if(Test-Path -LiteralPath $resolved) { Remove-Item -LiteralPath $resolved -Recurse -Force }
}
function Test-Package([string]$Root)
{
    foreach($relative in @('bin\renderdoc-mcp.exe', 'bin\renderdoc-cli.exe', 'bin\renderdoc.dll',
        'bin\renderdoc.json', 'bin\d3dcompiler_47.dll', 'bin\dbghelp.dll', 'bin\symsrv.dll',
        'bin\symsrv.yes', 'skills\renderdoc\SKILL.md', 'skills\renderdoc\agents\openai.yaml',
        'skills\renderdoc\LICENSE', 'skills\renderdoc\THIRD-PARTY-NOTICES.md'))
    {
        $file = Get-SafePath (Join-Path $Root $relative)
        if(-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Package is missing required file: $file" }
        if((Get-Item -LiteralPath $file).Length -eq 0) { throw "Package contains empty required file: $file" }
    }
    $manifest = [IO.File]::ReadAllText((Join-Path $Root 'bin\renderdoc.json'), $utf8) | ConvertFrom-Json
    if($manifest.layer.name -ne 'VK_LAYER_RENDERDOC_Capture' -or
        ($manifest.layer.library_path -replace '/', '\') -ne '.\renderdoc.dll')
    { throw 'Invalid RenderDoc runtime manifest.' }
    # No linked subtree may be copied into or later recursively removed from staging.
    foreach($entry in Get-ChildItem -LiteralPath $Root -Force -Recurse)
    {
        if($entry.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Package contains reparse point: $($entry.FullName)" }
    }
}

# Find the end of a TOML assignment, respecting multiline arrays, strings and
# comments. This prevents a header-shaped string from being mistaken for a table.
function Get-ValueEnd([string]$Text, [int]$Start)
{
    $quote = ''; $triple = $false; $depth = 0; $comment = $false
    for($i = $Start; $i -lt $Text.Length; $i++)
    {
        $c = $Text[$i]
        if($comment)
        {
            if($c -ne "`n") { continue }
            $comment = $false
        }
        if($quote)
        {
            if($quote -eq '"' -and $c -eq '\') { $i++; continue }
            if($c -eq $quote)
            {
                if(-not $triple) { $quote = ''; continue }
                if($i + 2 -lt $Text.Length -and $Text.Substring($i, 3) -eq ($quote * 3))
                { $quote = ''; $triple = $false; $i += 2 }
            }
            continue
        }
        if($c -eq '#') { $comment = $true; continue }
        if($c -eq '"' -or $c -eq "'")
        {
            $quote = [string]$c
            $triple = $i + 2 -lt $Text.Length -and $Text.Substring($i, 3) -eq ($quote * 3)
            if($triple) { $i += 2 }
            continue
        }
        if($c -eq '[' -or $c -eq '{') { $depth++ }
        if($c -eq ']' -or $c -eq '}') { $depth-- }
        if($depth -lt 0) { throw 'Unbalanced TOML value; config was not changed.' }
        if($c -eq "`n" -and $depth -eq 0) { return ($i + 1) }
    }
    if($quote -or $depth -ne 0) { throw 'Unterminated TOML value; config was not changed.' }
    return $Text.Length
}
function Update-McpConfig([string]$Text, [string]$Command)
{
    $newline = "`r`n"
    if($Text.Contains("`n") -and -not $Text.Contains("`r`n")) { $newline = "`n" }
    $commandLine = 'command = ' + (ConvertTo-Json -InputObject $Command -Compress)
    $newValues = $commandLine + $newline + 'args = []' + $newline
    $records = New-Object 'System.Collections.Generic.List[object]'
    $target = $false; $found = $false; $position = 0; $insert = -1
    while($position -lt $Text.Length)
    {
        $lineEnd = $Text.IndexOf("`n", $position)
        if($lineEnd -lt 0) { $lineEnd = $Text.Length } else { $lineEnd++ }
        $line = $Text.Substring($position, $lineEnd - $position)
        if($line -match '^\s*\[')
        {
            if($target -and $insert -lt 0) { $insert = $position }
            $target = $line -match '^\s*\[\s*mcp_servers\s*\.\s*(?:renderdoc-mcp|"renderdoc-mcp"|''renderdoc-mcp'')\s*\]\s*(?:#.*)?(?:\r?\n)?$'
            if($target)
            {
                if($found) { throw 'Duplicate renderdoc-mcp table; config was not changed.' }
                $found = $true
            }
            $position = $lineEnd
            continue
        }
        $assignment = [regex]::Match($line, '^\s*(?<key>[A-Za-z0-9_-]+|"[^"\r\n]*"|''[^''\r\n]*'')\s*=')
        if($assignment.Success)
        {
            $end = Get-ValueEnd $Text ($position + $assignment.Length)
            $key = $assignment.Groups['key'].Value.Trim('"', "'")
            if($target -and $key -in @('command', 'args'))
            { $records.Add(@{ Start = $position; End = $end }) }
            $position = $end
        }
        else { $position = $lineEnd }
    }
    if(-not $found)
    {
        if($Text.Length -gt 0 -and -not $Text.EndsWith("`n")) { $Text += $newline }
        return $Text + $newline + '[mcp_servers.renderdoc-mcp]' + $newline + $newValues +
            'startup_timeout_sec = 30' + $newline + 'tool_timeout_sec = 600' + $newline
    }
    if($insert -lt 0) { $insert = $Text.Length }
    if($insert -gt 0 -and $Text[$insert - 1] -ne "`n") { $newValues = $newline + $newValues }
    $records.Add(@{ Start = $insert; End = $insert; Value = $newValues })
    foreach($record in @($records | Sort-Object { $_.Start } -Descending))
    { $Text = $Text.Substring(0, $record.Start) + $record.Value + $Text.Substring($record.End) }
    return $Text
}

if(-not $CodexHome)
{
    if($env:CODEX_HOME) { $CodexHome = $env:CODEX_HOME }
    else { $CodexHome = Join-Path $HOME '.codex' }
}
$PackageRoot = Get-SafePath $PackageRoot
$CodexHome = Get-SafePath $CodexHome
if(-not $InstallRoot) { $InstallRoot = Join-Path $CodexHome 'vendor_imports\renderdoc-mcp' }
$InstallRoot = Get-SafePath $InstallRoot
$skillsRoot = Join-Path $CodexHome 'skills'
$skillTarget = Join-Path $skillsRoot 'renderdoc'
$legacySkill = Join-Path $skillsRoot 'renderdoc-mcp'
$configPath = Get-SafePath (Join-Path $CodexHome 'config.toml')
$backupRoot = Get-SafePath (Join-Path $CodexHome 'backups\renderdoc-mcp')
$installInPlace = $PackageRoot.Equals($InstallRoot, [StringComparison]::OrdinalIgnoreCase)
if((Test-Inside $CodexHome $InstallRoot) -or $InstallRoot.Equals($CodexHome, [StringComparison]::OrdinalIgnoreCase) -or
    (Test-Overlap $InstallRoot $skillsRoot) -or (Test-Overlap $InstallRoot $backupRoot) -or
    (Test-Overlap $InstallRoot $configPath) -or (Test-Overlap $PackageRoot $skillsRoot) -or
    (Test-Overlap $PackageRoot $backupRoot) -or (-not $installInPlace -and (Test-Overlap $InstallRoot $PackageRoot)))
{ throw 'Install/source/skill/backup paths overlap an unsafe replacement target.' }
Test-Package $PackageRoot
$archiveLegacy = $false
if(-not $SkipSkillInstall)
{
    $skillTarget = Get-SafePath $skillTarget
    $legacySkill = Get-SafePath $legacySkill
    if(Test-Path -LiteralPath $legacySkill -PathType Container)
    {
        $legacyEntry = Get-SafePath (Join-Path $legacySkill 'SKILL.md')
        if((Test-Path -LiteralPath $legacyEntry -PathType Leaf) -and
            [IO.File]::ReadAllText($legacyEntry, $utf8) -cmatch '\A---\r?\nname: renderdoc-mcp\r?\n')
        {
            $archiveLegacy = $true
        }
    }
}
$configContent = ''
$configExisted = Test-Path -LiteralPath $configPath
if($configExisted) { $configContent = [IO.File]::ReadAllText($configPath, $utf8) }
$updatedConfig = Update-McpConfig $configContent (Join-Path $InstallRoot 'bin\renderdoc-mcp.exe')

$runRoot = Get-SafePath (Join-Path $backupRoot ((Get-Date -Format 'yyyyMMdd-HHmmss') + '-' + [guid]::NewGuid().ToString('N')))
$stageRoot = Join-Path $runRoot 'staging'
New-Item -ItemType Directory -Path $stageRoot -Force | Out-Null
$packageStage = Join-Path $stageRoot 'package'
New-Item -ItemType Directory -Path $packageStage | Out-Null
Get-ChildItem -LiteralPath $PackageRoot -Force | Copy-Item -Destination $packageStage -Recurse -Force
Test-Package $packageStage
[IO.File]::WriteAllText((Join-Path $stageRoot 'config.toml'), $updatedConfig, $utf8)
if($configExisted) { Copy-Item -LiteralPath $configPath -Destination (Join-Path $runRoot 'config.toml') }
$changes = New-Object 'System.Collections.Generic.List[object]'
$configAttempted = $false
try
{
    $targets = @()
    if(-not $installInPlace) { $targets += @{ Target = $InstallRoot; Source = $packageStage; Backup = (Join-Path $runRoot 'package') } }
    if(-not $SkipSkillInstall)
    {
        if($archiveLegacy)
        {
            $targets += @{ Target = $legacySkill; Source = $null; Backup = (Join-Path $runRoot 'legacy-skill') }
        }
        $targets += @{ Target = $skillTarget; Source = (Join-Path $packageStage 'skills\renderdoc'); Backup = (Join-Path $runRoot 'skill') }
    }
    foreach($item in $targets)
    {
        $item.Target = Get-SafePath $item.Target
        New-Item -ItemType Directory -Path (Split-Path -Parent $item.Target) -Force | Out-Null
        $item.HadOriginal = Test-Path -LiteralPath $item.Target
        if($item.HadOriginal) { Move-Item -LiteralPath $item.Target -Destination $item.Backup }
        $changes.Add($item)
        if($item.Source) { Copy-Item -LiteralPath $item.Source -Destination $item.Target -Recurse -Force }
    }
    Test-Package $InstallRoot
    $configAttempted = $true
    Copy-Item -LiteralPath (Join-Path $stageRoot 'config.toml') -Destination $configPath -Force
}
catch
{
    $failure = $_
    for($i = $changes.Count - 1; $i -ge 0; $i--)
    {
        $item = $changes[$i]
        if($item.Source) { Remove-Checked $item.Target (Split-Path -Parent $item.Target) }
        if($item.HadOriginal) { Move-Item -LiteralPath $item.Backup -Destination $item.Target }
    }
    if($configAttempted)
    {
        if($configExisted) { Copy-Item -LiteralPath (Join-Path $runRoot 'config.toml') -Destination $configPath -Force }
        else { Remove-Checked $configPath $CodexHome }
    }
    throw $failure
}
Remove-Checked $stageRoot $runRoot
if($Force) { Remove-Checked $runRoot $backupRoot }
else { Write-Host "Backups: $runRoot" }

if(-not $SkipPathUpdate)
{
    $binPath = Join-Path $InstallRoot 'bin'
    $userPath = [Environment]::GetEnvironmentVariable('Path', 'User')
    $pathEntries = @($userPath -split ';' | Where-Object { $_.Trim() -ne '' })
    if(-not @($pathEntries | Where-Object { $_.Trim().Equals($binPath, [StringComparison]::OrdinalIgnoreCase) }).Count)
    {
        $pathEntries += $binPath
        [Environment]::SetEnvironmentVariable('Path', ($pathEntries -join ';'), 'User')
        if($env:Path) { $env:Path += ";$binPath" } else { $env:Path = $binPath }
    }
}
Write-Host "Installed package root: $InstallRoot"
if(-not $SkipSkillInstall) { Write-Host "Installed skill: $skillTarget" }
Write-Host "Configured MCP server: $mcpName"
Write-Host 'Restart Codex Desktop to pick up the new MCP server and skill.'
