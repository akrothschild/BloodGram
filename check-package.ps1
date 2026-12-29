param([Parameter(Mandatory)][string]$Folder)
$ErrorActionPreference='Stop'
# Check both single-byte paths and paths embedded as UTF-16LE.
foreach($file in Get-ChildItem -LiteralPath $Folder -File -Force){
    $bytes=[IO.File]::ReadAllBytes($file.FullName)
    $text=[Text.Encoding]::ASCII.GetString($bytes).Replace([string][char]0,'')
    if($text -match '(?i)[a-z]:[\\/]users[\\/]|[a-z]:[\\/]documents and settings[\\/]|/home/[\w.-]+/|/Users/[\w.-]+/'){
        throw "Local profile path detected in $($file.Name). Rebuild before publishing."
    }
    if($text -cmatch 'github_pat_[A-Za-z0-9_]{30,}|tg://login\?token=[\w-]{20,}|api_hash.{0,14}[a-fA-F0-9]{32}|-----BEGIN (RSA |EC |OPENSSH )?PRIVATE KEY-----'){
        throw "Possible secret in $($file.Name). Review before publishing."
    }
}
Write-Host 'Package path and credential checks passed.'
