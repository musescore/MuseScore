@echo off
setlocal

rem  Please only use this file to do things that absolutely cannot be done within build.cmake,
rem  such as CALL a batch file to set environment variables in the current process. This is not
rem  the same as executing a batch file, which would set environment variables in a subprocess.

CALL "%~dp0setup_vs_env.bat"

cmake %*
