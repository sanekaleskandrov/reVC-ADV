$ErrorActionPreference="Stop"
$root="$env:LOCALAPPDATA\Temp\opencode"
$work="$root\vc-copy-ram"
$pkg="$root\cru-pio\packages"
$env:IDF_PATH="$pkg\framework-espidf"
$env:IDF_TOOLS_PATH="$root\cru-pio"
$env:IDF_PYTHON_ENV_PATH="$root\cru-pio\penv\.espidf-5.5.4"
$env:Path="$env:IDF_PYTHON_ENV_PATH\Scripts;$pkg\tool-cmake\bin;$pkg\tool-ninja;$pkg\toolchain-xtensa-esp-elf\bin;$root\cru-git\cmd;$env:Path"
$env:PYTHONUTF8='1'
New-Item -ItemType Directory -Force $work | Out-Null
Copy-Item "$PSScriptRoot\*" $work -Recurse -Force
Push-Location $work
try{
    $ErrorActionPreference="Continue"
    cmake -B build -G Ninja -DIDF_TARGET=esp32s3 "-DSDKCONFIG=$work\build\sdkconfig" "-DPYTHON=$env:IDF_PYTHON_ENV_PATH\Scripts\python.exe" -DPYTHON_DEPS_CHECKED=1 *> configure.log
    if($LASTEXITCODE){Get-Content configure.log -Tail 30;exit 1}
    ninja -C build -j 8 vc_copy.elf *> build.log
    if($LASTEXITCODE){Get-Content build.log -Tail 20;exit 1}
    Get-Content build.log -Tail 6
    & "$root\cardputer-esptool-570\esptool-windows-amd64\esptool.exe" --chip esp32s3 elf2image -o build/vc_copy.bin build/vc_copy.elf
    if($LASTEXITCODE){exit 1}
}finally{Pop-Location}
