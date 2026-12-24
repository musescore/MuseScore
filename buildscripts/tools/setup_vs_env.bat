@echo off
rem SPDX-License-Identifier: GPL-3.0-only
rem MuseScore-Studio-CLA-applies
rem
rem MuseScore Studio
rem Music Composition & Notation
rem
rem Copyright (C) 2026 MuseScore Limited
rem
rem This program is free software: you can redistribute it and/or modify
rem it under the terms of the GNU General Public License version 3 as
rem published by the Free Software Foundation.
rem
rem This program is distributed in the hope that it will be useful,
rem but WITHOUT ANY WARRANTY; without even the implied warranty of
rem MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
rem GNU General Public License for more details.
rem
rem You should have received a copy of the GNU General Public License
rem along with this program.  If not, see <https://www.gnu.org/licenses/>.

rem  Sets up the Visual Studio environment in the calling process, so use CALL to run this

echo "Setup VS Environment"
set VC_TOOLS_COMPONENT=Microsoft.VisualStudio.Component.VC.Tools.x86.x64
set VCVARS=vcvars64.bat
if /I "%PROCESSOR_ARCHITECTURE%" == "ARM64" (
    set VC_TOOLS_COMPONENT=Microsoft.VisualStudio.Component.VC.Tools.ARM64
    set VCVARS=vcvarsarm64.bat
)
set VSWHERE="C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`%VSWHERE% -latest -products * -requires %VC_TOOLS_COMPONENT% -property installationPath`) do (
    set VS_INSTALL_DIR=%%i
)
echo "VS_INSTALL_DIR: %VS_INSTALL_DIR%"
echo "PATH: %PATH%"

CALL "%VS_INSTALL_DIR%\VC\Auxiliary\Build\%VCVARS%"
