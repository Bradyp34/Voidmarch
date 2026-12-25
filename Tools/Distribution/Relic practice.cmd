@echo off
rem Try all twelve relic awakenings in a disposable profile.
start "" "%~dp0Voidmarch.exe" -VMPlanetTour -VMAwakeTour -NoSplash -UserDir="%~dp0AwakePractice\SavedProfile"
