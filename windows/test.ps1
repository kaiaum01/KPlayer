param([Parameter(Mandatory)][string]$Exe)
$ErrorActionPreference = 'Stop'
$exePath = (Resolve-Path -LiteralPath $Exe).Path
function Invoke-DesktopCheck([string]$option) {
    $start = [Diagnostics.ProcessStartInfo]::new($exePath, $option)
    $start.WorkingDirectory = [IO.Path]::GetDirectoryName($exePath)
    $start.UseShellExecute = $false
    $start.RedirectStandardOutput = $true
    $start.StandardOutputEncoding = [Text.Encoding]::UTF8
    $start.CreateNoWindow = $true
    $start.EnvironmentVariables['SDL_VIDEODRIVER'] = 'dummy'
    $start.EnvironmentVariables['SDL_AUDIODRIVER'] = 'dummy'
    $process = [Diagnostics.Process]::Start($start)
    try {
        if (!$process.WaitForExit(60000)) { throw "Timeout $option" }
        if ($process.ExitCode -ne 0) { throw "$option failed ($($process.ExitCode))" }
        return $process.StandardOutput.ReadToEnd()
    } finally {
        $process.Dispose()
    }
}

$folders = Invoke-DesktopCheck '--check-folders' | ConvertFrom-StringData
$map = @{ Music='MyMusic'; Videos='MyVideos'; Pictures='MyPictures'; Documents='MyDocuments'; Data='LocalApplicationData' }
foreach ($key in $map.Keys) {
    $expected = [Environment]::GetFolderPath($map[$key], 'DoNotVerify')
    if ($key -eq 'Data') { $expected = Join-Path $expected 'KPlayer' }
    if (!$expected -or $folders[$key] -ne $expected.Replace('\','/')) { throw "Unexpected $key" }
}
$settings = Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\User Shell Folders'
$downloads = $settings.'{374DE290-123F-4565-9164-39C4925E467B}'
if (!$folders.Downloads -or ($downloads -and $folders.Downloads -ne $downloads.Replace('\','/'))) {
    throw 'Unexpected Downloads'
}
Write-Output 'Known folders OK'
Invoke-DesktopCheck '--desktop-test' | Out-Null
Write-Output 'Desktop and VLC OK'
