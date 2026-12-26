// src/Theme.cpp
//----------------------------------
// RP Soundboard Source Code
// Copyright (c) 2015 Marius Graefe
// All rights reserved
// Contact: rp_soundboard@mgraefe.de
//----------------------------------

#include "Theme.h"
#include "Lang.h"

#include <cstring>

#include <QWidget>


const char* themeModeToString(ThemeMode mode)
{
	switch (mode)
	{
	case ThemeMode::Light:  return "light";
	case ThemeMode::Dark:   return "dark";
	case ThemeMode::System: return "system";
	case ThemeMode::Retro:  return "retro";
	}
	return "system";
}


ThemeMode themeModeFromString(const char* str)
{
	if (strcmp(str, "light") == 0)  return ThemeMode::Light;
	if (strcmp(str, "dark") == 0)   return ThemeMode::Dark;
	if (strcmp(str, "system") == 0) return ThemeMode::System;
	if (strcmp(str, "retro") == 0)  return ThemeMode::Retro;
	return ThemeMode::System;
}


ThemeMode nextThemeMode(ThemeMode mode)
{
	switch (mode)
	{
	case ThemeMode::Retro: return ThemeMode::Dark;
	case ThemeMode::Dark:  return ThemeMode::Light;
	default:               return ThemeMode::Retro;
	}
}


const char* themeModeDisplayName(ThemeMode mode)
{
	switch (mode)
	{
	case ThemeMode::Retro:  return N_("Retro");
	case ThemeMode::Dark:   return N_("Dark");
	case ThemeMode::Light:  return N_("Light");
	case ThemeMode::System: return N_("System");
	}
	return N_("System");
}

#ifdef _WIN32
#include <windows.h>
#include <dwmapi.h>

static bool windowsIsDarkMode()
{
	HKEY key;
	if (RegOpenKeyExW(
			HKEY_CURRENT_USER,
			L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
			0, KEY_READ, &key) != ERROR_SUCCESS)
		return false;

	DWORD value = 1; // default: light
	DWORD size = sizeof(value);
	RegQueryValueExW(key, L"AppsUseLightTheme", nullptr, nullptr, reinterpret_cast<LPBYTE>(&value), &size);
	RegCloseKey(key);

	return value == 0; // 0 = dark mode
}
#endif


bool themeIsDark(ThemeMode mode)
{
	if (mode == ThemeMode::Dark || mode == ThemeMode::Retro)
		return true;
	if (mode == ThemeMode::Light)
		return false;

	// ThemeMode::System
#ifdef _WIN32
	return windowsIsDarkMode();
#else
	return false;
#endif
}


QString lightThemeStylesheet()
{
	return QString(); // Qt default light theme
}


