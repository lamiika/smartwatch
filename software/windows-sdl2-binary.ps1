$SdkDir   = Join-Path $PSScriptRoot "SiFli-SDK"
$BuildDir = Join-Path $PSScriptRoot "src\rtt\project\build_pc_hcpu"

if (-not (Test-Path $BuildDir)) {
    Write-Error "Build directory not found: $BuildDir"
    exit 1
}

# Find SDL2.dll inside SiFli-SDK (prefer x86 folder if multiple architectures exist)
$SdlDll = Get-ChildItem -Path $SdkDir -Filter "SDL2.dll" -Recurse -ErrorAction SilentlyContinue |
          Sort-Object { $_.FullName -notmatch "\\x86\\" } |
          Select-Object -First 1

if ($null -eq $SdlDll) {
    Write-Error "Could not find SDL2.dll anywhere under $SdkDir"
    exit 1
}

Copy-Item -Path $SdlDll.FullName -Destination $BuildDir -Force
Write-Host "Copied $($SdlDll.FullName) -> $BuildDir" -ForegroundColor Green

