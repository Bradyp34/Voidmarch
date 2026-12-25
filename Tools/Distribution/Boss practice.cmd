@echo off
rem Single-opponent practice in a disposable profile.
start "" "%~dp0Voidmarch.exe" -VMPlanetTour -VMBossTour -NoSplash -UserDir="%~dp0BossPractice\SavedProfile"
