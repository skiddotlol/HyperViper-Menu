$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$files = 'build/libhyperviper-menu-scotland2.so', 'extern/libflamingo.so', 'scripts/run-android.sh',
         'README.md', 'LICENSE' | ForEach-Object { Join-Path $root $_ }
$missing = $files | Where-Object { -not (Test-Path $_) }
if ($missing) { throw "Missing: $($missing -join ', '). Run setup.ps1 and build.ps1 first." }
$stage = Join-Path $root 'build/package'
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory "$stage/source" | Out-Null
Copy-Item $files $stage
Copy-Item -Recurse "$root/src", "$root/scripts", "$root/tests", "$root/CMakeLists.txt" "$stage/source"
$zip = Join-Path $root 'hyperviper-menu-scotland2.zip'
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
if (Test-Path $zip) { Remove-Item $zip }
$stage = (Resolve-Path $stage).Path
$archive = [IO.Compression.ZipFile]::Open($zip, 'Create')
try {
    foreach ($f in Get-ChildItem $stage -Recurse -File) {
        $name = $f.FullName.Substring($stage.Length + 1).Replace('\', '/')
        [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $f.FullName, $name)
    }
} finally { $archive.Dispose() }
Write-Host "Created $zip"
