@echo off
start "JRPG Prototype" "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0TheGame.uproject" /Game/Prototype/Maps/L_Exploration -game -windowed -ResX=1280 -ResY=720 -NoSplash -ShaderWorkingDir=Saved/Shaders -ExecCmds=DisableAllScreenMessages
