#include "SoundstageWidenessFilterGUIFactory.h"
#include "SoundstageWidenessFilterGUI.h"
QList<FilterTemplate> SoundstageWidenessFilterGUIFactory::createFilterTemplates()
{
    return {FilterTemplate(tr("Soundstage Wideness"), "SoundstageWideness: Level=50", QStringList(tr("JamesDSP")))};
}
IFilterGUI *SoundstageWidenessFilterGUIFactory::createFilterGUI(QString &command, QString &parameters)
{
    return command.compare("SoundstageWideness", Qt::CaseInsensitive) == 0
               ? new SoundstageWidenessFilterGUI(parameters, path)
               : nullptr;
}
