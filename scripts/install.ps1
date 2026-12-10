param(
    [string]$FirmwareDir = (Join-Path $PSScriptRoot "..\firmware")
)

$ErrorActionPreference = "Stop"

$RepoRoot = Resolve-Path (Join-Path $PSScriptRoot "..")
if (-not (Test-Path $FirmwareDir)) {
    throw "Meshtastic firmware directory not found at '$FirmwareDir'. Clone https://github.com/meshtastic/firmware first."
}
$FirmwareRoot = (Resolve-Path $FirmwareDir).Path

# 1. Copy src/modules/ROARnet/*
$SrcModuleDir = Join-Path $RepoRoot "src\modules\ROARnet"
$DstModuleDir = Join-Path $FirmwareRoot "src\modules\ROARnet"
New-Item -ItemType Directory -Path $DstModuleDir -Force | Out-Null
Copy-Item -Path (Join-Path $SrcModuleDir "*") -Destination $DstModuleDir -Force
Write-Host "[OK] Copied ROARnet module files to $DstModuleDir"

# 2. Patch src/modules/Modules.cpp
$ModulesCpp = Join-Path $FirmwareRoot "src\modules\Modules.cpp"
$modulesContent = Get-Content -Path $ModulesCpp -Raw

if ($modulesContent -notmatch "ENABLE_PRISM_LED_MODULE") {
    $includeAnchor = '#include "ReplyBotModule.h"'
    $includeInsertion = @'
#include "ReplyBotModule.h"
#endif
#ifdef ENABLE_PRISM_LED_MODULE
#include "modules/ROARnet/PrismLEDModule.h"
'@
    if ($modulesContent -match '#if !MESHTASTIC_EXCLUDE_REPLYBOT\r?\n#include "ReplyBotModule\.h"\r?\n#endif') {
        $modulesContent = [regex]::Replace(
            $modulesContent,
            '(#if !MESHTASTIC_EXCLUDE_REPLYBOT\r?\n#include "ReplyBotModule\.h"\r?\n#endif)',
            "`$1`n#ifdef ENABLE_PRISM_LED_MODULE`n#include `"modules/ROARnet/PrismLEDModule.h`"`n#endif",
            1
        )
    } else {
        throw "Could not find ReplyBotModule include anchor in Modules.cpp. Please add #include `"modules/ROARnet/PrismLEDModule.h`" manually."
    }

    if ($modulesContent -match '// new ReplyModule\(\);') {
        $modulesContent = [regex]::Replace(
            $modulesContent,
            '(// new ReplyModule\(\);)',
            "`$1`n#ifdef ENABLE_PRISM_LED_MODULE`n    prismLEDModule = new PrismLEDModule();`n#endif",
            1
        )
    } else {
        throw "Could not find ReplyModule instantiation anchor in Modules.cpp. Please add 'prismLEDModule = new PrismLEDModule();' manually."
    }

    Set-Content -Path $ModulesCpp -Value $modulesContent -NoNewline
    Write-Host "[OK] Patched $ModulesCpp"
} else {
    Write-Host "[SKIP] $ModulesCpp already contains ENABLE_PRISM_LED_MODULE"
}

# 3. Patch variants/esp32s3/seeed_xiao_s3/platformio.ini
$VariantIni = Join-Path $FirmwareRoot "variants\esp32s3\seeed_xiao_s3\platformio.ini"
$iniContent = Get-Content -Path $VariantIni -Raw

if ($iniContent -notmatch "ENABLE_PRISM_LED_MODULE") {
    $iniContent = [regex]::Replace(
        $iniContent,
        '(-D\s+SEEED_XIAO_S3)',
        "`$1`n  -D ENABLE_PRISM_LED_MODULE",
        1
    )
    Write-Host "[OK] Added -D ENABLE_PRISM_LED_MODULE to $VariantIni"
} else {
    Write-Host "[SKIP] $VariantIni already defines ENABLE_PRISM_LED_MODULE"
}

if ($iniContent -notmatch "goBILDA-Prism-Arduino-Library") {
    if ($iniContent -match '(?m)^lib_deps\s*=') {
        $iniContent = [regex]::Replace(
            $iniContent,
            '(?m)^(lib_deps\s*=.*)',
            "`$1`n  https://github.com/goBILDA-Official/goBILDA-Prism-Arduino-Library.git",
            1
        )
    } else {
        $iniContent = $iniContent.TrimEnd() + "`nlib_deps =`n  `${esp32s3_base.lib_deps}`n  https://github.com/goBILDA-Official/goBILDA-Prism-Arduino-Library.git`n"
    }
    Write-Host "[OK] Added goBILDA-Prism-Arduino-Library to lib_deps in $VariantIni"
} else {
    Write-Host "[SKIP] $VariantIni already references goBILDA-Prism-Arduino-Library"
}

Set-Content -Path $VariantIni -Value $iniContent -NoNewline

Write-Host ""
Write-Host "ROARnet integration complete! Open '$FirmwareRoot' in VS Code and build the 'seeed-xiao-s3' PlatformIO environment."
