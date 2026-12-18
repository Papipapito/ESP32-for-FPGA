# compilar_s3.ps1 - compila (y si se da -Puerto, graba) el firmware de la ESP32-S3 de la MSXimus Z (Waveshare ESP32-S3-LCD-1.69)
# con su propia tabla de particiones, partitions_s3.csv: la de partitions.csv (la de las C6) con un segundo hueco de aplicacion para
# que el companion de la Z pueda actualizarla por su UART (tecla E de F12 -> U). 18/12/2026.
#
#   .\tools\compilar_s3.ps1                       compila: deja ESP32-UNAPI-Firmware.ino.bin (para ota_publicar.py --s3) en .\build_s3
#   .\tools\compilar_s3.ps1 -Puerto COM5          compila y graba por el USB-C de la S3 (bootloader, tabla, otadata y la app;
#                                                 la FFat y la NVS no se tocan: la WiFi y los certificados se quedan)
#   .\tools\compilar_s3.ps1 -Version 2026.12.20   otra FW_BUILD (la que contesta la orden 'v'); por defecto la de ESP32-UNAPI-Firmware.ino
#
# arduino-cli exige que la carpeta del sketch se llame como el .ino y usa el partitions.csv del sketch antes que el del FQBN: por
# eso se compila una copia en %TEMP% con partitions_s3.csv puesto como partitions.csv. El repositorio no cambia.
param([string]$Puerto = "", [string]$Version = "")
$ErrorActionPreference = "Stop"
$cli = "$env:LOCALAPPDATA\Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"
if (-not (Test-Path $cli)) { $cli = "arduino-cli" }
$repo = Split-Path -Parent $PSScriptRoot
$tmp = Join-Path $env:TEMP "s3_sketch\ESP32-UNAPI-Firmware"
if (Test-Path $tmp) { Remove-Item -Recurse -Force $tmp }
New-Item -ItemType Directory -Force $tmp | Out-Null
Get-ChildItem $repo -File | Where-Object { $_.Extension -in ".ino", ".h", ".cpp", ".c", ".csv" } | Copy-Item -Destination $tmp
Copy-Item (Join-Path $repo "partitions_s3.csv") (Join-Path $tmp "partitions.csv") -Force
$flags = "-DESP32_S3_LCD169"
if ($Version) { $flags += " -DFW_BUILD=\`"$Version\`"" }
$fqbn = "esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=default,UploadMode=default,FlashMode=qio,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB"
$out = Join-Path $repo "build_s3"
$cache = Join-Path $out "cache"                        # carpeta de compilacion fija (build_s3\cache, ignorada por git): la segunda vez tarda minutos
$args_ = @("compile", "--fqbn", $fqbn, "--build-property", "compiler.cpp.extra_flags=$flags", "--output-dir", $out, "--build-path", $cache)
if ($Puerto) { $args_ += @("--upload", "-p", $Puerto) }
& $cli @args_ $tmp
if ($LASTEXITCODE -ne 0) { throw "arduino-cli: error $LASTEXITCODE" }
$bin = Join-Path $out "ESP32-UNAPI-Firmware.ino.bin"
"{0}  {1} B" -f $bin, (Get-Item $bin).Length
