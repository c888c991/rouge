@echo off
call "E:\UE_5.6\Engine\Build\BatchFiles\Build.bat" RougeEditor Win64 Development -Project="E:\workbudy\spaces\2026_12_20_20-36-00\rouge\Rouge.uproject" -WaitMutex -NoUBA -MaxParallelActions=2
echo.
echo ================================================
echo   BUILD FINISHED.  Exit code: %ERRORLEVEL%
echo   ( exit code 0 = success )
echo ================================================
echo.
pause