QString darkThemeStylesheet()
{
	return
		"QWidget {"
		"  background-color: #1b1b1b;"
		"  color: #bbbbbb;"
		"}"
		"QPushButton {"
		"  background-color: #343638;"
		"  border: 1px solid #555555;"
		"  color: #bbbbbb;"
		"  padding: 4px;"
		"}"
		"QPushButton:hover {"
		"  background-color: #5c7a9e;"
		"  border-color: #7aaddc;"
		"}"
		"QPushButton:pressed {"
		"  background-color: #4a6fa5;"
		"  border-color: #6699cc;"
		"}"
		"QPushButton:disabled {"
		"  background-color: #3a3d3e;"
		"  border-color: #444444;"
		"  color: #666666;"
		"}"
		"QPushButton:flat {"
		"  background-color: transparent;"
		"  border: none;"
		"}"
		"QPushButton:flat:hover {"
		"  background-color: #444444;"
		"  border: none;"
		"}"
		"QCheckBox {"
		"  color: #bbbbbb;"
		"}"
		"QCheckBox::indicator, QGroupBox::indicator {"
		"  background-color: #2b2b2b;"
		"  border: 1px solid #666666;"
		"  width: 12px;"
		"  height: 12px;"
		"}"
		"QCheckBox::indicator:hover, QGroupBox::indicator:hover {"
		"  background-color: #3a3a3a;"
		"  border-color: #888888;"
		"}"
		"QCheckBox::indicator:checked, QGroupBox::indicator:checked {"
		"  image: url(:/icon/img/checkmark.png);"
		"}"
		"QCheckBox::indicator:disabled, QGroupBox::indicator:disabled {"
		"  background-color: #262626;"
		"  border-color: #3d3d3d;"
		"}"
		"QGroupBox {"
		"  color: #bbbbbb;"
		"}"
		"QGroupBox:disabled {"
		"  color: #666666;"
		"}"
		"QLabel {"
		"  color: #bbbbbb;"
		"}"
		"QLabel:disabled {"
		"  color: #666666;"
		"}"
		"QSpinBox {"
		"  background-color: #3c3f41;"
		"  border: 1px solid #555555;"
		"  color: #bbbbbb;"
		"}"
		"QSpinBox:disabled {"
		"  background-color: #2b2b2b;"
		"  border-color: #3d3d3d;"
		"  color: #666666;"
		"}"
		"QSlider::groove:horizontal {"
		"  background: #555555;"
		"  height: 4px;"
		"  border-radius: 2px;"
		"}"
		"QSlider::handle:horizontal {"
		"  background: #7aaddc;"
		"  width: 12px;"
		"  height: 12px;"
		"  margin: -4px 0;"
		"  border-radius: 6px;"
		"}"
		"QLineEdit {"
		"  background-color: #3c3f41;"
		"  border: 1px solid #555555;"
		"  color: #bbbbbb;"
		"}"
		"QLineEdit:disabled {"
		"  background-color: #2b2b2b;"
		"  border-color: #3d3d3d;"
		"  color: #666666;"
		"}"
		"QComboBox {"
		"  background-color: #3c3f41;"
		"  border: 1px solid #555555;"
		"  color: #bbbbbb;"
		"  padding: 2px 4px;"
		"}"
		"QComboBox:hover {"
		"  border-color: #7aaddc;"
		"}"
		"QComboBox:disabled {"
		"  background-color: #2b2b2b;"
		"  border-color: #3d3d3d;"
		"  color: #666666;"
		"}"
		"QComboBox::drop-down {"
		"  border: none;"
		"  background-color: transparent;"
		"  width: 16px;"
		"}"
		"QComboBox::down-arrow {"
		"  image: url(:/icon/img/dropdown_arrow.png);"
		"  width: 16px;"
		"  height: 16px;"
		"}"
		"QComboBox QAbstractItemView {"
		"  background-color: #3c3f41;"
		"  border: 1px solid #555555;"
		"  color: #bbbbbb;"
		"  selection-background-color: #4a6fa5;"
		"  selection-color: #ffffff;"
		"  outline: none;"
		"}"
		"QFrame#frame, QFrame#frame_2 {"
		"  color: #555555;"
		"}"
		"QToolButton {"
		"  background-color: transparent;"
		"  border: none;"
		"  color: #bbbbbb;"
		"}"
		"QScrollArea {"
		"  border: none;"
		"  background: transparent;"
		"}";
}


QString lightGridStylesheet()
{
	return
		"QPushButton {"
		"  padding: 4px;"
		"  border: 1px solid rgb(173, 173, 173);"
		"  color: black;"
		"  background-color: rgb(225, 225, 225);"
		"}"
		"QPushButton:disabled {"
		"  background-color: rgb(204, 204, 204);"
		"  border-color: rgb(191, 191, 191);"
		"  color: rgb(120, 120, 120);"
		"}"
		"QPushButton:hover {"
		"  background-color: rgb(228, 239, 249);"
		"  border-color: rgb(11, 123, 212);"
		"}"
		"QPushButton:pressed {"
		"  background-color: rgb(204, 228, 247);"
		"  border-color: rgb(0, 85, 155);"
		"}";
}


void applyWindowsTitleBarTheme(QWidget* widget, ThemeMode mode)
{
#ifdef _WIN32
	if (!widget)
		return;

	HWND hwnd = reinterpret_cast<HWND>(widget->winId());
	BOOL value = themeIsDark(mode) ? TRUE : FALSE;

	// DWMWA_USE_IMMERSIVE_DARK_MODE is 20 on Windows 10 20H1+ and Windows 11,
	// but was 19 on earlier Windows 10 insider builds. Try the modern value first.
	constexpr DWORD kImmersiveDarkMode = 20;
	constexpr DWORD kImmersiveDarkModeOld = 19;
	if (DwmSetWindowAttribute(hwnd, kImmersiveDarkMode, &value, sizeof(value)) != S_OK)
		DwmSetWindowAttribute(hwnd, kImmersiveDarkModeOld, &value, sizeof(value));

	// Windows 11: caption / border colors (silently ignored on Windows 10)
	constexpr DWORD kBorderColor = 34;
	constexpr DWORD kCaptionColor = 35;
	constexpr DWORD kTextColor = 36;
	constexpr COLORREF kDefault = 0xFFFFFFFF;
	bool retro = themeIsRetro(mode);
	COLORREF caption = retro ? RGB(12, 14, 22) : kDefault;
	COLORREF border = retro ? RGB(155, 44, 255) : kDefault;
	COLORREF text = retro ? RGB(231, 233, 238) : kDefault;
	DwmSetWindowAttribute(hwnd, kCaptionColor, &caption, sizeof(caption));
	DwmSetWindowAttribute(hwnd, kBorderColor, &border, sizeof(border));
	DwmSetWindowAttribute(hwnd, kTextColor, &text, sizeof(text));
#else
	(void)widget;
	(void)mode;
#endif
}


