@echo off
rem Standalone practice with separate preferences. Campaign saves stay untouched.
start "" "%~dp0Voidmarch.exe" -VMPlanetTour -VMReactionTour -NoSplash -UserDir="%~dp0ReactionPractice\SavedProfile"
