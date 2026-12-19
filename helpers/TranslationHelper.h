#pragma once

#include <QLocale>
#include <QTranslator>

inline bool loadTranslation(QTranslator& translator, const QLocale& locale,
                            const QString& baseName, const QString& resourceDir)
{
    if (locale.language() == QLocale::Chinese
        && translator.load(resourceDir + "/" + baseName + "_zh_CN.qm"))
        return true;
    return translator.load(locale, baseName, "_", resourceDir);
}
