Add-Type -AssemblyName System.Windows.Forms
$credential = Import-Clixml -LiteralPath (Join-Path $env:LOCALAPPDATA 'KPlayer/r36s-ia-dev.xml')
$code = [System.Net.NetworkCredential]::new('', $credential).Password
$groups = [regex]::Matches($code, '.{4}').Value -join '  '
[void][System.Windows.Forms.MessageBox]::Show(
    "No R36S, abra K IA, digite os 20 caracteres sem espaços e pressione Y.`n`n$groups`n`nGuarde o código em segredo. Ele permite usar o seu serviço de teste.",
    'K Player | Acesso privado', 'OK', 'Information')
