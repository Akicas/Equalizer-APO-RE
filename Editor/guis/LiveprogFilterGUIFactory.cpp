#include "LiveprogFilterGUIFactory.h"
#include "LiveprogFilterGUI.h"
QList<FilterTemplate> LiveprogFilterGUIFactory::createFilterTemplates()
{
    return {FilterTemplate(tr("Live Programmable DSP (EEL2)"), "Liveprog: File=\"\"", QStringList(tr("JamesDSP")))};
}
IFilterGUI *LiveprogFilterGUIFactory::createFilterGUI(QString &command, QString &parameters)
{
    return command.compare("Liveprog", Qt::CaseInsensitive) == 0 ? new LiveprogFilterGUI(parameters, path) : nullptr;
}
