param([switch]$Probe)
$ErrorActionPreference='Stop'
$base="$env:LOCALAPPDATA\Temp\opencode"
$work="$base\revc-adv-scm"
$env:PATH="$base\cru-py\tools;$base\cru-py\tools\Scripts;$base\cru-git\cmd;$env:PATH"
$env:PLATFORMIO_CORE_DIR="$base\cru-pio"
$env:IDF_TOOLS_PATH="$base\cru-idf"
$env:PYTHONUTF8='1'
$env:PLATFORMIO_SETTING_ENABLE_TELEMETRY='no'
$env:PLATFORMIO_SETTING_CHECK_PLATFORMIO_INTERVAL='0'
$env:TEMP=$base
$env:TMP=$base
if(!(Test-Path "$work\main")){
    New-Item -ItemType Directory -Force "$work\main" | Out-Null
    foreach($f in 'platformio.ini','partitions.csv','sdkconfig.defaults'){Copy-Item "$PSScriptRoot\..\Cardputer-AI-RU\firmware\$f" $work}
}
(Get-Content "$PSScriptRoot\..\Cardputer-AI-RU\firmware\sdkconfig.defaults") -replace 'CONFIG_ESP_MAIN_TASK_STACK_SIZE=12288','CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192' | Set-Content "$work\sdkconfig.defaults" -Encoding ASCII
Add-Content "$work\sdkconfig.defaults" "`nCONFIG_LOG_DEFAULT_LEVEL_ERROR=y`nCONFIG_NEWLIB_NANO_FORMAT=y`nCONFIG_COMPILER_OPTIMIZATION_ASSERTIONS_SILENT=y`nCONFIG_FATFS_SECTOR_512=y" -Encoding ASCII
Add-Content "$work\sdkconfig.defaults" "CONFIG_FATFS_USE_FASTSEEK=y`nCONFIG_FATFS_FAST_SEEK_BUFFER_SIZE=64" -Encoding ASCII
Add-Content "$work\sdkconfig.defaults" "CONFIG_ESP_ERR_TO_NAME_LOOKUP=n`nCONFIG_COMPILER_OPTIMIZATION_CHECKS_SILENT=y" -Encoding ASCII
if((Test-Path "$work\sdkconfig.cardputer") -and (Select-String -Quiet -Path "$work\sdkconfig.cardputer" -Pattern '^CONFIG_ESP_ERR_TO_NAME_LOOKUP=y')){
    Move-Item "$work\sdkconfig.cardputer" "$work\sdkconfig.before-error-table" -Force
}
if((Test-Path "$work\sdkconfig.cardputer") -and (!(Select-String -Quiet -Path "$work\sdkconfig.cardputer" -Pattern '^CONFIG_FATFS_USE_FASTSEEK=y') -or !(Select-String -Quiet -Path "$work\sdkconfig.cardputer" -Pattern '^CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192'))){
    Move-Item "$work\sdkconfig.cardputer" "$work\sdkconfig.before-seek" -Force
}
Copy-Item "$PSScriptRoot\CMakeLists.txt" $work
Copy-Item "$PSScriptRoot\main\*" "$work\main" -Force -Recurse
if($Probe){Add-Content "$work\main\game.h" "`n#define VC_PROBE 1" -Encoding ASCII}
Push-Location $work
try{
    $ErrorActionPreference='Continue'
    & "$base\cru-py\tools\python.exe" -m platformio run -e cardputer -j 6 *> "$base\revc-adv-build.log"
    $result=$LASTEXITCODE
    Get-Content "$base\revc-adv-build.log" -Tail 14
    if($result){exit $result}
    Copy-Item '.pio\build\cardputer\firmware.bin' "$PSScriptRoot\reVC-test.bin"
}finally{Pop-Location}
