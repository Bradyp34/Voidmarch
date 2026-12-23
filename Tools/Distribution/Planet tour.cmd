@echo off
rem Standalone preview. No campaign save is loaded or written.
start "" "%~dp0Voidmarch.exe" -VMPlanetTour -NoSplash -UserDir="%~dp0PlanetTour\SavedProfile"
