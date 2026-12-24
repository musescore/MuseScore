REM @echo off
ECHO "MuseScore build"

SET ARTIFACTS_DIR=build.artifacts
SET BUILD_NUMBER=
SET CRASH_LOG_SERVER_URL=
SET BUILD_CRASHPAD_CLIENT=OFF
SET BUILD_WIN_PORTABLE=OFF
SET DEBUG_INFO=ON

:GETOPTS
IF "%~1" == "" GOTO ENDOPTS
IF /I "%~1" == "-n"              ( SET "BUILD_NUMBER=%~2" & GOTO NEXTOPT )
IF /I "%~1" == "--crash_log_url" ( SET "CRASH_LOG_SERVER_URL=%~2" & SET "BUILD_CRASHPAD_CLIENT=ON" & GOTO NEXTOPT )
IF /I "%~1" == "--portable"      ( SET "BUILD_WIN_PORTABLE=%~2" & GOTO NEXTOPT )
IF /I "%~1" == "--debug_info"    ( SET "DEBUG_INFO=%~2" & GOTO NEXTOPT )
ECHO "Unknown parameter passed: %~1"
EXIT /b 1
:NEXTOPT
SHIFT
SHIFT
GOTO GETOPTS
:ENDOPTS

IF "%BUILD_NUMBER%" == "" ( ECHO "error: not set BUILD_NUMBER" & EXIT /b 1)

SET /p MUSE_APP_BUILD_MODE=<%ARTIFACTS_DIR%\env\app_build_mode.env

ECHO "MUSE_APP_BUILD_MODE: %MUSE_APP_BUILD_MODE%"
ECHO "BUILD_NUMBER: %BUILD_NUMBER%"
ECHO "CRASH_LOG_SERVER_URL: %CRASH_LOG_SERVER_URL%"
ECHO "BUILD_WIN_PORTABLE: %BUILD_WIN_PORTABLE%"

SET PRESET=ci-windows
IF /I "%BUILD_WIN_PORTABLE%" == "ON" SET PRESET=%PRESET%-portable
IF /I "%DEBUG_INFO%" == "OFF" SET PRESET=%PRESET%-no-debug-info

bash ./buildscripts/ci/tools/make_revision_env.sh
SET /p MUSESCORE_REVISION=<%ARTIFACTS_DIR%\env\build_revision.env

SET CMAKE_WRAPPER=%CD%\buildscripts\tools\cmake_wrapper.bat

:: --fresh: switching presets must not leave behind values cached by the previous one
CALL "%CMAKE_WRAPPER%" --fresh --preset %PRESET% ^
    -DMUSE_APP_BUILD_MODE=%MUSE_APP_BUILD_MODE% ^
    -DCMAKE_BUILD_NUMBER=%BUILD_NUMBER% ^
    -DMUSESCORE_REVISION=%MUSESCORE_REVISION% ^
    -DMUSE_MODULE_DIAGNOSTICS_CRASHPAD_CLIENT=%BUILD_CRASHPAD_CLIENT% ^
    "-DMUSE_MODULE_DIAGNOSTICS_CRASHREPORT_URL=%CRASH_LOG_SERVER_URL%" || EXIT /b 1
CALL "%CMAKE_WRAPPER%" --build build.release || EXIT /b 1
CALL "%CMAKE_WRAPPER%" --install build.release || EXIT /b 1

bash ./buildscripts/ci/tools/make_release_channel_env.sh -c %MUSE_APP_BUILD_MODE%
bash ./buildscripts/ci/tools/make_version_env.sh %BUILD_NUMBER%
bash ./buildscripts/ci/tools/make_branch_env.sh
