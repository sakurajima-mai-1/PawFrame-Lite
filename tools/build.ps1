param([string]$Cli='arduino-cli',[string]$Config='')
$ErrorActionPreference='Stop'
$options=@()
if($Config){$options+=@('--config-file',$Config)}
$board='esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=4M,FlashMode=qio,PSRAM=enabled,PartitionScheme=default'
& $Cli compile @options --fqbn $board --warnings all --build-path (Join-Path $env:TEMP 'PawFrame-Example-build') (Join-Path $PSScriptRoot '../firmware/PawFrame')
if($LASTEXITCODE){throw 'Build failed'}
