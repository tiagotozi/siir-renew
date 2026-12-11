@echo off
rem Roda o verificador eletrico (ERC) dos esquematicos e o DRC das placas com o kicad-cli.
rem Duplo clique. Resultados em tools\windows\saida\ (JSON e texto).
chcp 65001 >nul
setlocal
cd /d "%~dp0..\.."
set "KC=C:\Program Files\KiCad\10.0\bin\kicad-cli.exe"
if not exist "%KC%" (
  echo kicad-cli nao encontrado em "%KC%"
  timeout /t 10 >nul
  exit /b 1
)
if not exist tools\windows\saida mkdir tools\windows\saida
set "S=tools\windows\saida"
"%KC%" version > "%S%\kicad_versao.txt" 2>&1

for %%P in (placa_cpu placa_reles) do (
  echo ERC %%P...
  "%KC%" sch erc --format json --severity-all --units mm -o "%S%\erc_%%P.json" "hardware\%%P\%%P.kicad_sch" > "%S%\erc_%%P.txt" 2>&1
  if exist "hardware\%%P\%%P.kicad_pcb" (
    echo DRC %%P...
    "%KC%" pcb drc --format json --severity-all --units mm --schematic-parity --refill-zones -o "%S%\drc_%%P.json" "hardware\%%P\%%P.kicad_pcb" > "%S%\drc_%%P.txt" 2>&1
  )
)
echo.
echo Pronto. Resultados em %S%
timeout /t 10 >nul
