# Puts the two header files of the VirtualDJ plug-in SDK that src\vdjplugin needs (vdjPlugin8.h, vdjDsp8.h; (c) Atomix
# Productions, used with their permission - THIRD_PARTY.md; never commit them) into third_party\vdjsdk. Without them everything else builds.
# Usage: powershell -ExecutionPolicy Bypass -File tools\get_vdjsdk.ps1 [-Yes | -From <folder>] [-Target <folder>]
#   -From: a folder that holds the unpacked SDK; -Yes: download their zip; neither: only says what it would download
param([switch]$Yes, [string]$From, [string]$Target = (Join-Path $PSScriptRoot "..\third_party\vdjsdk"))
$ErrorActionPreference = "Stop"
$Url = "https://virtualdj.com/developers/VirtualDJ8_SDK_20211003.zip"
$Files = @("vdjPlugin8.h", "vdjDsp8.h")
$Target = [System.IO.Path]::GetFullPath($Target)

if (-not ($Files | Where-Object { -not (Test-Path (Join-Path $Target $_)) })) {
    Write-Output "The headers are already in $Target."
    exit 0
}
$temp = $null
if (-not $From) {
    if (-not $Yes) {
        Write-Output "Would download $Url (size not known beforehand) and copy $($Files -join ', ') into $Target."
        Write-Output "Run again with -Yes to do it."
        exit 0
    }
    $temp = Join-Path ([IO.Path]::GetTempPath()) ("djap-vdjsdk-" + [Guid]::NewGuid())
    New-Item -ItemType Directory $temp | Out-Null
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    Invoke-WebRequest -UseBasicParsing $Url -OutFile (Join-Path $temp "sdk.zip")
    $From = Join-Path $temp "sdk"
    Expand-Archive (Join-Path $temp "sdk.zip") $From
}
try {
    New-Item -ItemType Directory -Force $Target | Out-Null
    foreach ($f in $Files) {
        $found = @(Get-ChildItem $From -Recurse -File -Filter $f)
        if (-not $found) { throw "$f is not in $From" }
        Copy-Item $found[0].FullName (Join-Path $Target $f)
        Write-Output ("{0}  SHA-256 {1}" -f $f, (Get-FileHash (Join-Path $Target $f)).Hash)
    }
} finally {
    if ($temp) { Remove-Item $temp -Recurse -Force -ErrorAction SilentlyContinue }
}
