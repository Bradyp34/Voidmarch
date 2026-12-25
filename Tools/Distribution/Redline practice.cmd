@echo off
rem Pick one of six Redline modules at Mission launch. Practice is isolated.
start "" "%~dp0Voidmarch.exe" -VMPlanetTour -VMRedlineTour -NoSplash -UserDir="%~dp0RedlinePractice\SavedProfile"