/* ------------------------------------------------------------------------------------------------------------ */
/* Retro theme - colors follow the Retro Roleplay look: deep navy, purple -> pink -> orange sunset gradient       */
/* ------------------------------------------------------------------------------------------------------------ */

#define RETRO_GRADIENT_H \
	"qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #7C1FD6, stop:0.5 #D9468F, stop:1 #E0601A)"
#define RETRO_GRADIENT_H_HOVER \
	"qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #9B2CFF, stop:0.5 #EC4899, stop:1 #FF8A2B)"
#define RETRO_GRADIENT_SOFT \
	"qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 rgba(155,44,255,90), stop:1 rgba(224,96,26,60))"

QString retroThemeStylesheet()
{
	return QString(
		"QWidget {"
		"  background-color: #0C0E16;"
		"  color: #E7E9EE;"
		"  selection-background-color: #9B2CFF;"
		"  selection-color: #FFFFFF;"
		"}"
		"QLabel, QCheckBox, QRadioButton { background: transparent; }"
		"QLabel:disabled, QCheckBox:disabled { color: #5A5F6E; }"
		"QToolTip {"
		"  background-color: #161A28; color: #E7E9EE;"
		"  border: 1px solid #9B2CFF; padding: 4px 6px;"
		"}"
		"QPushButton {"
		"  background-color: #161A28;"
		"  border: 1px solid #262B3D;"
		"  border-radius: 8px;"
		"  color: #E7E9EE;"
		"  padding: 5px 12px;"
		"}"
		"QPushButton:hover { background-color: #1D2134; border-color: #D9468F; }"
		"QPushButton:pressed { background-color: " RETRO_GRADIENT_H "; border-color: #EC4899; color: #FFFFFF; }"
		"QPushButton:disabled { background-color: #11141E; border-color: #1C2030; color: #4E5363; }"
		"QPushButton:flat { background-color: transparent; border: none; }"
		"QPushButton:flat:hover { background-color: #1D2134; }"
		"QPushButton::menu-indicator { subcontrol-position: right center; subcontrol-origin: padding; right: 6px; }"
		"QPushButton#accentButton {"
		"  background-color: " RETRO_GRADIENT_H ";"
		"  border: none;"
		"  border-radius: 14px;"
		"  color: #FFFFFF;"
		"  font-weight: bold;"
		"  padding: 5px 16px;"
		"}"
		"QPushButton#accentButton:hover { background-color: " RETRO_GRADIENT_H_HOVER "; }"
		"QPushButton#accentButton:pressed { background-color: #7C1FD6; }"
		"QPushButton#accentButton:disabled { background-color: #2A2340; color: #8A80A8; }"
		"QLineEdit, QSpinBox, QComboBox {"
		"  background-color: #10131D;"
		"  border: 1px solid #262B3D;"
		"  border-radius: 8px;"
		"  padding: 4px 8px;"
		"  color: #E7E9EE;"
		"}"
		"QLineEdit:hover, QSpinBox:hover, QComboBox:hover { border-color: #3A3F58; }"
		"QLineEdit:focus, QSpinBox:focus, QComboBox:focus { border-color: #9B2CFF; }"
		"QLineEdit:disabled, QSpinBox:disabled, QComboBox:disabled { color: #4E5363; border-color: #1C2030; }"
		"QLineEdit#searchEdit { border-radius: 16px; padding: 6px 14px; font-size: 13px; }"
		"QSpinBox::up-button, QSpinBox::down-button { background: transparent; border: none; width: 14px; }"
		"QComboBox::drop-down { border: none; background: transparent; width: 18px; }"
		"QComboBox::down-arrow { image: url(:/icon/img/dropdown_arrow.png); width: 14px; height: 14px; }"
		"QComboBox QAbstractItemView {"
		"  background-color: #141826; border: 1px solid #2A2F44; color: #E7E9EE;"
		"  selection-background-color: #9B2CFF; outline: none;"
		"}"
		"QCheckBox::indicator, QGroupBox::indicator, QRadioButton::indicator {"
		"  width: 14px; height: 14px;"
		"  background-color: #10131D;"
		"  border: 1px solid #3A3F58;"
		"  border-radius: 4px;"
		"}"
		"QRadioButton::indicator { border-radius: 8px; }"
		"QCheckBox::indicator:hover, QRadioButton::indicator:hover { border-color: #D9468F; }"
		"QCheckBox::indicator:checked, QGroupBox::indicator:checked {"
		"  background-color: " RETRO_GRADIENT_H ";"
		"  border-color: #D9468F;"
		"  image: url(:/icon/img/checkmark.png);"
		"}"
		"QRadioButton::indicator:checked {"
		"  background-color: qradialgradient(cx:0.5, cy:0.5, radius:0.5, fx:0.5, fy:0.5,"
		"    stop:0 #FFFFFF, stop:0.35 #FFFFFF, stop:0.45 #D9468F, stop:1 #9B2CFF);"
		"  border-color: #D9468F;"
		"}"
		"QSlider::groove:horizontal { background: #262B3D; height: 4px; border-radius: 2px; }"
		"QSlider::sub-page:horizontal { background: " RETRO_GRADIENT_H "; height: 4px; border-radius: 2px; }"
		"QSlider::handle:horizontal {"
		"  background: #FFFFFF; border: 3px solid #D9468F;"
		"  width: 8px; height: 8px; margin: -5px 0; border-radius: 7px;"
		"}"
		"QSlider::handle:horizontal:hover { border-color: #FF8A2B; }"
		"QProgressBar { background-color: #10131D; border: 1px solid #262B3D; border-radius: 5px; }"
		"QProgressBar::chunk { background-color: " RETRO_GRADIENT_H "; border-radius: 4px; }"
		"QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }"
		"QScrollBar::handle:vertical { background: #2A2F44; border-radius: 3px; min-height: 28px; }"
		"QScrollBar::handle:vertical:hover { background: #9B2CFF; }"
		"QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }"
		"QScrollBar::handle:horizontal { background: #2A2F44; border-radius: 3px; min-width: 28px; }"
		"QScrollBar::handle:horizontal:hover { background: #9B2CFF; }"
		"QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }"
		"QScrollBar::add-page, QScrollBar::sub-page { background: none; }"
		"QMenu { background-color: #141826; border: 1px solid #2A2F44; padding: 5px; color: #E7E9EE; }"
		"QMenu::item { padding: 6px 24px 6px 14px; border-radius: 6px; background: transparent; }"
		"QMenu::item:selected { background-color: " RETRO_GRADIENT_SOFT "; color: #FFFFFF; }"
		"QMenu::item:disabled { color: #5A5F6E; }"
		"QMenu::separator { height: 1px; background: #262B3D; margin: 5px 8px; }"
		"QTabWidget::pane { border: 1px solid #1F2335; border-radius: 10px; top: -1px; background: #10131D; }"
		"QTabBar { background: transparent; }"
		"QTabBar::tab {"
		"  background: transparent; color: #9EA3AE;"
		"  padding: 8px 18px; border: none; border-bottom: 2px solid transparent;"
		"}"
		"QTabBar::tab:hover { color: #E7E9EE; }"
		"QTabBar::tab:selected { color: #FFFFFF; border-bottom: 2px solid #EC4899; }"
		"QListWidget, QListView { background-color: #10131D; border: none; border-radius: 10px; outline: none; }"
		"QFrame#frame, QFrame#frame_2 { color: #1F2335; }"
		"QToolButton { background-color: transparent; border: none; color: #C9BFFF; font-weight: bold; }"
		"QToolButton:hover { color: #FFFFFF; }"
		"QScrollArea { border: none; background: transparent; }"
		"QGroupBox { color: #C9BFFF; }"
	);
}


