[CmdletBinding()]
param(
    [string]$RuntimeApk,
    [string]$OutputDirectory
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if ([string]::IsNullOrWhiteSpace($RuntimeApk)) {
    $RuntimeApk = Join-Path $repoRoot 'runtime/app/build/outputs/apk/release/app-release-unsigned.apk'
}
if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $OutputDirectory = Join-Path $repoRoot 'build/runtime-dist/runtime-v6'
}
if (-not (Test-Path -LiteralPath $RuntimeApk -PathType Leaf)) {
    throw "Runtime APK was not found: $RuntimeApk"
}

$runtimeApkPath = (Resolve-Path -LiteralPath $RuntimeApk).Path
$outputPath = [System.IO.Path]::GetFullPath($OutputDirectory)
$allowedOutputRoot = [System.IO.Path]::GetFullPath((Join-Path $repoRoot 'build/runtime-dist'))
if (-not $outputPath.StartsWith($allowedOutputRoot, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Output directory must remain under '$allowedOutputRoot'."
}
if (Test-Path -LiteralPath $outputPath) {
    Remove-Item -LiteralPath $outputPath -Recurse -Force
}
New-Item -ItemType Directory -Path $outputPath | Out-Null

Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [System.IO.Compression.ZipFile]::OpenRead($runtimeApkPath)
try {
    $dexEntries = @($archive.Entries |
        Where-Object { $_.FullName -match '^classes([0-9]*)\.dex$' } |
        Sort-Object FullName)
    if ($dexEntries.Count -eq 0) {
        throw 'Runtime APK contains no DEX files.'
    }

    # Optimized resource shrinking may rename lw_camera_file_paths.xml to an
    # opaque entry such as res/7F.xml. Do not couple Runtime extraction to that
    # unstable filename. The build-only APK must contain exactly one compiled
    # XML template; the Packer regenerates its equivalent in every final APK.
    $materialResourceEntries = @($archive.Entries |
        Where-Object {
            $normalizedName = $_.FullName.Replace('\', '/')
            $normalizedName -like 'res/*' -and -not $normalizedName.EndsWith('/')
        })
    $resourceLayoutValid = $materialResourceEntries.Count -eq 1 -and
        $materialResourceEntries[0].FullName.Replace('\', '/') -match '^res/(?:[^/]+/)?[^/]+[.]xml$'
    if (-not $resourceLayoutValid) {
        $resourcePreview = (($materialResourceEntries.FullName | Select-Object -First 20) -join ', ')
        throw "Runtime APK must contain only the generated camera-path XML template; found: $resourcePreview"
    }
    $resourceStream = $materialResourceEntries[0].Open()
    try {
        $header = [byte[]]::new(4)
        $headerLength = $resourceStream.Read($header, 0, $header.Length)
    }
    finally {
        $resourceStream.Dispose()
    }
    if ($headerLength -ne 4 -or $header[0] -ne 0x03 -or $header[1] -ne 0x00 -or
        $header[2] -ne 0x08 -or $header[3] -ne 0x00) {
        throw "Runtime camera-path resource is not compiled Android binary XML: $($materialResourceEntries[0].FullName)"
    }

    foreach ($entry in $dexEntries) {
        $destination = Join-Path $outputPath $entry.Name
        $inputStream = $entry.Open()
        $outputStream = [System.IO.File]::Create($destination)
        try {
            $inputStream.CopyTo($outputStream)
        }
        finally {
            $outputStream.Dispose()
            $inputStream.Dispose()
        }

        $dexText = [System.Text.Encoding]::ASCII.GetString([System.IO.File]::ReadAllBytes($destination))
        $forbiddenDescriptors = @(
            'Lcom/lw/web2android/runtime/R;',
            'Lcom/lw/web2android/runtime/R$',
            'Lcom/lw/web2android/runtime/BuildConfig;'
        )
        foreach ($descriptor in $forbiddenDescriptors) {
            if ($dexText.Contains($descriptor)) {
                throw "Runtime DEX references a dynamically generated application class ($descriptor): $($entry.Name)"
            }
        }
    }
}
finally {
    $archive.Dispose()
}

$lock = Get-Content -Raw -LiteralPath (Join-Path $repoRoot 'toolchain.lock.json') | ConvertFrom-Json
$dexFiles = @(Get-ChildItem -LiteralPath $outputPath -Filter 'classes*.dex' -File |
    Sort-Object Name |
    ForEach-Object {
        [ordered]@{
            name = $_.Name
            size = $_.Length
            sha256 = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
        }
    })
$runtimeDexText = ($dexFiles | ForEach-Object {
    [System.Text.Encoding]::ASCII.GetString(
        [System.IO.File]::ReadAllBytes((Join-Path $outputPath $_.name)))
}) -join ''
foreach ($requiredLoggingMarker in @(
    'runtime.log',
    'device-info.log',
    'Runtime logger initialized',
    'Device Diagnostics',
    'Time (Local)',
    'Time (UTC)',
    'Mixed Content Mode',
    'ALWAYS_ALLOW',
    '<redacted>',
    'External navigation requested',
    'No installed application can handle external scheme',
    'File chooser requested; accept=',
    'File chooser opened',
    'File chooser result; status=',
    'File chooser callback delivery failed',
    'Camera capture launched',
    'Camera capture completed',
    'Camera capture canceled',
    'RuntimeFileProvider',
    'Download queued',
    'HTML5 fullscreen entered',
    'HTML5 fullscreen exited',
    'Configuration changed; orientation=',
    'WebView viewport: wide=',
    ', overview=',
    'Display metrics:',
    'Web viewport:',
    'Back navigation; source=',
    'Back navigation API: ',
    'File export enabled',
    'Download finished; status=',
    'External intent received; action=',
    'External content accepted; kind=',
    'External content delivered to WebView; kind=',
    'lw:external-content',
    '__lwExternalContentQueue',
    'Unsupported network download scheme: '
)) {
    if (-not $runtimeDexText.Contains($requiredLoggingMarker)) {
        throw "Runtime DEX is missing required rotating-log marker: $requiredLoggingMarker"
    }
}

$metadata = [ordered]@{
    schemaVersion = 1
    runtimeVersion = [string]$lock.runtimeVersion
    configSchemaVersion = [int]$lock.runtimeConfigSchemaVersion
    namespace = 'com.lw.web2android.runtime'
    mainActivity = 'com.lw.web2android.runtime.MainActivity'
    minSdk = 23
    targetSdk = [int]$lock.platformApi
    androidXCoreVersion = [string]$lock.androidXCoreVersion
    androidXWebKitVersion = [string]$lock.androidXWebKitVersion
    capabilities = [ordered]@{
        fileTransferV1 = $true
        externalNavigationFailureIsNonFatal = $true
        fileChooser = 'system-content-uri-and-image-capture'
        backNavigation = [ordered]@{
            platformCallbackMinApi = 33
            legacyCallback = $true
            webHistory = $true
            fullscreenFirst = $true
            rootDelegatesToSystem = $true
        }
        fileChooserResults = [ordered]@{
            intentData = $true
            clipData = $true
            deduplicate = $true
            contentUrisOnly = $true
            maxSelectedFiles = 20
        }
        imageCapture = [ordered]@{
            htmlCaptureAttribute = $true
            fullResolutionPrivateCache = $true
            cameraPermissionDeclared = $false
            staleCacheCleanupHours = 24
        }
        downloadManager = 'http-https-app-external-files'
        html5VideoFullscreen = $true
        legacyFixedWidthFitToWidth = $true
        html5FullscreenOrientationPolicy = 'preserve-landscape-otherwise-sensor'
        nativeBridge = $false
        externalContent = [ordered]@{
            eventName = 'lw:external-content'
            queueName = '__lwExternalContentQueue'
            receiveSharedText = $true
            openTextFiles = $true
            multipleFiles = $false
            writeBack = $false
            nativeBridge = $false
            remoteModeAllowed = $false
            defaultMaxTextBytes = 8388608
        }
    }
    logging = [ordered]@{
        maxFileSizeBytes = 2097152
        maxArchives = 5
        relativeExternalPath = 'logs/runtime.log'
        deviceInfoRelativeExternalPath = 'logs/device-info.log'
        runtimeTimestamp = 'device-local-with-utc-offset'
        deviceInfoIncludesUtc = $true
        sensitiveValuesRedacted = $true
    }
    dexFiles = $dexFiles
}
$metadata | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $outputPath 'metadata.json') -Encoding utf8

$bundleZip = Join-Path $allowedOutputRoot 'runtime-v6.zip'
if (Test-Path -LiteralPath $bundleZip) {
    Remove-Item -LiteralPath $bundleZip -Force
}
$bundleFiles = @(Get-ChildItem -LiteralPath $outputPath -File | ForEach-Object FullName)
Compress-Archive -LiteralPath $bundleFiles -DestinationPath $bundleZip -CompressionLevel Optimal

Write-Host "Runtime bundle created: $bundleZip"
Write-Host "DEX files: $($dexFiles.Count)"
