@echo off
rem Gera o pacote de uma versao: compila as duas placas, confere e monta
rem versoes\siir-vX.Y.Z\ e versoes\siir-vX.Y.Z.zip. A versao vem de src\versao.h.
rem Resultados em tools\windows\saida\versao_*.txt (e o codigo de saida em .codigo).
chcp 65001 >nul
setlocal
cd /d "%~dp0..\.."
set "PIO=%USERPROFILE%\.platformio\penv\Scripts\platformio.exe"
set "PY=%USERPROFILE%\.platformio\penv\Scripts\python.exe"
if not exist "%PIO%" set "PIO=pio"
if not exist "%PY%" set "PY=python"
if not exist tools\windows\saida mkdir tools\windows\saida
set "S=tools\windows\saida"

echo [1/2] Compilando as duas placas (campo e bancada)...
"%PIO%" run -e campo -e esp32dev > "%S%\versao_compilar.txt" 2>&1
>"%S%\versao_compilar.codigo" echo %ERRORLEVEL%

echo [2/2] Conferindo e montando o pacote...
"%PY%" tools\empacotar_versao.py > "%S%\versao_pacote.txt" 2>&1
>"%S%\versao_pacote.codigo" echo %ERRORLEVEL%
type "%S%\versao_pacote.txt"

echo.
echo Pronto. Resultados em %S%
timeout /t 15 >nul
