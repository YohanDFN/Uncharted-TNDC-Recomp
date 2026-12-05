param(
    [ValidateRange(1, 86400)][int]$Duration = 30,
    [string]$Modules = "",
    [string[]]$Expect = @(),
    [ValidateRange(0, 86400)][double]$ObserveSeconds = 0.5,
    [switch]$Diagnostic
)

$python = "C:\msys64\clang64\bin\python.exe"
if (-not (Test-Path -LiteralPath $python)) { $python = "python" }

$arguments = @("$PSScriptRoot\auto_test.py", "hybrid", $Duration)
if ($Modules) { $arguments += "--modules=$Modules" }
if ($Diagnostic) { $arguments += "--diagnostic" }
$arguments += "--observe-seconds=$($ObserveSeconds.ToString([Globalization.CultureInfo]::InvariantCulture))"
foreach ($marker in $Expect) { $arguments += "--expect=$marker" }

& $python @arguments
exit $LASTEXITCODE
