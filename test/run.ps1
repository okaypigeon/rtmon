# Builds the PC test with Visual Studio and runs it.
$root = Split-Path $PSScriptRoot
$out = Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Force $out | Out-Null
Copy-Item "$root\inc\*.h", "$root\src\*.c", "$PSScriptRoot\test.c" $out -Force
$utf8 = New-Object Text.UTF8Encoding $false

# In the copy only, turn register addresses into variables and drop the ARM instructions.
$t = [IO.File]::ReadAllText("$out\regs.h")
$t = [regex]::Replace($t, '#define (\w+)\s+\(\((\w+)\s*\*\)0x4\w+u\)', 'extern $2 f_$1;' + "`n" + '#define $1 (&f_$1)')
$t = [regex]::Replace($t, '__asm volatile \([^;]*\);', '')
$t = $t -replace '#define FLASH_ACR .*', "extern uint32_t f_FLASH_ACR, f_SYST[3], f_ISER[8], f_ICER[8], f_ICPR[8], f_SHPR3; extern uint16_t f_FLASH_KB; extern uint8_t f_IPR[64];`n#define FLASH_ACR f_FLASH_ACR"
$t = $t -replace '#define FLASH_KB .*', '#define FLASH_KB f_FLASH_KB'
$t = $t -replace '#define SYST_CSR .*', '#define SYST_CSR f_SYST[0]' -replace '#define SYST_RVR .*', '#define SYST_RVR f_SYST[1]' -replace '#define SYST_CVR .*', '#define SYST_CVR f_SYST[2]'
$t = $t -replace '#define NVIC_ISER .*', '#define NVIC_ISER f_ISER' -replace '#define NVIC_ICER .*', '#define NVIC_ICER f_ICER' -replace '#define NVIC_ICPR .*', '#define NVIC_ICPR f_ICPR' -replace '#define NVIC_IPR .*', '#define NVIC_IPR f_IPR' -replace '#define SCB_SHPR3 .*', '#define SCB_SHPR3 f_SHPR3'
[IO.File]::WriteAllText("$out\regs.h", $t, $utf8)
$m = [IO.File]::ReadAllText("$out\main.c")
$m = $m -replace '__attribute__\(\(noinline\)\) ', '' -replace '__asm volatile \("nop"\);', ''
[IO.File]::WriteAllText("$out\main.c", $m, $utf8)

$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath
$bat = "@echo off`r`ncall `"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul 2>nul`r`ncd /d `"$out`"`r`ncl /nologo /std:c17 /W3 /I. test.c cli.c latency.c tim.c uart.c flashlog.c gpio.c /Fe:test.exe`r`n"
[IO.File]::WriteAllText("$out\build.bat", $bat, [Text.Encoding]::Default)
cmd /c "`"$out\build.bat`""
if ($LASTEXITCODE) { exit 1 }
& "$out\test.exe"
exit $LASTEXITCODE
