param(
  [Parameter(Mandatory = $true)]
  [string]$Port,

  [string]$Interface = "SWD",
  [int]$Frequency = 4000
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$firmware = Join-Path $root "build/Debug/stm32-f103zet6.hex"

if (-not (Test-Path -LiteralPath $firmware)) {
  throw "Firmware not found: $firmware. Run Scripts/build.ps1 first."
}

& STM32_Programmer_CLI `
  -c "port=$Port interface=$Interface freq=$Frequency" `
  -w $firmware -v -s
exit $LASTEXITCODE
