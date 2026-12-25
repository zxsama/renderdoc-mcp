param([string]$Installer = (Join-Path $PSScriptRoot '..\install-codex.ps1'))
$ErrorActionPreference = 'Stop'
$utf8 = New-Object Text.UTF8Encoding($false)
$testRoot = Join-Path ([IO.Path]::GetTempPath()) ('renderdoc-install-test-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $testRoot | Out-Null
$package = Join-Path $testRoot 'source'
$testHome = Join-Path $testRoot 'codex'
$customInstall = Join-Path $testRoot "custom install's directory"
$checks = 0
function Assert([bool]$Condition, [string]$Message)
{
    if(-not $Condition) { throw "Assertion failed: $Message" }
    $script:checks++
}
function Write-Fixture([string]$Path, [string]$Content)
{
    New-Item -ItemType Directory -Path (Split-Path -Parent $Path) -Force | Out-Null
    [IO.File]::WriteAllText($Path, $Content, $utf8)
}
function Expect-Failure([scriptblock]$Action, [string]$Message)
{
    $failed = $false
    try { & $Action } catch { $failed = $true }
    Assert $failed $Message
}
try
{
    foreach($relative in @('bin\renderdoc-mcp.exe', 'bin\renderdoc-cli.exe', 'bin\renderdoc.dll',
        'bin\d3dcompiler_47.dll', 'bin\dbghelp.dll', 'bin\symsrv.dll', 'bin\symsrv.yes'))
    { Write-Fixture (Join-Path $package $relative) 'fixture' }
    $skillDir = Join-Path $package 'skills'
    New-Item -ItemType Directory -Path $skillDir | Out-Null
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot '..\skills\renderdoc') -Destination $skillDir -Recurse
    Write-Fixture (Join-Path $package 'bin\renderdoc.json') '{"layer":{"name":"VK_LAYER_RENDERDOC_Capture","library_path":"./renderdoc.dll"}}'
    $chinese = ([string][char]0x4E2D) + [char]0x6587
    $config = @'
# config comment
model = "example"
[mcp_servers.other]
command = 'C:\other\server.exe'
args = ["keep"]
[mcp_servers."renderdoc-mcp"]
enabled = true
startup_timeout_sec = 90
command = 'old'
args = [
  "old", # old args
  "second"
]
description = """
[mcp_servers.fake]
command = 'preserve this string'
"""
[mcp_servers.renderdoc-mcp.env]
LANG = "fixture"
'@
    $config = $config.Replace('fixture', $chinese).TrimEnd("`r", "`n")
    Write-Fixture (Join-Path $testHome 'config.toml') $config
    & $Installer -PackageRoot $package -CodexHome $testHome -InstallRoot $customInstall -SkipPathUpdate
    $updated = [IO.File]::ReadAllText((Join-Path $testHome 'config.toml'), $utf8)
    Assert ($updated.Contains('startup_timeout_sec = 90')) 'extra server field survives'
    Assert ($updated.Contains('enabled = true')) 'enabled survives'
    Assert ($updated.Contains("LANG = `"$chinese`"")) 'UTF8 text survives without source encoding dependence'
    Assert ($updated.Contains("command = 'C:\other\server.exe'")) 'other MCP survives'
    Assert ($updated.Contains("command = 'preserve this string'")) 'multiline strings survive'
    Assert ($updated.Contains('[mcp_servers.renderdoc-mcp.env]')) 'nested environment table survives'
    Assert ($updated.Contains('args = []')) 'args replaced'
    Assert (-not $updated.Contains('second')) 'old multiline args removed'
    $command = [regex]::Match($updated, '(?m)^command = (".*")\r?$').Groups[1].Value | ConvertFrom-Json
    Assert ($command -eq (Join-Path $customInstall 'bin\renderdoc-mcp.exe')) 'escaped command round trips apostrophe and backslashes'
    Assert (Test-Path -LiteralPath (Join-Path $customInstall 'bin\renderdoc.dll')) 'runtime DLL installed'
    Assert (Test-Path -LiteralPath (Join-Path $testHome 'skills\renderdoc\SKILL.md')) 'skill installed'
    $prompt = [IO.File]::ReadAllText((Join-Path $testHome 'skills\renderdoc\agents\openai.yaml'))
    Assert ($prompt -cmatch '\$renderdoc(?![\w-])') 'default prompt invokes the installed skill'
    Assert (Test-Path -LiteralPath (Join-Path $testHome 'skills\renderdoc\references\cli.md')) 'references installed'
    & $Installer -PackageRoot $package -CodexHome $testHome -InstallRoot $customInstall -SkipPathUpdate
    Assert (@(Get-ChildItem -LiteralPath (Join-Path $testHome 'skills') -Directory).Count -eq 1) 'repeat install leaves exactly one discoverable skill'
    $backups = @(Get-ChildItem -LiteralPath (Join-Path $testHome 'backups\renderdoc-mcp') -Directory)
    Assert ($backups.Count -eq 2) 'unique centralized backup directories'
    Assert (@(Get-ChildItem -LiteralPath (Join-Path $testHome 'backups') -Filter SKILL.md -Recurse).Count -eq 2) 'old package and skill backups outside discovery roots'
    & $Installer -PackageRoot $package -CodexHome $testHome -InstallRoot $customInstall -SkipPathUpdate -Force
    Assert (@(Get-ChildItem -LiteralPath (Join-Path $testHome 'backups\renderdoc-mcp') -Directory).Count -eq 2) 'force cleans only current backup'
    $defaultHome = Join-Path $testRoot 'default-home'
    $legacyEntry = Join-Path $defaultHome 'skills\renderdoc-mcp\SKILL.md'
    $legacyText = "---`nname: renderdoc-mcp`ndescription: legacy fixture`n---`n"
    Write-Fixture $legacyEntry $legacyText
    & $Installer -PackageRoot $package -CodexHome $defaultHome -SkipPathUpdate
    Assert (Test-Path -LiteralPath (Join-Path $defaultHome 'vendor_imports\renderdoc-mcp\bin\renderdoc-mcp.exe')) 'default install root works'
    Assert (-not (Test-Path -LiteralPath $legacyEntry)) 'upgrade removes the previous discovery entry'
    $archived = @(Get-ChildItem -LiteralPath (Join-Path $defaultHome 'backups') -Filter SKILL.md -Recurse)
    Assert ($archived.Count -eq 1 -and [IO.File]::ReadAllText($archived[0].FullName) -eq $legacyText) 'previous skill backed up'
    $fresh = [IO.File]::ReadAllText((Join-Path $defaultHome 'config.toml'))
    Assert ($fresh.Contains('[mcp_servers.renderdoc-mcp]') -and $fresh.Contains('tool_timeout_sec = 600')) 'fresh MCP registration supports large captures'
    $managedHome = Join-Path $testRoot 'managed-home'
    $managedEntry = Join-Path $managedHome 'skills\renderdoc\SKILL.md'
    Write-Fixture $managedEntry 'managed separately'
    & $Installer -PackageRoot $package -CodexHome $managedHome -SkipPathUpdate -SkipSkillInstall
    Assert ([IO.File]::ReadAllText($managedEntry) -eq 'managed separately') 'external skill is untouched'
    Assert (Test-Path -LiteralPath (Join-Path $managedHome 'config.toml')) 'MCP configured independently of skill'
    $lastLineHome = Join-Path $testRoot 'last-line-home'
    Write-Fixture (Join-Path $lastLineHome 'config.toml') "[mcp_servers.renderdoc-mcp]`ncommand = 'old'`nargs = ['old']"
    & $Installer -PackageRoot $package -CodexHome $lastLineHome -SkipPathUpdate
    $lastLine = [IO.File]::ReadAllText((Join-Path $lastLineHome 'config.toml'))
    Assert ([regex]::Matches($lastLine, '(?m)^\[mcp_servers.renderdoc-mcp\]').Count -eq 1) 'no duplicate table at EOF without newline'
    Assert (-not $lastLine.Contains("'old'")) 'last assignment without newline replaced'
    $before = [IO.File]::ReadAllText((Join-Path $testHome 'config.toml'))
    foreach($unsafe in @($testRoot, $testHome, (Join-Path $package 'inside'), (Join-Path $testHome 'skills'), (Join-Path $testHome 'backups')))
    { Expect-Failure { & $Installer -PackageRoot $package -CodexHome $testHome -InstallRoot $unsafe -SkipPathUpdate -Force } "unsafe destination rejected: $unsafe" }
    Assert ([IO.File]::ReadAllText((Join-Path $testHome 'config.toml')) -eq $before) 'rejected paths leave config intact'
    $dll = Join-Path $package 'bin\renderdoc.dll'
    Move-Item -LiteralPath $dll -Destination ($dll + '.held')
    Expect-Failure { & $Installer -PackageRoot $package -CodexHome $testHome -InstallRoot $customInstall -SkipPathUpdate -Force } 'missing DLL rejected before replacement'
    Assert (Test-Path -LiteralPath (Join-Path $customInstall 'bin\renderdoc.dll')) 'existing install survives missing source DLL'
    Move-Item -LiteralPath ($dll + '.held') -Destination $dll
    Write-Fixture (Join-Path $testHome 'config.toml') "[mcp_servers.renderdoc-mcp]`nargs = ["
    Expect-Failure { & $Installer -PackageRoot $package -CodexHome $testHome -InstallRoot $customInstall -SkipPathUpdate } 'unterminated TOML rejected before replacement'
    Assert ([IO.File]::ReadAllText((Join-Path $testHome 'config.toml')).EndsWith('args = [')) 'invalid config remains untouched'
    # Simulate a replacement failure and prove the old package is restored.
    Write-Fixture (Join-Path $testHome 'config.toml') $before
    Write-Fixture (Join-Path $customInstall 'old-install-marker') 'preserve'
    $rollbackEntry = Join-Path $testHome 'skills\renderdoc-mcp\SKILL.md'
    Write-Fixture $rollbackEntry $legacyText
    $lockedConfig = [IO.File]::Open((Join-Path $testHome 'config.toml'), 'Open', 'Read', 'Read')
    try
    {
        Expect-Failure { & $Installer -PackageRoot $package -CodexHome $testHome -InstallRoot $customInstall -SkipPathUpdate } 'locked config causes rollback'
        Assert (Test-Path -LiteralPath (Join-Path $customInstall 'old-install-marker')) 'previous package restored after config write failure'
        Assert ([IO.File]::ReadAllText($rollbackEntry) -eq $legacyText) 'rollback restores the previous skill'
    }
    finally { $lockedConfig.Dispose() }
    # Exercise packaging only with a fake repo/build and a scoped cmake stub.
    $fakeRepo = Join-Path $testRoot 'packaging-repo'
    $fakeScripts = Join-Path $fakeRepo 'scripts'
    New-Item -ItemType Directory -Path $fakeScripts -Force | Out-Null
    foreach($script in @('package-release.ps1', 'validate-release-package.ps1'))
    { Copy-Item -LiteralPath (Join-Path $PSScriptRoot $script) -Destination $fakeScripts }
    foreach($relative in @('README.md', 'README-CN.md', 'LICENSE', 'install-codex.ps1',
        'docs\skill-integration.md', 'THIRD-PARTY-NOTICES.md', 'renderdoc\LICENSE.md', 'build\cmake_install.cmake'))
    { Write-Fixture (Join-Path $fakeRepo $relative) 'fixture' }
    Copy-Item -LiteralPath (Join-Path $package 'skills') -Destination $fakeRepo -Recurse
    Write-Fixture (Join-Path $package 'bin\renderdoc.json') '{"layer":{"name":"VK_LAYER_RENDERDOC_Capture","library_path":"./renderdoc.dll","implementation_version":43,"enable_environment":{"ENABLE_VULKAN_RENDERDOC_CAPTURE":"1"},"disable_environment":{"DISABLE_VULKAN_RENDERDOC_CAPTURE_1_43":"1"}}}'
    function cmake
    {
        $prefix = $args[5]
        Get-ChildItem -LiteralPath $package -Force | Copy-Item -Destination $prefix -Recurse -Force
        $global:LASTEXITCODE = 0
    }
    $packageArgs = @{
        Version = 'v1.0-test'; BuildRoot = (Join-Path $fakeRepo 'build'); BuildDir = (Join-Path $package 'bin')
        RenderDocBuildDir = (Join-Path $package 'bin'); RenderDocRoot = (Join-Path $fakeRepo 'renderdoc')
        RenderDocVersion = 'v1.43'; OutputRoot = (Join-Path $fakeRepo 'dist')
    }
    $packager = Join-Path $fakeScripts 'package-release.ps1'
    & $packager @packageArgs
    $packaged = Join-Path $packageArgs.OutputRoot 'renderdoc-mcp-windows-x64-v1.0-test'
    Assert (Test-Path -LiteralPath ($packaged + '.zip')) 'release archive created with fake build'
    Assert (Test-Path -LiteralPath ($packaged + '.sha256')) 'release archive hash created'
    Assert (Test-Path -LiteralPath (Join-Path $packaged 'docs\skill-integration.md')) 'integration docs packaged'
    Assert (Test-Path -LiteralPath (Join-Path $packaged 'THIRD-PARTY-NOTICES.md')) 'generic notices packaged'
    Write-Fixture (Join-Path $packaged 'previous-package-marker') 'preserve'
    Move-Item -LiteralPath (Join-Path $fakeRepo 'THIRD-PARTY-NOTICES.md') -Destination (Join-Path $fakeRepo 'notices.held')
    Expect-Failure { & $packager @packageArgs } 'missing package input rejected'
    Assert (Test-Path -LiteralPath (Join-Path $packaged 'previous-package-marker')) 'missing input preserves previous output'
    Move-Item -LiteralPath (Join-Path $fakeRepo 'notices.held') -Destination (Join-Path $fakeRepo 'THIRD-PARTY-NOTICES.md')
    $packageArgs.Version = 'v1/../../unsafe'
    Expect-Failure { & $packager @packageArgs } 'version path traversal rejected'
    $packageArgs.Version = 'v1.0-test'
    $packageArgs.BuildRoot = $packaged
    Write-Fixture (Join-Path $packaged 'cmake_install.cmake') 'fixture'
    Expect-Failure { & $packager @packageArgs } 'output/source overlap rejected'
    Assert (Test-Path -LiteralPath (Join-Path $packaged 'previous-package-marker')) 'overlap rejection preserves previous output'
    Write-Host "PASS: $checks installer assertions (PowerShell $($PSVersionTable.PSVersion))."
}
finally
{
    $resolved = [IO.Path]::GetFullPath($testRoot)
    $tempParent = [IO.Path]::GetFullPath([IO.Path]::GetTempPath()).TrimEnd('\') + '\'
    if(-not $resolved.StartsWith($tempParent, [StringComparison]::OrdinalIgnoreCase) -or
        [IO.Path]::GetFileName($resolved) -notlike 'renderdoc-install-test-*')
    { throw "Refusing unexpected test cleanup target: $resolved" }
    Remove-Item -LiteralPath $resolved -Recurse -Force
}
