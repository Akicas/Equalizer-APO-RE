#pragma once
#include <QApplication>
#include <QSettings>

inline QSettings editorSettings(const wchar_t* key)
{
	const QString dir = qApp->property("testSettingsDir").toString();
	if (!dir.isEmpty())
		return QSettings(dir + "/" + QString::fromWCharArray(key).section('\\', -1) + ".ini", QSettings::IniFormat);
	return QSettings(QString::fromWCharArray(key), QSettings::NativeFormat);
}
