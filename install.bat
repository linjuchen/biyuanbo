@echo off
REM biyuanbo PHP C extension installer for Windows (PHP SDK + Visual Studio)
REM All features are enabled by default; no --enable-biyuanbo needed.
setlocal

if "%PHP_SDK%"=="" (
  echo ERROR: PHP_SDK is not set. Point it to your PHP SDK directory, e.g. C:\php\typePhp\SDK
  exit /b 1
)

cd /d "%~dp0"
call "%PHP_SDK%\phpize.bat" || exit /b 1
configure.js || exit /b 1
nmake || exit /b 1

echo.
echo Build succeeded. Copy the generated php_biyuanbo.dll into your PHP ext directory
echo (see php -r "echo ini_get('extension_dir');") and add this line to php.ini:
echo   extension=biyuanbo
echo.
