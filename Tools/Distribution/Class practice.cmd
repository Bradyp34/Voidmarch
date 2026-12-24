@echo off
rem Choose an operator at the roster, then a class path at Mission launch.
start "" "%~dp0Voidmarch.exe" -VMPlanetTour -VMFollowTour -NoSplash -UserDir="%~dp0ClassPractice\SavedProfile"
