[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$PackageDirectory,

    [Parameter(Mandatory = $true)]
    [string]$Version,

    [string]$Commit = 'local',

    [switch]$IncludesPrivateToolchain
)

$ErrorActionPreference = 'Stop'
$package = (Resolve-Path -LiteralPath $PackageDirectory).Path
$repository = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$lock = Get-Content -Raw -LiteralPath (Join-Path $repository 'toolchain.lock.json') | ConvertFrom-Json
$builtAt = [DateTime]::UtcNow.ToString('yyyy-MM-ddTHH:mm:ssZ')
$utf8NoBom = [System.Text.UTF8Encoding]::new($false)

$metadata = [ordered]@{
    schemaVersion    = 1
    name             = 'lw.Web2Android'
    version          = $Version
    platform         = 'windows'
    architecture     = 'x64'
    runtimeVersion   = [string]$lock.runtimeVersion
    toolchainVersion = [string]$lock.toolchainVersion
    commit           = $Commit
    buildTimeUtc     = $builtAt
    androidSdkIncluded = [bool]$IncludesPrivateToolchain
    javaRuntimeIncluded = $true
}
$metadataJson = ($metadata | ConvertTo-Json) + [Environment]::NewLine
[System.IO.File]::WriteAllText((Join-Path $package 'release.json'), $metadataJson, $utf8NoBom)

$toolchainNotice = if ($IncludesPrivateToolchain) {
    'This private local package contains Android SDK components installed after the local user accepted the Android SDK License. Do not publish or redistribute it without confirming that you have the required rights.'
} else {
    'This public package does not redistribute the Android SDK or Google Build Tools. Use the included initializer to download locked components from official sources after accepting the applicable license.'
}

$markdown = @"
# lw.Web2Android $Version

This is the Windows x64 distribution of lw.Web2Android.

## Highlights

- Exports UTF-8 text and Blob files from enabled local Web projects through LwFileSave.
- Saves to public Downloads on Android 10+ or opens the system Save As picker. Older Android versions use the picker for local file exports.
- Adds an independent public Downloads option and completion feedback for HTTP/HTTPS downloads.
- JSON export with Chinese text, PNG Save As, and network downloads passed device testing. Includes the file-transfer test APK and HTML examples.
- Use the matching Runtime from this distribution when enabling file transfer.

## Release identity

| Field | Value |
| --- | --- |
| Version | ``$Version`` |
| Platform | ``windows-x64`` |
| Runtime Version | ``$($lock.runtimeVersion)`` |
| Toolchain Version | ``$($lock.toolchainVersion)`` |
| Commit | ``$Commit`` |
| Build Time (UTC) | ``$builtAt`` |

## Verification

Verify every distributed file against ``SHA256SUMS.txt`` before use. Each sample APK also includes its own SHA-256 sidecar, machine-readable release metadata, and human-readable release notes.

## Toolchain notice

$toolchainNotice
"@
[System.IO.File]::WriteAllText((Join-Path $package 'RELEASE.md'), $markdown + [Environment]::NewLine, $utf8NoBom)
