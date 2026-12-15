@echo off
rem Grava o firmware desta pasta pelo cabo USB (USB-C da placa de campo; micro-USB do DevKit na
rem bancada). Grava so o programa: senha e nome do Wi-Fi, cadastro e registros ficam como estao.
rem
rem   atualizar_usb.bat                placa de campo, porta encontrada sozinha
rem   atualizar_usb.bat campo COM5     escolhe a porta
rem   atualizar_usb.bat bancada        montagem de bancada (modulos prontos)
chcp 65001 >nul
setlocal
cd /d "%~dp0"

set "PLACA=%~1"
if "%PLACA%"=="" set "PLACA=campo"
set "PORTA="
if not "%~2"=="" set "PORTA=--port %~2"
set "D=usb\%PLACA%"
if not exist "%D%\firmware.bin" (
  echo Nao achei %D%\firmware.bin. Use: atualizar_usb.bat campo   ou   atualizar_usb.bat bancada
  goto fim
)

rem esptool: o desta pasta, o do PATH ou o que vem com o PlatformIO
set "PIOH=%USERPROFILE%\.platformio"
set "PYP=%PIOH%\penv\Scripts\python.exe"
set CMD=
if exist "%~dp0esptool.exe" set CMD="%~dp0esptool.exe"
if not defined CMD for %%E in (esptool.exe) do if not "%%~$PATH:E"=="" set CMD="%%~$PATH:E"
if not defined CMD if exist "%PIOH%\packages\tool-esptool\esptool.exe" set CMD="%PIOH%\packages\tool-esptool\esptool.exe"
if not defined CMD if exist "%PIOH%\penv\Scripts\esptool.exe" set CMD="%PIOH%\penv\Scripts\esptool.exe"
if not defined CMD if exist "%PYP%" if exist "%PIOH%\packages\tool-esptool\esptool.py" set CMD="%PYP%" "%PIOH%\packages\tool-esptool\esptool.py"
if not defined CMD if exist "%PYP%" if exist "%PIOH%\packages\tool-esptoolpy\esptool.py" set CMD="%PYP%" "%PIOH%\packages\tool-esptoolpy\esptool.py"
if not defined CMD if exist "%PYP%" if exist "%PIOH%\packages\tool-esptool\esptool\__main__.py" (
  set "PYTHONPATH=%PIOH%\packages\tool-esptool"
  set CMD="%PYP%" -m esptool
)
if not defined CMD (
  echo Nao achei o esptool. Instale o PlatformIO ou baixe o esptool para Windows
  echo e coloque o esptool.exe nesta pasta. Outra opcao, sem instalar nada:
  echo gravar pelo navegador, como explica docs\ATUALIZACAO.md
  goto fim
)

echo.
echo Gravando %D% no controlador. Nao desligue o cabo ate aparecer "Hard resetting".
echo.
rem write_flash (com sublinhado) funciona no esptool 4 e no 5 (que so avisa do nome novo)
%CMD% --chip esp32 --baud 460800 %PORTA% write_flash -z 0x1000 %D%\bootloader.bin 0x8000 %D%\partitions.bin 0xe000 %D%\boot_app0.bin 0x10000 %D%\firmware.bin
if errorlevel 1 (
  echo.
  echo A gravacao falhou. Confira: cabo USB de dados ^(nao so de carga^), driver CH340
  echo instalado ^(a porta aparece no Gerenciador de Dispositivos^) e tente de novo.
  echo Se precisar, segure BOOT, aperte e solte RESET, solte BOOT e grave de novo.
) else (
  echo.
  echo Pronto. O controlador reiniciou com a versao nova.
)
:fim
echo.
pause
