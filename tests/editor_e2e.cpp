#include "MainWindow.h"
#include "EditorSettings.h"
#include "guis/ConvolutionFilterGUIFactory.h"
#include <QAction>
#include "guis/CompanderFilterGUI.h"
#include "guis/CopyFilterGUI.h"
#include "guis/CopyFilterGUIChannelItem.h"
#include "guis/CopyFilterGUIConnectionItem.h"
#include "guis/CopyFilterGUIRow.h"
#include "guis/CopyFilterGUIScene.h"
#include "guis/DelayFilterGUI.h"
#include "guis/GraphicEQFilterGUI.h"
#include "guis/GraphicEQFilterGUIView.h"
#include "guis/GraphicEQFilterGUIScene.h"
#include "widgets/ExponentialSpinBox.h"
#include "filters/CopyFilter.h"
#include "filters/GraphicEQFilter.h"
#include "helpers/GUIHelper.h"
#include "helpers/TranslationHelper.h"
#include <QClipboard>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QTableWidget>
#include <QTranslator>
#include <QImage>
#include <algorithm>
#include <vector>
#include <QApplication>
#include <QDial>
#include <QMenu>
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

	const QString snapshotDir = qEnvironmentVariable("EAPO_SNAPSHOT_DIR");
	if (!snapshotDir.isEmpty())
		QDir().mkpath(snapshotDir);

	auto writeFile = [&](const QString& name, const QByteArray& data) {
		QFile file(dir.filePath(name));
		return file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(data) == data.size();
	};
	auto sampleP75Luminance = [](const QImage& img, const QRect& rawRect) -> double {
		const QRect rect = rawRect.intersected(img.rect());
		if (rect.isEmpty())
			return -1.0;
		std::vector<double> lum;
		lum.reserve(rect.width() * rect.height());
		for (int y = rect.top(); y <= rect.bottom(); ++y)
		{
			for (int x = rect.left(); x <= rect.right(); ++x)
			{
				const QColor c = img.pixelColor(x, y);
				lum.push_back(0.2126 * c.red() + 0.7152 * c.green() + 0.0722 * c.blue());
			}
		}
		std::sort(lum.begin(), lum.end());
		return lum[lum.size() * 3 / 4];
	};
	auto findActiveGraphicEQ = [](QMainWindow& win) -> GraphicEQFilterGUI* {
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		qApp->processEvents();
		auto* tabs = win.findChild<QTabWidget*>("tabWidget");
		QWidget* page = tabs ? tabs->currentWidget() : &win;
		if (!page)
			return nullptr;
		for (auto* gui : page->findChildren<GraphicEQFilterGUI*>())
			if (gui->isVisible())
				return gui;
		return nullptr;
	};
	auto editCellAndGrab = [](QTableWidget* table, int row, int col, QLineEdit** outEditor, bool deselect) -> QImage {
		table->setFocus();
		table->scrollToItem(table->item(row, col));
		table->setCurrentCell(row, col);
		table->editItem(table->item(row, col));
		qApp->processEvents();
		QLineEdit* found = table->viewport()->findChild<QLineEdit*>();
		if (found && deselect)
		{
			found->deselect();
			found->setCursorPosition(found->text().size());
		}
		// Paint twice so QWindows11Style::drawControl(CE_ItemViewItem) runs with the editor visible.
		(void)table->grab();
		qApp->processEvents();
		QImage img = table->grab().toImage();
		if (outEditor)
			*outEditor = table->viewport()->findChild<QLineEdit*>();
		return img;
	};

	// Light mode (authentic original Equalizer APO Light) GraphicEQ inline editor regression check & demo snapshot.
	{
		const bool zhSnapshot = !snapshotDir.isEmpty();
		QTranslator lightQtTr, lightEditorTr;
		if (zhSnapshot)
		{
			const QLocale zh(QLocale::Chinese, QLocale::SimplifiedChineseScript, QLocale::China);
			QLocale::setDefault(zh);
			if (loadTranslation(lightQtTr, zh, "qtbase", ":/translations"))
				qApp->installTranslator(&lightQtTr);
			if (loadTranslation(lightEditorTr, zh, "Editor", ":/translations"))
				qApp->installTranslator(&lightEditorTr);
		}

		GUIHelper::applyTheme(*qApp, GUIHelper::ThemeMode::Light);
		if (GUIHelper::isDarkMode())
			return 40;
		if (qApp->palette().color(QPalette::Window).lightness() <= 220
			|| qApp->palette().color(QPalette::Base).lightness() <= 240
			|| qApp->palette().color(QPalette::Text).lightness() >= 60)
			return 77;
		editorSettings(EDITOR_REGPATH).remove("openFiles");
		editorSettings(EDITOR_REGPATH).remove("openRoles");

		QString lightScriptName = "test.eel";
		if (zhSnapshot)
		{
			lightScriptName = "demo.eel";
			const QByteArray demoScript =
				"desc: Soft Clipper (Demo)\n"
				"drive:1.25<1.0,3.0,0.05>Drive\n"
				"@init\n"
				"g = drive;\n"
				"@sample\n"
				"spl0 = spl0 * g;\n"
				"spl1 = spl1 * g;\n";
			if (!writeFile(lightScriptName, demoScript))
				return 78;
			QProcess::execute(qEnvironmentVariable("SystemRoot") + "/System32/icacls.exe",
				{QDir::toNativeSeparators(dir.filePath(lightScriptName)), "/grant", "*S-1-5-19:R"});
		}

		const QByteArray lightConfig = zhSnapshot
			? QByteArray(
				"Preamp: -4 dB\n"
				"# Preamp: -2 dB\n"
				"GraphicEQ: 25 2.5; 63 3.5; 160 1; 400 -1.5; 1000 0; 2500 2; 6300 -1; 11000 0; 11806 -8; 16000 -2\n"
				"Compander: TimeConstant=0.22 Granularity=2 TFResolution=0 Points=\"95:-0.2; 200:0; 400:0.15; 800:0; 1600:-0.1; 3400:0; 7500:0.2\"\n"
				"SoundstageWideness: Level=65\n"
				"Liveprog: File=" + lightScriptName.toUtf8() + "\n")
			: QByteArray("GraphicEQ: 25 0; 11000 0; 11806 -8; 16000 -2\n");
		if (!writeFile("playback_config.txt", lightConfig))
			return 41;
		MainWindow lightWindow(dir);
		lightWindow.openProfiles();
		lightWindow.resize(zhSnapshot ? 1280 : 1200, zhSnapshot ? 960 : 820);
		lightWindow.show();
		qApp->processEvents();
		if (zhSnapshot)
		{
			QEventLoop waitLoop;
			QTimer::singleShot(350, &waitLoop, &QEventLoop::quit);
			waitLoop.exec();
			qApp->processEvents();
		}
		auto* graphicGui = findActiveGraphicEQ(lightWindow);
		auto* table = graphicGui ? graphicGui->findChild<QTableWidget*>("tableWidget") : nullptr;
		auto* lightView = graphicGui ? graphicGui->findChild<GraphicEQFilterGUIView*>() : nullptr;
		if (!graphicGui || !table || !lightView)
			return 42;
		// Verify preset initial scroll (~20 Hz, ~22 dB) survived show/resize without clamping to 0.
		if (lightView->verticalScrollBar()->value() <= 0 || lightView->horizontalScrollBar()->value() <= 0)
			return 56;
		if (table->viewport()->palette().color(QPalette::Base).alpha() != 255
			|| table->viewport()->palette().color(table->viewport()->backgroundRole()).alpha() != 255)
			return 43;
		const int editRow = zhSnapshot ? 7 : 1;
		QLineEdit* editor = nullptr;
		QImage img = editCellAndGrab(table, editRow, 0, &editor, true);
		if (!editor || !editor->isVisible())
			return 44;
		if (editor->palette().color(QPalette::Base).lightness() <= 200)
			return 45;
		QPoint topLeft = editor->parentWidget()->mapTo(table, editor->geometry().topLeft());
		QRect sampleRect(topLeft, editor->size());
		sampleRect.adjust(4, 4, -4, -4);
		double p75 = sampleP75Luminance(img, sampleRect);
		if (zhSnapshot)
		{
			if (!lightWindow.grab().save(snapshotDir + "/light_mainwindow_demo.png"))
				return 79;
			if (!graphicGui->grab().save(snapshotDir + "/light_graphiceq_edit.png"))
				return 47;
		}
		if (p75 <= 180.0)
			return 46;
		// Close active inline editor and verify invalid cell entries revert cleanly.
		table->setCurrentCell(0, 0);
		qApp->processEvents();
		table->item(editRow, 0)->setText("0");
		qApp->processEvents();
		if (table->item(editRow, 0)->text() != "11000")
			return 57;
		table->item(editRow, 0)->setText("nan");
		qApp->processEvents();
		if (table->item(editRow, 0)->text() != "11000")
			return 58;
		table->item(editRow, 1)->setText("-999");
		qApp->processEvents();
		if (table->item(editRow, 1)->text() != "0")
			return 59;
		// Verify CRLF clipboard paste strips trailing CR characters.
		{
			FilterTable pasteTable(&lightWindow);
			pasteTable.setLines("", {});
			QApplication::clipboard()->setText("Preamp: -2 dB\r\nPreamp: -3 dB");
			pasteTable.paste();
			QList<QString> pasted = pasteTable.getLines();
			if (pasted.size() != 2 || pasted[0] != "Preamp: -2 dB" || pasted[1] != "Preamp: -3 dB")
				return 60;
		}
		if (auto tabs = lightWindow.findChild<QTabWidget*>("tabWidget"))
			for (int i = tabs->count() - 1; i >= 0; --i)
				tabs->setTabText(i, tabs->tabText(i).remove('*'));
		if (zhSnapshot)
		{
			qApp->removeTranslator(&lightEditorTr);
			qApp->removeTranslator(&lightQtTr);
		}
	}

	// Dark mode (Obsidian + Warm Amber Gold) theme test and optional Chinese UI demo snapshot.
	{
		QTranslator qtTr, editorTr;
		const bool zhSnapshot = !snapshotDir.isEmpty();
		if (zhSnapshot)
		{
			const QLocale zh(QLocale::Chinese, QLocale::SimplifiedChineseScript, QLocale::China);
			QLocale::setDefault(zh);
			if (loadTranslation(qtTr, zh, "qtbase", ":/translations"))
				qApp->installTranslator(&qtTr);
			if (loadTranslation(editorTr, zh, "Editor", ":/translations"))
				qApp->installTranslator(&editorTr);
		}

		GUIHelper::applyTheme(*qApp, GUIHelper::ThemeMode::Dark);
		if (!GUIHelper::isDarkMode())
			return 48;
		if (qApp->palette().color(QPalette::Window) != QColor(QStringLiteral("#0e0e13"))
			|| qApp->palette().color(QPalette::Highlight) != QColor(QStringLiteral("#d99b2e"))
			|| qApp->palette().color(QPalette::HighlightedText) != QColor(QStringLiteral("#101116")))
			return 80;

		QString scriptName = "test.eel";
		if (zhSnapshot)
		{
			scriptName = "demo.eel";
			const QByteArray demoScript =
				"desc: Soft Clipper (Demo)\n"
				"drive:1.25<1.0,3.0,0.05>Drive\n"
				"@init\n"
				"g = drive;\n"
				"@sample\n"
				"spl0 = spl0 * g;\n"
				"spl1 = spl1 * g;\n";
			if (!writeFile(scriptName, demoScript))
				return 49;
			QProcess::execute(qEnvironmentVariable("SystemRoot") + "/System32/icacls.exe",
				{QDir::toNativeSeparators(dir.filePath(scriptName)), "/grant", "*S-1-5-19:R"});
		}

		const QByteArray darkConfig =
			"Preamp: -4 dB\n"
			"# Preamp: -2 dB\n"
			"GraphicEQ: 25 2.5; 63 3.5; 160 1; 400 -1.5; 1000 0; 2500 2; 6300 -1; 11000 0; 11806 -8; 16000 -2\n"
			"Compander: TimeConstant=0.22 Granularity=2 TFResolution=0 Points=\"95:-0.2; 200:0; 400:0.15; 800:0; 1600:-0.1; 3400:0; 7500:0.2\"\n"
			"SoundstageWideness: Level=65\n"
			"Liveprog: File=" + scriptName.toUtf8() + "\n";
		if (!writeFile("playback_config.txt", darkConfig))
			return 50;

		editorSettings(EDITOR_REGPATH).remove("openFiles");
		editorSettings(EDITOR_REGPATH).remove("openRoles");
		MainWindow darkWindow(dir);
		darkWindow.openProfiles();
		darkWindow.resize(1280, 960);
		darkWindow.show();
		qApp->processEvents();
		QEventLoop waitLoop;
		QTimer::singleShot(350, &waitLoop, &QEventLoop::quit);
		waitLoop.exec();
		qApp->processEvents();

		auto* graphicGui = findActiveGraphicEQ(darkWindow);
		auto* table = graphicGui ? graphicGui->findChild<QTableWidget*>("tableWidget") : nullptr;
		auto* darkView = graphicGui ? graphicGui->findChild<GraphicEQFilterGUIView*>() : nullptr;
		if (!graphicGui || !table || !darkView || table->rowCount() < 8)
			return 51;
		if (darkView->verticalScrollBar()->value() <= 0 || darkView->horizontalScrollBar()->value() <= 0)
			return 61;
		QLineEdit* darkEditor = nullptr;
		(void)editCellAndGrab(table, 7, 0, &darkEditor, true);
		if (!darkEditor || !darkEditor->isVisible())
			return 52;
		if (darkEditor->palette().color(QPalette::Base).lightness() >= 60
			|| darkEditor->palette().color(QPalette::Text).lightness() <= 200)
			return 53;

		auto* darkPowerBar = darkWindow.findChild<QWidget*>("powerToolBar");
		if (!darkPowerBar || darkPowerBar->minimumHeight() < GUIHelper::scale(40))
			return 81;
		if (zhSnapshot)
		{
			if (!darkWindow.grab().save(snapshotDir + "/dark_mainwindow_demo.png"))
				return 54;
			if (!graphicGui->grab().save(snapshotDir + "/dark_graphiceq_edit.png"))
				return 55;
			qApp->removeTranslator(&editorTr);
			qApp->removeTranslator(&qtTr);
		}
		if (auto tabs = darkWindow.findChild<QTabWidget*>("tabWidget"))
			for (int i = tabs->count() - 1; i >= 0; --i)
				tabs->setTabText(i, tabs->tabText(i).remove('*'));
	}

	// Audit Round 2 GUI regression checks: unshown GraphicEQ scroll persistence,
	// CopyFilterGUI/Scene UAF + inactive-tab clear, DelayFilterGUI 0.0, ExponentialSpinBox.
	{
		// 1. Unshown GraphicEQFilterGUI must preserve preset scroll offsets instead of saving 0.
		GraphicEQFilter geqFilter({{25.0, 0.0}, {1000.0, 2.0}, {16000.0, -1.0}}, 16384);
		GraphicEQFilterGUI unshownGeq(&geqFilter, dir.filePath("playback_config.txt"), nullptr);
		QVariantMap inPrefs;
		inPrefs.insert("scrollX", 250);
		inPrefs.insert("scrollY", 180);
		unshownGeq.loadPreferences(inPrefs);
		QVariantMap outPrefs;
		unshownGeq.storePreferences(outPrefs);
		if (qRound(outPrefs.value("scrollX", -1).toDouble()) != 250
			|| qRound(outPrefs.value("scrollY", -1).toDouble()) != 180)
			return 62;

		// 2. CopyFilterGUIScene::buildAssignments with many targets + duplicate target names must not UAF.
		{
			CopyFilterGUIScene copyScene;
			std::vector<std::wstring> channels = {L"L", L"R"};
			std::vector<Assignment> initial;
			for (int i = 0; i < 12; ++i)
			{
				Assignment a;
				a.targetChannel = L"T" + std::to_wstring(i);
				Assignment::Summand s;
				s.channel = L"L";
				s.factor = 1.0;
				s.isDecibel = false;
				a.sourceSum.push_back(s);
				initial.push_back(a);
			}
			copyScene.load(channels, initial);
			auto* src = new CopyFilterGUIChannelItem(QStringLiteral("R"), false);
			src->setPos(0, 0);
			copyScene.addItem(src);
			auto* dup1 = new CopyFilterGUIChannelItem(QStringLiteral("DUP"), true);
			dup1->setPos(0, 50);
			copyScene.addItem(dup1);
			auto* filler = new CopyFilterGUIChannelItem(QStringLiteral("MID"), true);
			filler->setPos(50, 50);
			copyScene.addItem(filler);
			auto* dup2 = new CopyFilterGUIChannelItem(QStringLiteral("DUP"), true);
			dup2->setPos(100, 50);
			copyScene.addItem(dup2);
			copyScene.addItem(new CopyFilterGUIConnectionItem(src, dup1, 1.0, false));
			copyScene.addItem(new CopyFilterGUIConnectionItem(src, filler, 0.5, false));
			copyScene.addItem(new CopyFilterGUIConnectionItem(src, dup2, 0.25, false));
			auto built = copyScene.buildAssignments();
			bool foundDupWithTwo = false;
			for (const auto& a : built)
				if (a.targetChannel == L"DUP" && a.sourceSum.size() == 2)
					foundDupWithTwo = true;
			if (!foundDupWithTwo)
				return 63;
		}

		// 3. CopyFilterGUI::store must clear the inactive form tab when assignments become empty.
		{
			Assignment a;
			a.targetChannel = L"L";
			Assignment::Summand s;
			s.channel = L"R";
			s.factor = 1.0;
			s.isDecibel = false;
			a.sourceSum.push_back(s);
			CopyFilter copyFilter({a});
			CopyFilterGUI copyGui(&copyFilter, nullptr);
			std::vector<std::wstring> channels = {L"L", L"R"};
			copyGui.configureChannels(channels);
			auto* copyView = copyGui.findChild<QGraphicsView*>();
			auto* copyTabs = copyGui.findChild<QTabWidget*>();
			if (!copyView || !copyTabs)
				return 64;
			copyTabs->setCurrentIndex(0);
			for (QGraphicsItem* item : copyView->scene()->items())
			{
				if (auto* conn = qgraphicsitem_cast<CopyFilterGUIConnectionItem*>(item))
				{
					copyView->scene()->removeItem(conn);
					delete conn;
				}
			}
			QString cmd, params;
			copyGui.store(cmd, params);
			QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
			if (!params.isEmpty() || !copyGui.findChildren<CopyFilterGUIRow*>().isEmpty())
				return 65;
		}

		// 4. DelayFilterGUI setting 0.0 must clamp dial to minimum cleanly.
		{
			DelayFilterGUI delayGui(10.0, true);
			auto* delayBox = delayGui.findChild<QDoubleSpinBox*>();
			auto* delayDial = delayGui.findChild<QDial*>();
			if (!delayBox || !delayDial)
				return 66;
			delayBox->setValue(0.0);
			if (delayDial->value() != delayDial->minimum())
				return 67;
			delayBox->setValue(50000.0);
			if (delayDial->value() != delayDial->maximum())
				return 68;
		}

		// 5. ExponentialSpinBox must avoid shift UB and log2(<=0).
		{
			struct TestExpSpinBox : public ExponentialSpinBox
			{
				using ExponentialSpinBox::valueFromText;
			};
			TestExpSpinBox spin;
			spin.setMinimum(128);
			spin.setMaximum(8388608);
			spin.setValue(128);
			spin.stepBy(100);
			if (spin.value() != 8388608)
				return 69;
			spin.stepBy(-100);
			if (spin.value() != 128)
				return 70;
			if (spin.valueFromText("0") != 128 || spin.valueFromText("-5") != 128)
				return 71;
		}

		// 6. Closing an unsaved New tab must not pollute File -> Recent menu with "".
		{
			MainWindow recentWin(dir);
			auto* newAction = recentWin.findChild<QAction*>("actionNew");
			auto* tabs = recentWin.findChild<QTabWidget*>("tabWidget");
			auto* fileMenu = recentWin.findChild<QMenu*>("menuFile");
			if (!newAction || !tabs || !fileMenu)
				return 72;
			newAction->trigger();
			if (tabs->count() < 1)
				return 73;
			tabs->tabCloseRequested(tabs->currentIndex());
			QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
			for (QAction* act : fileMenu->actions())
				if (!act->isSeparator() && act->text().isEmpty())
					return 74;
		}

		// 7. FilterTable::removeItem must clear selection/focus and savePreferences must keep unapplied scroll offsets.
		{
			FilterTable table(nullptr);
			const QString unshownPath = dir.filePath("unshown.txt");
			table.setLines(unshownPath, {"Preamp: -1 dB"});
			auto* added = table.addLine("Preamp: -2 dB");
			table.selectAll();
			table.removeItem(added);
			if (table.getSelectedItems().contains(added) || table.getFocusedItem() == added)
				return 75;
			table.setScrollOffsets(12, 345);
			table.savePreferences();
			auto perFile = editorSettings(EDITOR_PER_FILE_REGPATH);
			perFile.beginGroup(QString(unshownPath).replace('\\', '|'));
			const int savedX = perFile.value("scrollX", -1).toInt();
			const int savedY = perFile.value("scrollY", -1).toInt();
			perFile.endGroup();
			if (savedX != 12 || savedY != 345)
				return 76;
		}
	}

	GUIHelper::applyTheme(*qApp, GUIHelper::ThemeMode::System);
	return 0;
}
