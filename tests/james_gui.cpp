#include "guis/LiveprogFilterGUI.h"
#include "guis/SoundstageWidenessFilterGUI.h"
#include "guis/CompanderFilterGUI.h"
#include "helpers/TranslationHelper.h"
#include "guis/ConvolutionFilterGUI.h"
#include "guis/CompanderFilterGUIFactory.h"
#include "guis/LiveprogFilterGUIFactory.h"
#include "guis/SoundstageWidenessFilterGUIFactory.h"
#include <QtWidgets>
#include <memory>
static bool checkChinese(const QLocale &locale, const QTemporaryDir &scripts)
{
    QLocale::setDefault(locale);
    QTranslator qt, editor, selector;
    const QString dir = ":/translations";
    if (!loadTranslation(qt, locale, "qtbase", dir) || qt.isEmpty()
        || !loadTranslation(editor, locale, "Editor", dir) || editor.isEmpty()
        || !loadTranslation(selector, locale, "DeviceSelector", dir) || selector.isEmpty())
        return false;
    const char *repairMessage =
        "A registry value that is required for the operation of Equalizer APO was not set correctly. "
        "This might have been caused by a driver installation or uninstallation. The value has been corrected. "
        "A reboot may be required so that the changes can take effect.";
    if (selector.filePath() != dir + "/DeviceSelector_zh_CN.qm"
        || selector.translate("DeviceSelector", "Equalizer APO RE %0 Device Selector") != "Equalizer APO RE %0 设备选择器"
        || selector.translate("DeviceSelector", "Info") != "信息"
        || selector.translate("DeviceSelector", repairMessage)
            != "未正确设置 Equalizer APO 操作所需的注册表值。这可能是由驱动程序安装或卸载引起的。"
               "该值已更正。可能需要重新启动才能使更改生效。")
        return false;
    qApp->installTranslator(&qt);
    qApp->installTranslator(&editor);
    auto mainText = [](const char *source) { return QCoreApplication::translate("MainWindow", source); };
    if (mainText("Playback Config") != "播放配置" || mainText("Capture Config") != "捕获配置"
        || mainText("[Playback] ") != "[播放] " || mainText("[Capture] ") != "[捕获] "
        || mainText("%0 ms (%1 s.)") != "%0 毫秒（%1 采样）"
        || mainText("File changed") != "文件已更改")
        return false;

    auto hasLabel = [](QWidget &widget, const QString &text) {
        for (auto label : widget.findChildren<QLabel *>())
            if (label->text() == text)
                return true;
        return false;
    };
    LiveprogFilterGUI empty("", "");
    if (!hasLabel(empty, "未选择脚本")) return false;
    ConvolutionFilterGUI convolution(QDir::currentPath(), 48000, 2, "");
    auto mode = convolution.findChild<QComboBox *>("mode");
    CompanderFilterGUI comp("", "");
    QStringList labels;
    for (auto combo : comp.findChildren<QComboBox *>())
        for (int i = 0; i < combo->count(); ++i) labels << combo->itemText(i);
    if (!labels.contains("4 — 极细") || !labels.contains("3 — 时域伽马通滤波器")) return false;
    LiveprogFilterGUI live("File=\"gain_balance.eel\"", scripts.filePath("playback_config.txt"));
    SoundstageWidenessFilterGUI width("", "");
    return mode && mode->itemText(0) == "自动（四声道 → 真立体声）"
        && hasLabel(convolution, "四声道顺序") && hasLabel(comp, "时频分辨率")
        && hasLabel(live, "实时可编程 DSP") && hasLabel(live, "编译成功")
        && hasLabel(comp, "压扩系数 (-1.2~1.2)")
        && hasLabel(width, "30 较窄") && hasLabel(width, "50 原声不变") && hasLabel(width, "75 最宽")
        && hasLabel(width, "声场宽度  |  仅适用于立体声播放");
}

