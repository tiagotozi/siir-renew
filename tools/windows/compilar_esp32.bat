@echo off
rem Compila o firmware com o PlatformIO do Windows e roda os testes no PC.
rem Duplo clique. Resultados em tools\windows\saida\ (um .txt por etapa e o codigo de saida).
chcp 65001 >nul
setlocal
cd /d "%~dp0..\.."
set "PIO=%USERPROFILE%\.platformio\penv\Scripts\platformio.exe"
if not exist "%PIO%" set "PIO=pio"
if not exist tools\windows\saida mkdir tools\windows\saida
set "S=tools\windows\saida"

echo [1/4] Firmware da placa propria (campo)...
"%PIO%" run -e campo > "%S%\compilar_campo.txt" 2>&1
>"%S%\compilar_campo.codigo" echo %ERRORLEVEL%

echo [2/4] Firmware da bancada (esp32dev)...
"%PIO%" run -e esp32dev > "%S%\compilar_esp32dev.txt" 2>&1
>"%S%\compilar_esp32dev.codigo" echo %ERRORLEVEL%

echo [3/4] Ponte LoRa (ponte)...
"%PIO%" run -e ponte > "%S%\compilar_ponte.txt" 2>&1
>"%S%\compilar_ponte.codigo" echo %ERRORLEVEL%

echo [4/4] Testes no PC (native)...
"%PIO%" test -e native > "%S%\testes_native.txt" 2>&1
>"%S%\testes_native.codigo" echo %ERRORLEVEL%

echo.
echo Pronto. Resultados em %S%
timeout /t 10 >nul
