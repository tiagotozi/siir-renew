@echo off
rem Gera os arquivos de fabricacao das duas placas com o kicad-cli (KiCad 10).
rem Duplo clique. Sai em tools\windows\saida\fabricacao\:
rem   <placa>-gerber.zip      Gerbers + furacao: e este arquivo que vai para a fabrica (JLCPCB, PCBWay...)
rem   <placa>\posicao.csv     posicao dos componentes (montagem pela fabrica)
rem   <placa>\bom.csv         lista de materiais
rem As zonas de GND sao preenchidas na hora (--check-zones); o .kicad_pcb nao e alterado.
chcp 65001 >nul
setlocal EnableDelayedExpansion
cd /d "%~dp0..\.."
set "KC=C:\Program Files\KiCad\10.0\bin\kicad-cli.exe"
if not exist "%KC%" (
  echo kicad-cli nao encontrado em "%KC%"
  timeout /t 10 >nul
  exit /b 1
)
set "F=tools\windows\saida\fabricacao"
if exist "%F%" rmdir /s /q "%F%"
mkdir "%F%"
set "CAMADAS=F.Cu,B.Cu,F.Paste,B.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts"

for %%P in (placa_cpu placa_reles) do (
  echo Fabricacao %%P...
  mkdir "%F%\%%P\gerber"
  "%KC%" pcb export gerbers --check-zones --subtract-soldermask -l %CAMADAS% -o "%F%\%%P\gerber" "hardware\%%P\%%P.kicad_pcb" > "%F%\%%P_gerbers.txt" 2>&1
  >"%F%\%%P_gerbers.codigo" echo !ERRORLEVEL!
  "%KC%" pcb export drill --format excellon --excellon-units mm --excellon-separate-th --generate-map --map-format gerberx2 -o "%F%\%%P\gerber/" "hardware\%%P\%%P.kicad_pcb" > "%F%\%%P_furacao.txt" 2>&1
  >"%F%\%%P_furacao.codigo" echo !ERRORLEVEL!
  "%KC%" pcb export pos --side both --format csv --units mm --exclude-dnp -o "%F%\%%P\posicao.csv" "hardware\%%P\%%P.kicad_pcb" > "%F%\%%P_posicao.txt" 2>&1
  >"%F%\%%P_posicao.codigo" echo !ERRORLEVEL!
  copy /y "hardware\%%P\bom.csv" "%F%\%%P\bom.csv" >nul
  powershell -NoProfile -Command "Compress-Archive -Force -Path '%F%\%%P\gerber\*' -DestinationPath '%F%\%%P-gerber.zip'" > "%F%\%%P_zip.txt" 2>&1
  >"%F%\%%P_zip.codigo" echo !ERRORLEVEL!
)
echo.
echo Pronto. Arquivos em %F%
timeout /t 10 >nul
