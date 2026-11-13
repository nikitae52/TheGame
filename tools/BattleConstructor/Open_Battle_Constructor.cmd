@echo off
set "BATTLE_PROJECT=%~dp0..\..\TheGame.uproject"
start "" "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "%BATTLE_PROJECT%" /Game/BattleConstructor/Maps/L_BattleConstructorTest -NoLiveCoding "-ExecCmds=TGBattle.Builder"
