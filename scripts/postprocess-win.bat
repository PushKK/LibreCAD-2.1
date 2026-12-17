@ECHO OFF

REM from librecad/src goto LibreCAD root folder
REM CAUTION! pushd isn't tolerant for /, use \
pushd ..\..
cd > PWD
set /p LC_PWD= < PWD
del PWD

set LC_RESOURCEDIR=%LC_PWD%\windows\resources
set LC_TSDIRLC=%LC_PWD%\librecad\src\ts
set LC_TSDIRPI=%LC_PWD%\plugins\ts
set LC_NSISDIR=%LC_PWD%\scripts\postprocess-windows

REM Postprocess for windows
echo "Copying support files (fonts, patterns, library)..."
if not exist "%LC_RESOURCEDIR%" (mkdir "%LC_RESOURCEDIR%")

REM Задача 1: рекурсивно копируем всё содержимое librecad\support\ в %LC_RESOURCEDIR%\
xcopy "librecad\support\*" "%LC_RESOURCEDIR%\" /E /I /Y /Q

REM Задача 2: компилируем все переводы (.ts) напрямую в папку %LC_RESOURCEDIR%\qm\
echo "Generating Translations..."
if not exist "%LC_RESOURCEDIR%\qm\" (mkdir "%LC_RESOURCEDIR%\qm")

for /R "librecad" %%F in (*.ts) do (
    lrelease "%%F" -qm "%LC_RESOURCEDIR%\qm\%%~nF.qm"
)

for /R "plugins" %%F in (*.ts) do (
    lrelease "%%F" -qm "%LC_RESOURCEDIR%\qm\%%~nF.qm"
)

REM Create NSIS-Include file
set LC_SCMREV_NSH=%LC_NSISDIR%\generated_scmrev.nsh
echo Create %LC_SCMREV_NSH% for NSIS Installer
echo ;CAUTION! >%LC_SCMREV_NSH%
echo ;this file is created by postprocess-win.bat during build process >>%LC_SCMREV_NSH%
echo ;changes will be overwritten, use custom.nsh for local settings >>%LC_SCMREV_NSH%
echo. >>%LC_SCMREV_NSH%
echo !define SCMREVISION "%1" >>%LC_SCMREV_NSH%
echo. >>%LC_SCMREV_NSH%

if exist %LC_NSISDIR%\custom-*.ns? (
	echo.
	echo Warning!
	echo An old NSIS custom include file was found!
	echo Please, rename it to custom.nsh.
	echo.
)

REM return to librecad/src
popd
