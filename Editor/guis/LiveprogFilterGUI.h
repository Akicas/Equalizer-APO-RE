#pragma once
#include "Editor/IFilterGUI.h"
#include <QtWidgets>
class LiveprogFilterGUI : public IFilterGUI
{
    Q_OBJECT
    QFileSystemWatcher watcher;
    QLineEdit *file;
    QString base, params;
    QLabel *status, *description;
    QFormLayout *form;
    void refresh();
    void collect();

  public:
    LiveprogFilterGUI(QString, QString);
    void store(QString &, QString &) override;
};
