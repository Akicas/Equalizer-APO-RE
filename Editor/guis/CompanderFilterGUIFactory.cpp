#include "CompanderFilterGUIFactory.h"
#include "CompanderFilterGUI.h"
QList<FilterTemplate> CompanderFilterGUIFactory::createFilterTemplates()
{
    return {FilterTemplate(tr("Dynamic Range Compander"), "Compander: TimeConstant=0.22 Granularity=2 TFResolution=0",
                           QStringList(tr("JamesDSP")))};
}
IFilterGUI *CompanderFilterGUIFactory::createFilterGUI(QString &command, QString &parameters)
{
    return command.compare("Compander", Qt::CaseInsensitive) == 0 ? new CompanderFilterGUI(parameters, path) : nullptr;
}