QString retroGridStylesheet()
{
	// SoundButtons paint themselves in retro mode, this only covers the grid background
	return "QWidget#gridWidget { background: transparent; }";
}


QString themeStylesheet(ThemeMode mode)
{
	if (themeIsRetro(mode))
		return retroThemeStylesheet();
	return themeIsDark(mode) ? darkThemeStylesheet() : lightThemeStylesheet();
}


QString gridStylesheet(ThemeMode mode)
{
	if (themeIsRetro(mode))
		return retroGridStylesheet();
	return themeIsDark(mode) ? darkGridStylesheet() : lightGridStylesheet();
}


QString darkGridStylesheet()
{
	return
		"QPushButton {"
		"  padding: 4px;"
		"  border: 1px solid rgb(85, 85, 85);"
		"  color: rgb(187, 187, 187);"
		"  background-color: rgb(60, 63, 65);"
		"}"
		"QPushButton:disabled {"
		"  background-color: rgb(50, 52, 54);"
		"  border-color: rgb(65, 65, 65);"
		"  color: rgb(100, 100, 100);"
		"}"
		"QPushButton:hover {"
		"  background-color: rgb(70, 100, 140);"
		"  border-color: rgb(100, 155, 220);"
		"}"
		"QPushButton:pressed {"
		"  background-color: rgb(50, 80, 120);"
		"  border-color: rgb(80, 130, 200);"
		"}";
}
