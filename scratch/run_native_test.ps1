param(
    [ValidateRange(1, 86400)][int]$Timeout = 10,
    [int]$Display = 1,
    [string[]]$Expect = @(),
    [string]$Game,
    [string]$Elf,
    [switch]$Capture
)

$python = "C:\msys64\clang64\bin\python.exe"
if (-not (Test-Path -LiteralPath $python)) { $python = "python" }

$arguments = @("$PSScriptRoot\auto_test.py", "native", $Timeout, "--display=$Display")
if ($Game) { $arguments += "--game=$Game" }
if ($Elf) { $arguments += "--elf=$Elf" }
if ($Capture) { $arguments += "--capture" }
foreach ($marker in $Expect) { $arguments += "--expect=$marker" }

& $python @arguments
exit $LASTEXITCODE
