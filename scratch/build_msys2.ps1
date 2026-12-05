param(
    [ValidateSet("All", "Hybrid", "Native")][string]$Target = "All",
    [switch]$Configure,
    [switch]$Deploy
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$msysRoot = if ($env:MSYS2_ROOT) { $env:MSYS2_ROOT } else { "C:\msys64" }
$clang = Join-Path $msysRoot "clang64"
$env:PATH = "$clang\bin;C:\Windows\system32;C:\Windows"
$env:MSYSTEM = "CLANG64"
Remove-Item Env:\VULKAN_SDK -ErrorAction SilentlyContinue

$targets = @(switch ($Target) {
    "All"    { "bb-probe"; "uncharted2-native" }
    "Hybrid" { "bb-probe" }
    "Native" { "uncharted2-native" }
})

function Update-Shaders {
    param([string]$Name, [string[]]$Sources, [string[]]$Compilers)

    $shaderDir = Join-Path $root "src/u2_standalone/shaders"
    $script = Join-Path $shaderDir "build_$Name.ps1"
    $inputs = @($script) + @($Sources | ForEach-Object { Join-Path $shaderDir $_ })
    $outputs = @($Sources | ForEach-Object { Join-Path $shaderDir ($_.Replace(".", "_") + ".inc") })
    $compilerVersions = $Compilers | ForEach-Object {
        $item = Get-Item -LiteralPath (Join-Path "$clang/bin" $_)
        "$($item.FullName) $($item.Length) $($item.LastWriteTimeUtc.Ticks)"
    }
    $signature = [ordered]@{
        Inputs = @(Get-FileHash -LiteralPath $inputs | ForEach-Object Hash)
        Compilers = @($compilerVersions)
    }
    $stamp = "out/gpu/$Name-shaders.json"
    if ((Test-Path -LiteralPath $stamp) -and !(($outputs | Where-Object { !(Test-Path -LiteralPath $_) }))) {
        $signature.Outputs = @(Get-FileHash -LiteralPath $outputs | ForEach-Object Hash)
        if ((ConvertTo-Json $signature -Compress) -ceq (Get-Content -LiteralPath $stamp -Raw).Trim()) {
            return
        }
    }

    & $script
    $signature.Outputs = @(Get-FileHash -LiteralPath $outputs | ForEach-Object Hash)
    ConvertTo-Json $signature -Compress | Set-Content -LiteralPath $stamp -Encoding ascii
}

Push-Location -LiteralPath $root
try {
    if ($Configure -or !(Test-Path -LiteralPath "out/gpu/build.ninja")) {
        $clangCMake = $clang.Replace("\", "/")
        & "$clang/bin/cmake.exe" -S gpu -B out/gpu -G Ninja `
            -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBB_PGO=off -DBB_LTO=OFF `
            "-DCMAKE_C_COMPILER=$clangCMake/bin/clang.exe" `
            "-DCMAKE_CXX_COMPILER=$clangCMake/bin/clang++.exe" `
            "-DVulkan_INCLUDE_DIR=$clangCMake/include" `
            "-DVulkan_LIBRARY=$clangCMake/lib/libvulkan-1.dll.a"
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }

    if ($Target -ne "Hybrid") {
        Update-Shaders godrays @("godrays.vert", "godrays.frag", "godrays_resolve.frag") @("glslc.exe", "glslangValidator.exe")
        Update-Shaders particles @("particles.vert", "particles.frag") @("glslc.exe")
    }
    & "$clang/bin/ninja.exe" -C out/gpu @targets
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    if ($Deploy) {
        foreach ($binary in $targets) {
            Copy-Item -LiteralPath "out/gpu/$binary.exe" -Destination "out/$binary.exe" -Force
        }
    }
} finally {
    Pop-Location
}
