/*
    This file is part of EqualizerAPO, a system-wide equalizer.
    Copyright (C) 2016  Jonas Thedering

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License along
    with this program; if not, write to the Free Software Foundation, Inc.,
    51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
*/

#include <QSize>
#include <QString>

#pragma once

class QApplication;
class QWidget;

class GUIHelper
{
public:
	enum class ThemeMode
	{
		System,
		Light,
		Dark
	};

	static QSize scale(QSize size);
	static int scale(double pixel);
	static double scaleZoom(double zoom);
	static double invScale(int pixel);
	static double invScaleZoom(double zoom);
	static void setThemeMode(ThemeMode mode);
	static ThemeMode themeMode();
	static ThemeMode themeModeFromString(const QString& value);
	static QString themeModeToString(ThemeMode mode);
	static bool isDarkMode();
	static QString powerToolBarStyleSheet();
	static void applyTheme(QApplication& app, ThemeMode mode);
	static void applyWindowDarkTitleBar(QWidget* window);
};
