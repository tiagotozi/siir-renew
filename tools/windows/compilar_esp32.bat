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

echo [1/3] Firmware da placa propria (campo)...
"%PIO%" run -e campo > "%S%\compilar_campo.txt" 2>&1
echo %ERRORLEVEL%> "%S%\compilar_campo.codigo"

echo [2/3] Firmware da bancada (esp32dev)...
"%PIO%" run -e esp32dev > "%S%\compilar_esp32dev.txt" 2>&1
echo %ERRORLEVEL%> "%S%\compilar_esp32dev.codigo"

echo [3/3] Testes no PC (native)...
"%PIO%" test -e native > "%S%\testes_native.txt" 2>&1
echo %ERRORLEVEL%> "%S%\testes_native.codigo"

echo.
echo Pronto. Resultados em %S%
timeout /t 10 >nul
