#include "MainWindow.h"
#include "EditorSettings.h"
#include "guis/ConvolutionFilterGUIFactory.h"
#include <QAction>
#include "guis/CompanderFilterGUI.h"
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QApplication>
#include <QTemporaryDir>
#include <QTabWidget>
#include <QFile>
#include <QPointer>
#include <QCheckBox>
#include <QTimer>
#include <QMessageBox>
#include <QEventLoop>
#include <QProcess>
#include <sndfile.h>

int editorSelfTest()
{
	QTemporaryDir temp;
	if (!temp.isValid()) return 1;
	qApp->setProperty("testSettingsDir", temp.path());
	struct Playback : DeviceAPOInfo
	{
		bool isDefaultDevice() const override { return true; }
		bool isInput() const override { return false; }
		unsigned getSampleRate() const override { return 44100; }
		unsigned getChannelCount() const override { return 2; }
		unsigned long getChannelMask() const override { return 3; }
	};
	std::shared_ptr<AbstractAPOInfo> playback = std::make_shared<Playback>();
	qApp->setProperty("testPlayback", QVariant::fromValue(playback));
	QTemporaryDir old;
	if (!old.isValid()) return 9;
	QFile stale(old.filePath("config.txt"));
	if (!stale.open(QIODevice::WriteOnly)) return 10;
	stale.close();
	editorSettings(EDITOR_REGPATH).setValue("openFiles", QStringList{stale.fileName()});
	editorSettings(EDITOR_REGPATH).setValue("selectedChannelMask", 63);
	QDir dir(temp.path());
	auto read = [&](QString name) {
		QFile file(dir.filePath(name));
		return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
	};
	QByteArray chain = "\xEF\xBB\xBF" "Convolution: Mode=TrueStereo File=four.wav\n"
		"Compander: Granularity=2\nLiveprog: File=test.eel\nSoundstageWideness: Level=70";
	QFile legacy(dir.filePath("config.txt")), script(dir.filePath("test.eel"));
	if (!legacy.open(QIODevice::WriteOnly) || legacy.write(chain) != chain.size() ||
		!script.open(QIODevice::WriteOnly) || script.write("desc: test\n@sample\nspl0 *= 0.5;\n") < 0) return 2;
	legacy.close();
	script.close();
	SF_INFO info = {0, 48000, 4, SF_FORMAT_WAV | SF_FORMAT_FLOAT};
	auto ir = sf_wchar_open(dir.filePath("four.wav").toStdWString().c_str(), SFM_WRITE, &info);
	float samples[128] = {1, .1f, .1f, 1};
	if (!ir || sf_writef_float(ir, samples, 32) != 32 || sf_close(ir)) return 3;

	// Private temp folders normally deny Local Service. Only expose this synthetic IR.
	if (QProcess::execute(qEnvironmentVariable("SystemRoot") + "/System32/icacls.exe",
		{QDir::toNativeSeparators(dir.filePath("four.wav")), "/grant", "*S-1-5-19:R"}) != 0) return 16;

	{
		CompanderFilterGUI gui("", "");
		QList<QDoubleSpinBox*> gains;
		for (auto box : gui.findChildren<QDoubleSpinBox*>())
			if (box->minimum() == -1.2 && box->maximum() == 1.2 && box->singleStep() == 0.05)
			{
				gains.append(box);
				box->setValue(1.0);
			}
		auto reset = gui.findChild<QPushButton*>();
		if (!reset || gains.size() != 7) return 18;
		int updates = 0;
		QObject::connect(&gui, &IFilterGUI::updateModel, [&] { ++updates; });
		reset->click();
		if (updates != 1) return 19;
		for (auto box : gains)
			if (box->value() != 0) return 20;
	}
	QByteArray saved;
	for (int pass = 0; pass < 2; ++pass)
	{
		MainWindow window(dir);
		if ((!pass && read("playback_config.txt") != chain) || !dir.exists("capture_config.txt")) return 4;
		if (!pass && !window.isEmpty()) return 11;
		window.openProfiles();
		window.show();
		auto tabs = window.findChild<QTabWidget*>("tabWidget");
		auto save = window.findChild<QAction*>("actionSave");
		if (!tabs || tabs->count() != 2 || !save) return 5;
		auto capture = tabs->widget(1)->findChild<FilterTable*>();
		if (!capture || capture->getSelectedDevice() || capture->getSelectedChannelMask()) return 12;
		auto peak = window.findChild<QLabel*>("peakGainValueLabel");
		if (!peak) return 13;
		peak->setText("stale");
		FilterTable table(&window);
		ConvolutionFilterGUIFactory factory;
		factory.initialize(&table);
		factory.startOfFile(dir.filePath("playback_config.txt"));
		for (int mask : {3, 63})
		{
			table.updateDeviceAndChannelMask(playback, mask);
			QString command = "Convolution", parameters = "four.wav";
			std::unique_ptr<IFilterGUI> gui(factory.createFilterGUI(command, parameters));
			auto summary = gui->findChild<QLabel*>("processing");
			if (!summary || !summary->text().contains("44100") ||
				summary->text().contains("True Stereo") != (mask == 3)) return 14;
		}
		for (int index : {1, 0})
		{
			tabs->setCurrentIndex(index);
			qApp->processEvents();
			if (index && !peak->text().isEmpty()) return 15;
			if (tabs->currentIndex() != index) return 6;
			auto profile = tabs->widget(index)->findChild<FilterTable*>();
			if (!profile || profile->getSelectedChannelMask() != (index ? 0 : 63)) return 21;
			save->trigger();
		}
		auto result = read("playback_config.txt");
		if (!result.startsWith("Convolution:")) return 17;
		for (auto token : {"Convolution:", "TrueStereo", "four.wav", "Compander:", "Liveprog:", "test.eel", "SoundstageWideness:", "70"})
			if (!result.contains(token)) return 7;
		if ((!pass && result == chain) || (pass && result != saved) || read("config.txt") != chain || read("capture_config.txt").contains("four.wav")) return 8;
		saved = result;
		if (!pass) continue;

		auto write = [&](QString name, QByteArray data) {
			QFile file(dir.filePath(name));
			return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
		};
		auto instant = window.findChild<QCheckBox*>("instantMode");
		if (!instant || !write("closed.txt", "Liveprog: File=test.eel\n")) return 22;
		instant->setChecked(true);
		window.load(dir.filePath("closed.txt"));
		QPointer<QWidget> oldPage = tabs->currentWidget();
		auto live = tabs->widget(0)->findChild<FilterTable*>();
		int changes = 0;
		auto connection = QObject::connect(live, &FilterTable::linesChanged, [&] { ++changes; });
		tabs->tabCloseRequested(tabs->currentIndex());
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		if (oldPage || tabs->count() != 2) return 23;
		if (!write("closed.txt", "Preamp: -18 dB") ||
			!write("test.eel", "desc: changed\n@sample\nspl0 *= 0.25;\n")) return 24;
		QEventLoop loop;
		QTimer::singleShot(650, &loop, &QEventLoop::quit);
		loop.exec();
		QObject::disconnect(connection);
		if (!changes || read("closed.txt") != "Preamp: -18 dB") return 25;

		instant->setChecked(false);
		if (!write("dirty.txt", "Preamp: -1 dB")) return 26;
		window.load(dir.filePath("dirty.txt"));
		auto dirty = tabs->currentWidget()->findChild<FilterTable*>();
		auto path = dirty->getConfigPath();
		dirty->setLines(path, {"Preamp: -8 dB"});
		dirty->linesChanged();
		auto marked = [&] { return tabs->tabText(tabs->currentIndex()).endsWith('*'); };
		if (!marked()) return 27;
		QTimer::singleShot(0, [] {
			if (auto dialog = qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))
				dialog->button(QMessageBox::Cancel)->click();
		});
		tabs->tabCloseRequested(tabs->currentIndex());
		if (tabs->count() != 3 || !marked()) return 33;
		tabs->setTabText(2, "dirty.txt");
		dirty->linesChanged();
		if (!marked()) return 34;
		HANDLE lock = CreateFileW(path.toStdWString().c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
			OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (lock == INVALID_HANDLE_VALUE) return 28;
		save->trigger();
		CloseHandle(lock);
		if (!marked() || read("dirty.txt") != "Preamp: -1 dB") return 29;

		if (!write("capture_config.txt", "Preamp: -17 dB\n# external")) return 30;
		instant->setChecked(true);
		if (marked() || tabs->tabText(1).endsWith('*') || !read("dirty.txt").contains("-8") ||
			read("capture_config.txt") != "Preamp: -17 dB\n# external") return 31;
		capture->linesChanged();
		if (!tabs->tabText(1).endsWith('*') || read("capture_config.txt") != "Preamp: -17 dB\n# external")
			return 32;
	}
	return 0;
}
