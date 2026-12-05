$ErrorActionPreference = 'Stop'
$msysRoot = if ($env:MSYS2_ROOT) { $env:MSYS2_ROOT } else { "C:\msys64" }
$compilerDir = Join-Path $msysRoot "clang64/bin"
foreach ($shader in @('godrays.vert', 'godrays.frag', 'godrays_resolve.frag')) {
    $output = Join-Path $PSScriptRoot ($shader.Replace('.', '_') + '.inc')
    $temporary = "$output.tmp"
    if ($shader -eq 'godrays.vert') {
        & "$compilerDir/glslc.exe" --target-env=vulkan1.0 -mfmt=c (Join-Path $PSScriptRoot $shader) -o $temporary
        if ($LASTEXITCODE -ne 0) { throw "$shader compilation failed" }
    } else {
        & "$compilerDir/glslangValidator.exe" --target-env vulkan1.0 -x (Join-Path $PSScriptRoot $shader) -o $temporary
        if ($LASTEXITCODE -ne 0) { throw "$shader compilation failed" }
        $words = (Get-Content -LiteralPath $temporary -Raw) -replace '(?m)^\s*//[^\r\n]*\r?\n', ''
        Set-Content -LiteralPath $temporary -Value ("{`n" + $words.Trim() + "`n}") -Encoding ascii
    }
    if (!(Test-Path $output) -or (Get-FileHash $temporary).Hash -ne (Get-FileHash $output).Hash) {
        Copy-Item -LiteralPath $temporary -Destination $output
    }
    Remove-Item -LiteralPath $temporary
}
