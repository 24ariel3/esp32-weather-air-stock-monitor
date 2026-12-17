@echo off
setlocal
set "IDF_TOOLS_PATH=S:\Programs\esp\.espressif"
set "PATH=%IDF_TOOLS_PATH%\python_env\idf5.4_py3.11_env\Scripts;%IDF_TOOLS_PATH%\tools\idf-python\3.11.2;%PATH%"
call S:\Programs\esp\esp-idf\export.bat
if errorlevel 1 exit /b %errorlevel%
"%IDF_TOOLS_PATH%\python_env\idf5.4_py3.11_env\Scripts\python.exe" "%IDF_PATH%\tools\idf.py" -C "%~dp0..\firmware" reconfigure
exit /b %errorlevel%
