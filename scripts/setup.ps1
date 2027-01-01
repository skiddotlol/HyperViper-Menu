$ErrorActionPreference = 'Stop'
$extern = Join-Path $PSScriptRoot '../extern'
New-Item -ItemType Directory -Force $extern | Out-Null
$files = @(
    @{ Name = 'libflamingo.so'
       Url  = 'https://github.com/QuestPackageManager/Flamingo/releases/download/v1.2.1/libflamingo.so'
       Hash = '654cfe34d5a3f2bbe550eb9dfb4aa8d48a8b770583fe60069ce45d990bddedbe' },
    @{ Name = 'libsl2.so'
       Url  = 'https://github.com/sc2ad/scotland2/releases/download/v0.1.7/libsl2.so'
       Hash = '3c34627ede42c9281a0d28147bc222424c5dc451263a14c7a9ab6a88331890fe' }
)
$ProgressPreference = 'SilentlyContinue'
foreach ($f in $files) {
    $path = Join-Path $extern $f.Name
    if (-not (Test-Path $path)) { Invoke-WebRequest -UseBasicParsing $f.Url -OutFile $path }
    if ((Get-FileHash $path -Algorithm SHA256).Hash -ne $f.Hash) {
        Remove-Item $path
        throw "$($f.Name) doesn't match its expected hash, so it was deleted. Run this again."
    }
    Write-Host "OK $($f.Name)"
}
