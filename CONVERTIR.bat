@echo off
rem Convertidor del port de Transistor para PS Vita: doble clic. Lee TU copia del juego y deja los datos en work\para_la_vita.
rem Para otra carpeta del juego: CONVERTIR.bat "D:\...\Transistor\Content"
setlocal
set "B="
if exist "C:\msys64\usr\bin\bash.exe" set "B=C:\msys64\usr\bin\bash.exe"
if not defined B if exist "C:\Program Files\Git\bin\bash.exe" set "B=C:\Program Files\Git\bin\bash.exe"
if not defined B (
  echo No encuentro bash: instala MSYS2 ^(https://www.msys2.org^) o Git para Windows. Ver INSTRUCCIONES.md.
  pause
  exit /b 1
)
set "MSYS2_PATH_TYPE=inherit"
set "MSYSTEM=UCRT64"
set "CHERE_INVOKING=1"
"%B%" -lc "bash \"$(cygpath -u '%~dp0')poc/convertir.sh\" %*"
echo.
pause
