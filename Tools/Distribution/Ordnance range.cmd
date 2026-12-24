@echo off
rem Compare all twelve found grenades and spells without loading your campaign.
start "" "%~dp0Voidmarch.exe" -VMPlanetTour -VMRange -VMCoreRange -NoSplash -UserDir="%~dp0OrdnancePractice\SavedProfile"
