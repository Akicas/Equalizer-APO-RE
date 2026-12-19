#pragma once
#include "Editor/IFilterGUIFactory.h"
class SoundstageWidenessFilterGUIFactory : public IFilterGUIFactory
{
    Q_OBJECT
    QString path;

  public:
    void startOfFile(const QString &file) override
    {
        path = file;
    }
    QList<FilterTemplate> createFilterTemplates() override;
    IFilterGUI *createFilterGUI(QString &, QString &) override;
};
