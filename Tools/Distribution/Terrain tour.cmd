@echo off
rem Use a separate profile so a tour cannot replace the main expedition.
start "" "%~dp0Voidmarch.exe" -VMSeed=483404 -NoSplash -UserDir="%~dp0TerrainTour\SavedProfile"
