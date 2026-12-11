// src/Theme.h
//----------------------------------
// RP Soundboard Source Code
// Copyright (c) 2015 Marius Graefe
// All rights reserved
// Contact: rp_soundboard@mgraefe.de
//----------------------------------

#pragma once

#include <QString>

class QWidget;

enum class ThemeMode
{
	System = 0, // Follow OS (Windows only; falls back to Light on other platforms)
	Light = 1,
	Dark = 2,
	Retro = 3, // Retrowave look (default)
};

const char* themeModeToString(ThemeMode mode);
ThemeMode themeModeFromString(const char* str); // unknown strings fall back to System

// Returns true if the given mode resolves to dark (queries the OS for System mode). Retro counts as dark.
bool themeIsDark(ThemeMode mode);
inline bool themeIsRetro(ThemeMode mode)
{
	return mode == ThemeMode::Retro;
}

// Theme that the theme button switches to next (Retro -> Dark -> Light -> Retro)
ThemeMode nextThemeMode(ThemeMode mode);
const char* themeModeDisplayName(ThemeMode mode);

// Returns the stylesheet to apply to the top-level window widget.
QString lightThemeStylesheet();
QString darkThemeStylesheet();
QString retroThemeStylesheet();
QString themeStylesheet(ThemeMode mode); // picks one of the above

// Returns the stylesheet for the sound button grid (gridWidget).
QString lightGridStylesheet();
QString darkGridStylesheet();
QString retroGridStylesheet();
QString gridStylesheet(ThemeMode mode);

// Applies the native title bar theme on Windows 10/11 (Retro also colors the caption on Windows 11).
// No-op on other platforms.
void applyWindowsTitleBarTheme(QWidget* widget, ThemeMode mode);