int main(int argc, char **argv)
{
    QLocale::setDefault(QLocale::c());
    QApplication app(argc, argv);
    LiveprogFilterGUI empty("", "");
    bool neutral = false;
    for (auto label : empty.findChildren<QLabel *>())
        neutral |= label->text() == "No script selected" && label->styleSheet().isEmpty();
    if (!neutral) return 20;
    LiveprogFilterGUI missing("File=does-not-exist.eel", "");
    bool red = false;
    for (auto label : missing.findChildren<QLabel *>())
        red |= label->text() == "Script file not found" && label->styleSheet().contains("#d64545");
    if (!red) return 21;
    QTemporaryDir scripts;
    const QByteArray valid = "gain_db:0<-60,12,0.1>Gain\nbalance:0<-1,1,0.01>Balance\n"
                             "@init\namp=10^(gain_db/20);\n@sample\nspl0*=amp*(1-balance);spl1*=amp;\n";
    auto create = [&](QString name, QByteArray code, QString acl) {
        QFile file(scripts.filePath(name));
        if (!file.open(QIODevice::WriteOnly) || file.write(code) != code.size()) return false;
        file.close();
        return QProcess::execute("icacls.exe", {QDir::toNativeSeparators(file.fileName()), acl, "*S-1-5-19:R"}) == 0;
    };
    if (!scripts.isValid() || !create("gain_balance.eel", valid, "/grant")
        || !create("denied.eel", valid, "/deny")
        || !create("broken.eel", "@init\n0;\n@sample\nspl0=;\n", "/grant")) return 22;
    auto warning = [&](QString name, QString text) {
        LiveprogFilterGUI gui("File=" + name, scripts.filePath("playback_config.txt"));
        for (auto label : gui.findChildren<QLabel *>())
            if (label->text() == text && label->styleSheet().contains("#d64545")) return true;
        return false;
    };
    if (!warning("denied.eel", "Audio service cannot read this script. Copy it to the config folder.")) return 23;
    if (!warning("broken.eel", "Syntax error at @sample section")) return 24;
    CompanderFilterGUIFactory comp;
    LiveprogFilterGUIFactory live;
    SoundstageWidenessFilterGUIFactory width;
    IFilterGUIFactory *factories[] = {&comp, &live, &width};
    for (auto factory : factories)
    {
        auto item = factory->createFilterTemplates().first();
        if (item.getPath() != QStringList{"JamesDSP"})
            return 1;
        factory->startOfFile(scripts.filePath("playback_config.txt"));
        QString command = item.getLine().section(':', 0, 0), params = item.getLine().section(':', 1);
        if (factory == &live)
            params = "File=\"gain_balance.eel\" Params=\"balance=0.2\"";
        std::unique_ptr<IFilterGUI> gui(factory->createFilterGUI(command, params));
        if (!gui)
            return 2;
        if (factory == &live)
        {
            auto gain = gui->findChild<QDoubleSpinBox *>("gain_db");
            auto balance = gui->findChild<QDoubleSpinBox *>("balance");
            if (!gain || !balance || gain->decimals() != 1 || balance->decimals() != 2 || balance->value() != .2)
                return 3;
            bool ok = false;
            for (auto label : gui->findChildren<QLabel *>())
                ok |= label->text() == "Compiled OK";
            if (!ok)
                return 4;
            gain->setValue(-6);
        }
        else if (factory == &width)
        {
            auto slider = gui->findChild<QSlider *>();
            if (!slider || slider->minimum() != 30 || slider->maximum() != 75)
                return 7;
            slider->setValue(75);
        }
        else if (gui->findChildren<QDoubleSpinBox *>().size() != 15)
            return 5;
        gui->store(command, params);
        if (factory == &live && !params.contains("gain_db=-6"))
            return 6;
        if (factory == &width && params != "Level=75")
            return 7;
        QString saved = params;
        gui.reset(factory->createFilterGUI(command, params));
        gui->store(command, params);
        if (saved != params)
            return 8;
    }
    for (const auto &locale : {QLocale(QLocale::Chinese, QLocale::SimplifiedChineseScript, QLocale::China),
                               QLocale(QLocale::Chinese, QLocale::China), QLocale("zh"), QLocale("zh_CN")})
        if (!checkChinese(locale, scripts))
        {
            qCritical() << "Chinese localization failed for" << locale;
            return 9;
        }
}
