$ErrorActionPreference = 'Stop'
$msysRoot = if ($env:MSYS2_ROOT) { $env:MSYS2_ROOT } else { "C:\msys64" }
$compilerDir = Join-Path $msysRoot "clang64/bin"
foreach ($stage in @('vert', 'frag')) {
    $output = Join-Path $PSScriptRoot "particles_$stage.inc"
    $temporary = "$output.tmp"
    & "$compilerDir/glslc.exe" --target-env=vulkan1.0 -mfmt=c (Join-Path $PSScriptRoot "particles.$stage") -o $temporary
    if ($LASTEXITCODE -ne 0) { throw "particles.$stage compilation failed" }
    if (!(Test-Path $output) -or (Get-FileHash $temporary).Hash -ne (Get-FileHash $output).Hash) {
        Copy-Item -LiteralPath $temporary -Destination $output
    }
    Remove-Item -LiteralPath $temporary
}
