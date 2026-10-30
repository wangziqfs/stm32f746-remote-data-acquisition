@echo off
rem 中文：强制旧版Java按UTF-8读写，避免CubeMX重新生成时损坏中文注释。
start "" "C:\Program Files\Java\jre1.8.0_461\bin\javaw.exe" -Dfile.encoding=UTF-8 -jar "C:\ST\cubeMXEXE\STM32CubeMX.exe"
