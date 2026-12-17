$ErrorActionPreference = 'Stop'
$path = Join-Path $env:LOCALAPPDATA 'KPlayer/nvidia-dev.xml'
$key = Import-Clixml -LiteralPath $path
Push-Location (Join-Path $PSScriptRoot '..')
try {
    $env:KPLAYER_PREVIEW_NVIDIA_KEY = [System.Net.NetworkCredential]::new('', $key).Password
    node --import tsx server.ts --preview
} finally {
    Remove-Item Env:KPLAYER_PREVIEW_NVIDIA_KEY -ErrorAction SilentlyContinue
    Pop-Location
}
