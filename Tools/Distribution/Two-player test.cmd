@echo off
setlocal
rem Both windows use only the loopback adapter for multiplayer and their own saves.
set "PREVIEW=%LOCALAPPDATA%\VoidmarchTests\Lobbies"
set "COMMON=-windowed -ForceRes -ResX=896 -ResY=504 -NoSplash -NoSteam -NoMessaging -NoUdpMessaging -multihome=127.0.0.1 -VMLobbyLoopback -port=17996"
start "" "%~dp0Voidmarch.exe" %COMMON% -WinX=16 -WinY=50 -UserDir="%PREVIEW%\One" -saveddirsuffix=TestOne
start "" "%~dp0Voidmarch.exe" %COMMON% -WinX=932 -WinY=114 -UserDir="%PREVIEW%\Two" -saveddirsuffix=TestTwo
endlocal
