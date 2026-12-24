@echo off
rem Choose a planet at the globe to practice a crown hunt in a separate profile.
start "" "%~dp0Voidmarch.exe" -VMPlanetTour -VMCrownTour -NoSplash -UserDir="%~dp0CrownPractice\SavedProfile"
