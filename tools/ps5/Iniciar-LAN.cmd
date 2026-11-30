@echo off
setlocal
where node.exe >nul 2>nul || (echo Instale o Node.js para iniciar o servidor do AniT. & pause & exit /b 1)
set "library=%~1"
if not defined library set "library=%~dp0..\AniT"
if not exist "%library%\." (
    echo Pasta de episodios nao encontrada: "%library%"
    echo Copie a pasta AniT do ZIP para junto da pasta PC ou arraste sua pasta de episodios sobre este iniciador.
    pause
    exit /b 1
)
node.exe "%~dp0lan-server.mjs" "%library%" auto 8765 --discover
if errorlevel 1 pause
