// src/MainWindow.cpp
//----------------------------------
// RP Soundboard Source Code
// Copyright (c) 2015 Marius Graefe
// All rights reserved
// Contact: rp_soundboard@mgraefe.de
//----------------------------------

#include "common.h"
#include "Lang.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QResizeEvent>
#include <QMessageBox>
#include <QPropertyAnimation>
#include <QColorDialog>
#include <QImage>
#include <QPixmap>
#include <QPainter>
#include <QPainterPath>
#include <cmath>

#include "MainWindow.h"
#include "ConfigModel.h"
#include "Theme.h"
#include "RetroUi.h"
#include "main.h"
#include "SoundSettings.h"
#include "ts3log.h"
#include "SpeechBubble.h"
#include "buildinfo.h"
#include "plugin.h"
#include "ExpandableSection.h"
#include "samples.h"
#include "SoundButton.h"
#include "YouTube.h"
#include "YouTubeBrowser.h"
#include "HotkeyDialog.h"
#include "NowPlayingBar.h"
#include "LevelMeter.h"
#include "BoardIO.h"
#include "UpdateChecker.h"
#include "SpotifyStream.h"
#include "InstallAfterExit.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QShortcut>
#include <QTimer>
#include <QInputDialog>

#ifdef _WIN32
#include "Windows.h"
#endif

enum button_choices_e
{
	BC_CHOOSE = 0,
	BC_YOUTUBE_SEARCH,
	BC_YOUTUBE_LINK,
	BC_YOUTUBE_OPEN,
	BC_ADVANCED,
	BC_SET_HOTKEY,
	BC_SET_COLOR,
	BC_DELETE,
};


/** Small red "play" logo for the YouTube button */
static QPixmap makeYouTubePixmap(int size)
{
	const qreal dpr = 2.0;
	QPixmap pixmap(static_cast<int>(size * dpr), static_cast<int>(size * dpr));
	pixmap.setDevicePixelRatio(dpr);
	pixmap.fill(Qt::transparent);

	QPainter p(&pixmap);
	p.setRenderHint(QPainter::Antialiasing);
	QRectF body(0.5, size * 0.18, size - 1.0, size * 0.64);
	QPainterPath rounded;
	rounded.addRoundedRect(body, size * 0.18, size * 0.18);
	p.fillPath(rounded, QColor(230, 33, 23));

	QPainterPath tri;
	tri.moveTo(size * 0.40, size * 0.34);
	tri.lineTo(size * 0.68, size * 0.50);
	tri.lineTo(size * 0.40, size * 0.66);
	tri.closeSubpath();
	p.fillPath(tri, Qt::white);
	return pixmap;
}


static QPixmap recolorPixmapWhite(const QPixmap& source)
{
	QImage image = source.toImage().convertToFormat(QImage::Format_ARGB32);
	for (int y = 0; y < image.height(); ++y)
	{
		QRgb* row = reinterpret_cast<QRgb*>(image.scanLine(y));
		for (int x = 0; x < image.width(); ++x)
			row[x] = qRgba(255, 255, 255, qAlpha(row[x]));
	}
	return QPixmap::fromImage(image);
}


static QPixmap makeSunPixmap(int size, const QColor& color)
{
	const qreal dpr = 2.0;
	QPixmap pixmap(static_cast<int>(size * dpr), static_cast<int>(size * dpr));
	pixmap.setDevicePixelRatio(dpr);
	pixmap.fill(Qt::transparent);

	QPainter p(&pixmap);
	p.setRenderHint(QPainter::Antialiasing);

	const QPointF center(size / 2.0, size / 2.0);
	const qreal bodyRadius = size * 0.22;
	const qreal rayInner = size * 0.32;
	const qreal rayOuter = size * 0.46;
	const qreal rayWidth = std::max(1.2, size * 0.09);

	p.setPen(Qt::NoPen);
	p.setBrush(color);
	p.drawEllipse(center, bodyRadius, bodyRadius);

	QPen pen(color);
	pen.setWidthF(rayWidth);
	pen.setCapStyle(Qt::RoundCap);
	p.setPen(pen);
	constexpr qreal kQuarterPi = 0.7853981633974483;
	for (int i = 0; i < 8; ++i)
	{
		const qreal angle = i * kQuarterPi;
		const qreal c = std::cos(angle);
		const qreal s = std::sin(angle);
		p.drawLine(QPointF(center.x() + rayInner * c, center.y() + rayInner * s),
			QPointF(center.x() + rayOuter * c, center.y() + rayOuter * s));
	}

	return pixmap;
}


static QPixmap makeMoonPixmap(int size, const QColor& color)
{
	const qreal dpr = 2.0;
	QPixmap pixmap(static_cast<int>(size * dpr), static_cast<int>(size * dpr));
	pixmap.setDevicePixelRatio(dpr);
	pixmap.fill(Qt::transparent);

	QPainter p(&pixmap);
	p.setRenderHint(QPainter::Antialiasing);

	const QPointF center(size / 2.0 + 2 , size / 2.0);
	const qreal radius = size * 0.42;
	const qreal cutDx = size * 0.35;
	const qreal cutDy = size * -0.2;

	QPainterPath full;
	full.addEllipse(center, radius, radius);
	QPainterPath cut;
	cut.addEllipse(QPointF(center.x() + cutDx, center.y() + cutDy), radius, radius);

	p.setPen(Qt::NoPen);
	p.setBrush(color);
	p.drawPath(full.subtracted(cut));

	return pixmap;
}


MainWindow::MainWindow(ConfigModel* model, QWidget* parent /*= 0*/) :
	QWidget(parent),
	ui(new Ui::MainWindow),
	m_model(model),
	m_modelObserver(*this),
	m_buttonBubble(nullptr)
{
	/* Ensure resources are loaded */
	Q_INIT_RESOURCE(qtres);

	m_pauseIcon = QIcon(":/icon/img/pausebutton_32.png");
	m_playIcon = QIcon(":/icon/img/playarrow_32.png");

	for (int i = 0; i < 4; ++i)
	{
		m_speakerPixmapsLight[i] = QPixmap(QString(":/icon/img/speaker_icon_%1_64.png").arg(i));
		m_speakerPixmapsDark[i] = recolorPixmapWhite(m_speakerPixmapsLight[i]);
	}

	ui->setupUi(this);
	QIcon appIcon;
	for (int s : {16, 32, 64, 128})
		appIcon.addPixmap(Retro::logo(s));
	setWindowIcon(appIcon);
	// setAttribute(Qt::WA_DeleteOnClose);

	createConfigButtons();

	/* YouTube: download progress + button that opens the YouTube window */
	m_ytProgress = new QProgressBar(this);
	m_ytProgress->setMaximumWidth(90);
	m_ytProgress->setMaximumHeight(14);
	m_ytProgress->setTextVisible(false);
	m_ytProgress->setToolTip(L("Downloading from YouTube"));
	// colors come from the theme style sheet
	m_ytProgress->hide();
	ui->mainControlLineLayout->addWidget(m_ytProgress);

	/* Brand header on top: logo, wordmark, YouTube + theme button */
	m_header = new Retro::Header(L("Soundboard"), this);
	static_cast<QBoxLayout*>(layout())->insertWidget(0, m_header);
	buildUpdateBanner();
	// header goes edge to edge, everything else gets its own margins
	layout()->setContentsMargins(0, 0, 0, 6);
	ui->gridLayout->setContentsMargins(10, 10, 10, 6);
	ui->gridLayout->setSpacing(8);
	ui->mainControlLineLayout->setContentsMargins(10, 4, 10, 4);
	ui->frame->setContentsMargins(10, 0, 10, 0);

	m_ytButton = new QPushButton(L("YouTube"), m_header);
	m_ytButton->setObjectName("accentButton");
	m_ytButton->setIcon(QIcon(Retro::playIcon(16)));
	m_ytButton->setIconSize(QSize(16, 16));
	m_ytButton->setMinimumHeight(30);
	m_ytButton->setCursor(Qt::PointingHandCursor);
	m_ytButton->setToolTip(L("Search YouTube, play videos directly and save them to buttons"));
	connect(m_ytButton, &QPushButton::clicked, this, [this]() { openYouTube(-1); });
	m_header->trailingLayout()->addWidget(m_ytButton);

	m_hotkeyButton = new QPushButton(L("Hotkeys"), m_header);
	m_hotkeyButton->setObjectName("ghostButton");
	m_hotkeyButton->setIcon(QIcon(Retro::keyboardIcon(16)));
	m_hotkeyButton->setIconSize(QSize(16, 16));
	m_hotkeyButton->setMinimumHeight(30);
	m_hotkeyButton->setCursor(Qt::PointingHandCursor);
	m_hotkeyButton->setToolTip(L("See and set all soundboard hotkeys in one place"));
	connect(m_hotkeyButton, &QPushButton::clicked, this, &MainWindow::openHotkeys);
	m_header->trailingLayout()->insertWidget(m_header->trailingLayout()->indexOf(m_ytButton), m_hotkeyButton);

#ifdef _WIN32
	if (SpotifyStream* spotify = SpotifyStream::instance())
	{
		m_spotifyButton = new QPushButton("Spotify", m_header);
		m_spotifyButton->setObjectName("ghostButton");
		m_spotifyButton->setCheckable(true);
		m_spotifyButton->setIconSize(QSize(16, 16));
		m_spotifyButton->setMinimumHeight(30);
		m_spotifyButton->setCursor(Qt::PointingHandCursor);
		connect(m_spotifyButton, &QPushButton::clicked, this, [](bool) { sb_toggleSpotify(); });
		connect(spotify, &SpotifyStream::changed, this, &MainWindow::updateSpotifyButton);
		m_header->trailingLayout()->insertWidget(m_header->trailingLayout()->indexOf(m_hotkeyButton), m_spotifyButton);
		updateSpotifyButton();
	}
#endif

	QPushButton* searchButton = new QPushButton(m_header);
	searchButton->setObjectName("themeButton"); // same round icon button look
	searchButton->setFixedSize(30, 30);
	searchButton->setIcon(QIcon(Retro::searchIcon(16)));
	searchButton->setIconSize(QSize(16, 16));
	searchButton->setCursor(Qt::PointingHandCursor);
	searchButton->setToolTip(L("Quick search: find and play any sound (Ctrl+K, or set a hotkey for it)"));
	connect(searchButton, &QPushButton::clicked, this, []() { sb_openQuickSearch(); });
	m_header->trailingLayout()->insertWidget(0, searchButton);
	QShortcut* quickShortcut = new QShortcut(QKeySequence("Ctrl+K"), this);
	connect(quickShortcut, &QShortcut::activated, this, []() { sb_openQuickSearch(); });

	m_statusResetTimer = new QTimer(this);
	m_statusResetTimer->setSingleShot(true);
	connect(
		m_statusResetTimer, &QTimer::timeout, this,
		[this]()
		{
			ui->labelStatus->setStyleSheet(QString());
			ui->labelStatus->setText(QString(L("Configuration %1")).arg(m_model->getConfiguration() + 1));
		}
	);

	if (YouTubeManager* yt = YouTubeManager::instance())
	{
		connect(yt, &YouTubeManager::downloadStarted, this, &MainWindow::onYouTubeDownloadStarted);
		connect(yt, &YouTubeManager::downloadProgress, this, &MainWindow::onYouTubeDownloadProgress);
		connect(yt, &YouTubeManager::downloadFinished, this, &MainWindow::onYouTubeDownloadFinished);
		connect(yt, &YouTubeManager::statusMessage, this, &MainWindow::onYouTubeStatusMessage);
	}

	m_themeButton = new QPushButton(m_header);
	m_themeButton->setObjectName("themeButton");
	m_themeButton->setFixedSize(30, 30);
	m_themeButton->setIconSize(QSize(20, 20));
	m_themeButton->setCursor(Qt::PointingHandCursor);
	connect(m_themeButton, &QPushButton::clicked, this, &MainWindow::onThemeButtonClicked);
	m_header->trailingLayout()->addWidget(m_themeButton);

	{
		// language, in its own row below the checkboxes
		QHBoxLayout* langRow = new QHBoxLayout();
		langRow->setContentsMargins(0, 6, 0, 0);
		QLabel* langLabel = new QLabel(L("Language:"), ui->settingsWidget);
		m_languageCombo = new QComboBox(ui->settingsWidget);
		m_languageCombo->addItem("Deutsch", Lang::code(Language::German));
		m_languageCombo->addItem("English", Lang::code(Language::English));
		Lang::keep(m_languageCombo); // the names of the languages stay as they are
		m_languageCombo->setCurrentIndex(m_model->getLanguage() == Language::English ? 1 : 0);
		connect(m_languageCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
			m_model->setLanguage(Lang::fromCode(m_languageCombo->currentData().toString()));
		});
		langRow->addWidget(langLabel);
		langRow->addWidget(m_languageCombo);
		langRow->addStretch(1);
		ui->verticalLayout_3->addLayout(langRow);
	}
	Lang::keep(ui->playingLabel); // shows file names
	connect(Lang::notifier(), &Lang::Notifier::changed, this, [this]() {
		// texts that are put together in code
		applyTheme(m_model->getThemeMode());
		updateAudioControls();
	});

	settingsSection = new ExpandableSection(L("Settings"), 200, this);
	settingsSection->setContentLayout(*ui->settingsWidget->layout());
	layout()->addWidget(settingsSection);

	configsSection = new ExpandableSection(L("Configurations"), 200, this);
	configsSection->setContentLayout(*ui->configsWidget->layout());
	layout()->addWidget(configsSection);
	settingsSection->setContentsMargins(10, 0, 10, 0);
	configsSection->setContentsMargins(10, 0, 10, 0);
	buildAudioSection();

	m_nowPlaying = new NowPlayingBar(sb_getSampler(), this);
	m_nowPlaying->setThemeMode(m_model->getThemeMode());
	{
		QBoxLayout* root = static_cast<QBoxLayout*>(layout());
		root->insertWidget(root->indexOf(ui->frame), m_nowPlaying);
		buildSpotifyRow();
		root->insertWidget(root->indexOf(ui->frame), m_spotifyRow);
		m_levelMeter = new LevelMeter(sb_getSampler(), this);
		m_levelMeter->setThemeMode(m_model->getThemeMode());
		root->insertWidget(root->indexOf(ui->frame), m_levelMeter);
	}

	QAction* actChooseFile = new QAction(L("Choose File"), this);
	actChooseFile->setData((int)BC_CHOOSE);
	m_buttonContextMenu.addAction(actChooseFile);

	QAction* actYouTubeSearch = new QAction(QIcon(makeYouTubePixmap(16)), L("Choose from YouTube..."), this);
	actYouTubeSearch->setData((int)BC_YOUTUBE_SEARCH);
	m_buttonContextMenu.addAction(actYouTubeSearch);

	QAction* actYouTubeLink = new QAction(L("Paste YouTube link..."), this);
	actYouTubeLink->setData((int)BC_YOUTUBE_LINK);
	m_buttonContextMenu.addAction(actYouTubeLink);

	actOpenYouTubeSource = new QAction(L("Open on YouTube"), this);
	actOpenYouTubeSource->setData((int)BC_YOUTUBE_OPEN);
	m_buttonContextMenu.addAction(actOpenYouTubeSource);

	m_buttonContextMenu.addSeparator();

	QAction* actAdvancedOpts = new QAction(L("Edit, trim && loop..."), this);
	actAdvancedOpts->setData((int)BC_ADVANCED);
	m_buttonContextMenu.addAction(actAdvancedOpts);

	actSetHotkey = new QAction(L("Set Hotkey"), this);
	actSetHotkey->setData((int)BC_SET_HOTKEY);
	m_buttonContextMenu.addAction(actSetHotkey);

	QAction* actSetColor = new QAction(L("Set Color"), this);
	actSetColor->setData((int)BC_SET_COLOR);
	m_buttonContextMenu.addAction(actSetColor);

	QAction* actDeleteButton = new QAction(L("Danger: Reset Button"), this);
	actDeleteButton->setData((int)BC_DELETE);
	m_buttonContextMenu.addAction(actDeleteButton);

	createButtons();

	ui->b_stop->setContextMenuPolicy(Qt::CustomContextMenu);
	ui->b_pause->setContextMenuPolicy(Qt::CustomContextMenu);
	ui->cb_mute_locally->setContextMenuPolicy(Qt::CustomContextMenu);
	ui->cb_mute_myself->setContextMenuPolicy(Qt::CustomContextMenu);
	ui->sl_volumeLocal->setContextMenuPolicy(Qt::CustomContextMenu);
	ui->sl_volumeRemote->setContextMenuPolicy(Qt::CustomContextMenu);

	connect(ui->b_stop, SIGNAL(clicked()), this, SLOT(onClickedStop()));
	connect(
		ui->b_stop, SIGNAL(customContextMenuRequested(const QPoint&)), this,
		SLOT(showStopButtonContextMenu(const QPoint&))
	);
	connect(ui->b_pause, SIGNAL(clicked()), this, SLOT(onButtonPausePressed()));
	connect(
		ui->b_pause, SIGNAL(customContextMenuRequested(const QPoint&)), this,
		SLOT(showPauseButtonContextMenu(const QPoint&))
	);
	connect(ui->sl_volumeLocal, SIGNAL(valueChanged(int)), this, SLOT(onUpdateVolumeLocal(int)));
	connect(ui->sl_volumeRemote, SIGNAL(valueChanged(int)), this, SLOT(onUpdateVolumeRemote(int)));
	connect(ui->cb_mute_locally, SIGNAL(clicked(bool)), this, SLOT(onUpdateMuteLocally(bool)));
	connect(ui->sb_rows, SIGNAL(valueChanged(int)), this, SLOT(onUpdateRows(int)));
	connect(ui->sb_cols, SIGNAL(valueChanged(int)), this, SLOT(onUpdateCols(int)));
	connect(ui->cb_mute_myself, SIGNAL(clicked(bool)), this, SLOT(onUpdateMuteMyself(bool)));
	connect(ui->cb_show_hotkeys_on_buttons, SIGNAL(clicked(bool)), this, SLOT(onUpdateShowHotkeysOnButtons(bool)));
	connect(ui->cb_disable_hotkeys, SIGNAL(clicked(bool)), this, SLOT(onUpdateHotkeysDisabled(bool)));
	connect(ui->filterEdit, SIGNAL(textChanged(const QString&)), this, SLOT(onFilterEditTextChanged(const QString&)));
	connect(
		ui->cb_mute_locally, &QCheckBox::customContextMenuRequested, [this](const QPoint& point)
		{ this->showSetHotkeyMenu(HOTKEY_MUTE_ON_MY_CLIENT, ui->cb_mute_locally->mapToGlobal(point)); }
	);
	connect(
		ui->cb_mute_myself, &QCheckBox::customContextMenuRequested, [this](const QPoint& point)
		{ this->showSetHotkeyMenu(HOTKEY_MUTE_MYSELF, ui->cb_mute_myself->mapToGlobal(point)); }
	);
	connect(
		ui->sl_volumeLocal, &QSlider::customContextMenuRequested, this, &MainWindow::onVolumeSliderContextMenuLocal
	);
	connect(
		ui->sl_volumeRemote, &QSlider::customContextMenuRequested, this, &MainWindow::onVolumeSliderContextMenuRemote
	);

	/* Load/Save Model */
	connect(ui->pushLoad, SIGNAL(released()), this, SLOT(onLoadModel()));
	connect(ui->pushSave, SIGNAL(released()), this, SLOT(onSaveModel()));
	{
		QPushButton* share = new QPushButton(L("Share board..."), ui->frame_2);
		share->setToolTip(L("Save the active configuration as one file for friends (YouTube sounds as links)"));
		connect(share, &QPushButton::clicked, this, [this]() { BoardIO::exportActive(this, m_model); });
		QPushButton* importBtn = new QPushButton(L("Import board..."), ui->frame_2);
		importBtn->setToolTip(L("Load a shared board into the active configuration, YouTube sounds download by themselves"));
		connect(importBtn, &QPushButton::clicked, this, [this]() { BoardIO::importIntoActive(this, m_model); });
		ui->verticalLayout->addWidget(share);
		ui->verticalLayout->addWidget(importBtn);
	}

	ui->playingIconLabel->hide();
	ui->playingLabel->setText("");
	playingIconTimer = new QTimer(this);
	playingIconTimer->setInterval(150);
	connect(playingIconTimer, SIGNAL(timeout()), this, SLOT(onPlayingIconTimer()));

	Sampler* sampler = sb_getSampler();
	connect(
		sampler, SIGNAL(onStartPlaying(bool, QString)), this, SLOT(onStartPlayingSound(bool, QString)),
		Qt::QueuedConnection
	);
	connect(sampler, SIGNAL(onStopPlaying()), this, SLOT(onStopPlayingSound()), Qt::QueuedConnection);
	connect(
		sampler, SIGNAL(onPausePlaying()), this, SLOT(onPausePlayingSound())
	); // No queued connection since signal is emitted from GUI Thread
	connect(
		sampler, SIGNAL(onUnpausePlaying()), this, SLOT(onUnpausePlayingSound())
	); // No queued connection since signal is emitted from GUI Thread

	createBubbles();

	m_model->addObserver(&m_modelObserver);

	/* Force configuration 0 */
	setConfiguration(0);

	applyTheme(m_model->getThemeMode());

	Lang::track(this); // translate texts from the .ui file, and again when the language changes
}

void MainWindow::setConfiguration(int cfg)
{
	if (cfg < 0 || cfg >= NUM_CONFIGS)
	{
		logError("Invalid config id: %i", cfg);
		return;
	}

	m_configRadioButtons[cfg]->setChecked(true);
	m_model->setConfiguration(cfg);
	ui->labelStatus->setText(QString(L("Configuration %1")).arg(cfg + 1));
}

void MainWindow::setServerConnected(bool connected)
{
	m_notConnectedBubble->setTempHidden(connected);
	for (SpeechBubble* bubble : {m_buttonBubble, m_stopBubble, m_colsBubble})
		if (bubble)
			bubble->setTempHidden(!connected);

	setEnabled(connected);
}


void MainWindow::onSetConfig()
{
	QRadioButton* button = qobject_cast<QRadioButton*>(sender());
	int configId = button->property("configId").toInt();
	setConfiguration(configId);
}

void MainWindow::onConfigHotkey()
{
	QPushButton* button = qobject_cast<QPushButton*>(sender());
	int configId = button->property("configId").toInt();

	char buf[16];
	sb_getInternalConfigHotkeyName(configId, buf);
	sb_requestHotkeyInput(buf, this);
}


MainWindow::~MainWindow()
{
	// The YouTube window is a separate top level window (so it stays usable while we are disabled)
	delete m_ytBrowser;
	m_ytBrowser = nullptr;
	delete m_hotkeyDialog;
	m_hotkeyDialog = nullptr;

	m_model->remObserver(&m_modelObserver);
	delete ui;
}

void MainWindow::onSaveModel()
{
	QString fn = QFileDialog::getSaveFileName(this, L("Choose File to Save"), QString(), L("Ini Files (*.ini)"));
	if (fn.isNull())
		return;
	m_model->writeConfig(fn);
}

void MainWindow::onLoadModel()
{
	QString fn = QFileDialog::getOpenFileName(this, L("Choose File to Load"), QString(), L("Ini Files (*.ini)"));
	if (fn.isNull())
		return;
	m_model->readConfig(fn);
}

void MainWindow::closeEvent(QCloseEvent*)
{
	m_model->setWindowSize(size().width(), size().height());
}

void MainWindow::onClickedPlay()
{
	QPushButton* button = dynamic_cast<QPushButton*>(sender());
	size_t buttonId =
		std::find_if(m_buttons.begin(), m_buttons.end(), [button](SoundButton* b) { return b == button; }) -
		m_buttons.begin();

	playSound(buttonId);
}


void MainWindow::onClickedStop()
{
	sb_stopPlaybackFaded();
}


void MainWindow::onUpdateVolumeLocal(int val)
{
	m_model->setVolumeLocal(val);
}


void MainWindow::onUpdateVolumeRemote(int val)
{
	m_model->setVolumeRemote(val);
}


void MainWindow::onUpdateMuteLocally(bool val)
{
	m_model->setPlaybackLocal(!val);
}


void MainWindow::onUpdateCols(int val)
{
	m_model->setCols(val);
}


void MainWindow::onUpdateRows(int val)
{
	m_model->setRows(val);
}


void MainWindow::onUpdateMuteMyself(bool val)
{
	m_model->setMuteMyselfDuringPb(val);
}


void MainWindow::createButtons()
{
	for (SoundButton* button : m_buttons)
		delete button;
	m_buttons.clear();

	int numRows = m_model->getRows();
	int numCols = m_model->getCols();

	for (int i = 0; i < numRows; i++)
	{
		for (int j = 0; j < numCols; j++)
		{
			SoundButton* elem = new SoundButton(this);
			elem->setProperty("buttonId", (int)m_buttons.size());
			elem->setText(L("(no file)"));
			elem->setEnabled(true);
			QSizePolicy policy(QSizePolicy::Ignored, QSizePolicy::Expanding);
			policy.setRetainSizeWhenHidden(true);
			elem->setSizePolicy(policy);
			ui->gridLayout->addWidget(elem, i, j);
			connect(elem, SIGNAL(clicked()), this, SLOT(onClickedPlay()));
			elem->setContextMenuPolicy(Qt::CustomContextMenu);
			connect(
				elem, SIGNAL(customContextMenuRequested(const QPoint&)), this,
				SLOT(showButtonContextMenu(const QPoint&))
			);
			connect(elem, SIGNAL(fileDropped(QList<QUrl>)), this, SLOT(onButtonFileDropped(QList<QUrl>)));
			connect(elem, SIGNAL(buttonDropped(SoundButton*)), this, SLOT(onButtonDroppedOnButton(SoundButton*)));

			elem->updateGeometry();
			m_buttons.push_back(elem);
		}
	}

	for (int i = 0; i < (int)m_buttons.size(); i++)
		updateButtonText(i);

	if (m_buttonBubble)
		m_buttonBubble->attachTo(m_buttons[0]);
}


void MainWindow::createConfigButtons()
{
	for (int i = 0; i < NUM_CONFIGS; i++)
	{
		m_configRadioButtons[i] = new QRadioButton(this);
		m_configRadioButtons[i]->setText(QString(L("Config %1")).arg(i + 1));
		m_configRadioButtons[i]->setProperty("configId", i);
		m_configRadioButtons[i]->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
		ui->configsGrid->addWidget(m_configRadioButtons[i], 0, i, Qt::AlignCenter);
		connect(m_configRadioButtons[i], SIGNAL(clicked()), this, SLOT(onSetConfig()));

		m_configHotkeyButtons[i] = new QPushButton(this);
		m_configHotkeyButtons[i]->setText(L("Set hotkey"));
		m_configHotkeyButtons[i]->setProperty("configId", i);
		m_configHotkeyButtons[i]->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
		m_configHotkeyButtons[i]->setToolTipDuration(0);
		m_configHotkeyButtons[i]->setToolTip(getConfigShortcutString(i));
		ui->configsGrid->addWidget(m_configHotkeyButtons[i], 1, i, Qt::AlignCenter);
		connect(m_configHotkeyButtons[i], SIGNAL(clicked()), this, SLOT(onConfigHotkey()));

		ui->configsWidget->updateGeometry();
	}
}


bool MainWindow::hotkeysEnabled()
{
	return m_model->getHotkeysEnabled();
}

void MainWindow::updateButtonText(int i)
{
	if (i >= (int)m_buttons.size())
		return;

	QString text;
	bool empty = true;
	SoundButton::Source source = SoundButton::Source::File;
	const SoundInfo* info = m_model->getSoundInfo(i);
	if (info && !info->filename.isEmpty())
	{
		empty = false;
		if (!info->customText.isEmpty())
			text = unescapeCustomText(info->customText);
		else
			text = QFileInfo(info->filename).baseName();

		if (!info->sourceUrl.isEmpty() && !QFileInfo(info->filename).isFile())
		{
			YouTubeManager* yt = YouTubeManager::instance();
			bool loading = yt && yt->isDownloading(YouTube::videoId(info->sourceUrl));
			source = loading ? SoundButton::Source::Downloading : SoundButton::Source::YouTube;
		}
	}
	else
		text = L("(no file)");

	QString shortcut = m_model->getShowHotkeysOnButtons() ? getShortcutString(i) : QString();
	m_buttons[i]->setContent(text, empty, source, shortcut);
	m_buttons[i]->setBackgroundColor(info ? info->customColor : QColor(0, 0, 0, 0));
}


void MainWindow::showButtonContextMenu(const QPoint& point)
{
	QPushButton* button = dynamic_cast<QPushButton*>(sender());
	size_t buttonId =
		std::find_if(m_buttons.begin(), m_buttons.end(), [button](SoundButton* b) { return b == button; }) -
		m_buttons.begin();

	QString shortcutName = getShortcutString(buttonId);
	QString hotkeyText = L("Set hotkey (current: %1)").arg(shortcutName.isEmpty() ? L("None") : shortcutName);
	actSetHotkey->setText(hotkeyText);

	const SoundInfo* clickedInfo = m_model->getSoundInfo(buttonId);
	actOpenYouTubeSource->setVisible(clickedInfo && !clickedInfo->sourceUrl.isEmpty());

	QPoint globalPos = m_buttons[buttonId]->mapToGlobal(point);
	QAction* action = m_buttonContextMenu.exec(globalPos);
	if (action)
	{
		bool ok = false;
		int choice = action->data().toInt(&ok);
		if (ok)
		{
			switch (choice)
			{
			case BC_CHOOSE:
				chooseFile(buttonId);
				break;
			case BC_YOUTUBE_SEARCH:
				openYouTube((int)buttonId);
				break;
			case BC_YOUTUBE_LINK:
				pasteYouTubeLink(buttonId);
				break;
			case BC_YOUTUBE_OPEN:
				openYouTubeSource(buttonId);
				break;
			case BC_ADVANCED:
				openAdvanced(buttonId);
				break;
			case BC_SET_HOTKEY:
				openHotkeySetDialog(buttonId);
				break;
			case BC_SET_COLOR:
				openButtonColorDialog(buttonId);
				break;
			case BC_DELETE:
				deleteButton(buttonId);
				break;
			default:
				break;
			}
		}
		else
			logError("Invalid user data in context menu");
	}
}


void MainWindow::setPlayingLabelIcon(int index)
{
	bool dark = themeIsDark(m_model->getThemeMode());
	ui->playingIconLabel->setPixmap(dark ? m_speakerPixmapsDark[index] : m_speakerPixmapsLight[index]);
}


void MainWindow::playSound(size_t buttonId)
{
	const SoundInfo* info = m_model->getSoundInfo(buttonId);
	if (!info)
		return;
	if (QApplication::keyboardModifiers() & Qt::ShiftModifier)
		sb_enqueueFile(*info); // Shift+click: play after the current sound
	else
		sb_playFile(*info);
}


void MainWindow::chooseFile(size_t buttonId)
{
	QString filePath = m_model->getFileName(buttonId);
	QString fn = QFileDialog::getOpenFileName(this, L("Choose File"), filePath, L("Files (*.*)"));
	if (fn.isNull())
		return;
	setButtonFile(buttonId, fn);
}


void MainWindow::openAdvanced(size_t buttonId)
{
	const SoundInfo* buttonInfo = m_model->getSoundInfo(buttonId);
	SoundInfo defaultInfo;
	const SoundInfo& info = buttonInfo ? *buttonInfo : defaultInfo;
	SoundSettingsQt dlg(info, buttonId, this);
	dlg.setWindowTitle(QString(L("Sound %1 Settings")).arg(QString::number(buttonId + 1)));
	if (dlg.exec() == QDialog::Accepted)
		m_model->setSoundInfo(buttonId, dlg.getSoundInfo());
}


void MainWindow::deleteButton(size_t buttonId)
{
	const SoundInfo* info = m_model->getSoundInfo(buttonId);
	if (info)
		m_model->setSoundInfo(buttonId, SoundInfo());
}


void MainWindow::createBubbles()
{
	m_notConnectedBubble = new SpeechBubble(this);
	m_notConnectedBubble->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Minimum);
	m_notConnectedBubble->setFixedSize(350, 110);
	m_notConnectedBubble->setBackgroundColor(QColor(255, 255, 255));
	m_notConnectedBubble->setBubbleStyle(false);
	m_notConnectedBubble->setClosable(false);
	m_notConnectedBubble->setText(
		L("You are not connected to a server.\n"
		"Retro Soundboard is disabled until you are connected properly.")
	);
	m_notConnectedBubble->attachTo(this);

	if (m_model->getBubbleButtonsBuild() == 0)
	{
		m_buttonBubble = new SpeechBubble(this);
		m_buttonBubble->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Minimum);
		m_buttonBubble->setFixedSize(250, 80);
		m_buttonBubble->setText(L("Right click to choose sound file or open advanced options."));
		m_buttonBubble->attachTo(m_buttons[0]);
		m_buttonBubble->setTempHidden(true);
		connect(m_buttonBubble, &SpeechBubble::closePressed, [this]() {
			m_model->setBubbleButtonsBuild(buildinfo_getBuildNumber());
			m_buttonBubble = nullptr;
		});
	}

	if (m_model->getBubbleStopBuild() == 0)
	{
		m_stopBubble = new SpeechBubble(this);
		m_stopBubble->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Minimum);
		m_stopBubble->setFixedSize(220, 80);
		m_stopBubble->setText(L("Stop the currently playing sound."));
		m_stopBubble->attachTo(ui->b_stop);
		m_stopBubble->setTempHidden(true);
		connect(m_stopBubble, &SpeechBubble::closePressed, [this]() {
			m_model->setBubbleStopBuild(buildinfo_getBuildNumber());
			m_stopBubble = nullptr;
		});
	}

	if (m_model->getBubbleColsBuild() == 0)
	{
		settingsSection->setExpanded(true);
		m_colsBubble = new SpeechBubble(this);
		m_colsBubble->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Minimum);
		m_colsBubble->setFixedSize(250, 80);
		m_colsBubble->setText(L("Change the number of buttons on the soundboard."));
		m_colsBubble->attachTo(ui->sb_cols);
		m_colsBubble->setTempHidden(true);
		connect(m_colsBubble, &SpeechBubble::closePressed, [this]() {
			m_model->setBubbleColsBuild(buildinfo_getBuildNumber());
			m_colsBubble = nullptr;
		});
	}
}


void MainWindow::showStopButtonContextMenu(const QPoint& point)
{
	showSetHotkeyMenu(HOTKEY_STOP_ALL, ui->b_stop->mapToGlobal(point));
}


void MainWindow::showPauseButtonContextMenu(const QPoint& point)
{
	showSetHotkeyMenu(HOTKEY_PAUSE_ALL, ui->b_pause->mapToGlobal(point));
}


void MainWindow::showSetHotkeyMenu(const char* hotkeyName, const QPoint& point)
{
	QString hotkeyString = getShortcutString(hotkeyName);
	QString hotkeyText = L("Set hotkey (current: %1)").arg(hotkeyString.isEmpty() ? L("None") : hotkeyString);

	QMenu menu;
	menu.addAction(hotkeyText);
	QAction* action = menu.exec(point);
	if (action)
		sb_requestHotkeyInput(hotkeyName, this);
}


void MainWindow::onStartPlayingSound(bool preview, QString filename)
{
	QFileInfo info(filename);
	ui->playingLabel->setText(info.fileName());
	setPlayingLabelIcon(0);
	ui->playingIconLabel->show();
	playingIconIndex = 1;
	playingIconTimer->start();
	ui->b_stop->setEnabled(true);
	ui->b_pause->setEnabled(true);
	ui->b_pause->setIcon(m_pauseIcon);
}


void MainWindow::onStopPlayingSound()
{
	playingIconTimer->stop();
	ui->playingLabel->setText("");
	ui->playingIconLabel->hide();
	ui->b_pause->setIcon(m_pauseIcon);
}


void MainWindow::onPausePlayingSound()
{
	playingIconTimer->stop();
	ui->b_pause->setIcon(m_playIcon);
}


void MainWindow::onUnpausePlayingSound()
{
	playingIconTimer->start();
	ui->b_pause->setIcon(m_pauseIcon);
}


void MainWindow::onPlayingIconTimer()
{
	setPlayingLabelIcon(playingIconIndex);
	++playingIconIndex %= 4;
}


void MainWindow::openHotkeySetDialog(size_t buttonId)
{
	openHotkeySetDialog(buttonId, this);
}


void MainWindow::openButtonColorDialog(size_t buttonId)
{
	QColorDialog dialog;
	const SoundInfo* pinfo = m_model->getSoundInfo(buttonId);
	SoundInfo info = pinfo ? *pinfo : SoundInfo();
	dialog.setCurrentColor(info.customColor);
	dialog.setWindowTitle(L("Choose button color"));
	if (dialog.exec())
	{
		info.customColor = dialog.currentColor();
		m_model->setSoundInfo(buttonId, info);
	}
}


QString MainWindow::unescapeCustomText(const QString& text)
{
	QString cpy = text;
	return cpy.replace("\\n", "\n");
}


void MainWindow::openHotkeySetDialog(size_t buttonId, QWidget* parent)
{
	char intName[16];
	sb_getInternalHotkeyName((int)buttonId, intName);
	sb_requestHotkeyInput(intName, parent);
}


QString MainWindow::getShortcutString(const char* internalName)
{
	std::vector<char> name(128, 0);
	char* namePtr = name.data();
	unsigned int res = ts3Functions.getHotkeyFromKeyword(getPluginID(), &internalName, &namePtr, 1, 128);
	QString str = res == 0 ? QString(name.data()) : QString();
	return str;
}


QString MainWindow::getShortcutString(size_t buttonId)
{
	char intName[16];
	sb_getInternalHotkeyName((int)buttonId, intName);
	return getShortcutString(intName);
}

QString MainWindow::getConfigShortcutString(int cfg)
{
	char buf[16];
	sb_getInternalConfigHotkeyName(cfg, buf);
	QString shortcut = getShortcutString(buf);
	if (!shortcut.isEmpty())
		return shortcut;

	return QString(L("no hotkey"));
}


void MainWindow::openYouTubeSearch(const QString& query)
{
	openYouTube(-1);
	if (m_ytBrowser)
		m_ytBrowser->searchFor(query);
}


void MainWindow::openHotkeys()
{
	if (!m_hotkeyDialog)
		m_hotkeyDialog = new HotkeyDialog(m_model, nullptr);
	m_hotkeyDialog->showNormal();
	m_hotkeyDialog->raise();
	m_hotkeyDialog->activateWindow();
}


void MainWindow::onHotkeyRecordedEvent(const char* keyword, const char* key)
{
	QString sKey = key;
	if (m_hotkeyDialog)
		m_hotkeyDialog->onHotkeyRecorded(QString(keyword), sKey);

	int configId = -1;
	if (sscanf(keyword, "config_%i", &configId) == 1)
	{
		if (configId >= 0 && configId < NUM_CONFIGS)
			m_configHotkeyButtons[configId]->setToolTip(sKey);
		else
			logError("Invalid hotkey keyword: %s", keyword);
	}
	else
	{
		QString sKeyword = keyword;

		emit hotkeyRecordedEvent(sKey, sKeyword);

		if (m_model->getShowHotkeysOnButtons())
			for (size_t i = 0; i < m_buttons.size(); i++)
				updateButtonText(i);
	}
}


void MainWindow::onUpdateShowHotkeysOnButtons(bool val)
{
	m_model->setShowHotkeysOnButtons(val);
}


void MainWindow::onUpdateHotkeysDisabled(bool val)
{
	m_model->setHotkeysEnabled(!val);
}


void MainWindow::showEvent(QShowEvent* evt)
{
	QWidget::showEvent(evt);

	for (size_t i = 0; i < m_buttons.size(); i++)
		updateButtonText(i);

	applyWindowsTitleBarTheme(window(), m_model->getThemeMode());
}


void MainWindow::onButtonFileDropped(const QList<QUrl>& urls)
{
	int buttonId = sender()->property("buttonId").toInt();
	int buttonNr = 0;

	for (int i = 0; i < urls.size(); i++)
	{
		if (buttonNr == 1)
		{
			QMessageBox msgbox(
				QMessageBox::Icon::Question, L("Fill buttons?"),
				L("You dropped multiple files. Consecutively apply them to the buttons following the one you dropped "
				"your files on?"),
				QMessageBox::Yes | QMessageBox::No, this
			);
			if (msgbox.exec() == QMessageBox::No)
				break;
		}

		// Link dragged from the YouTube window or a web browser
		if (!urls[i].isLocalFile() && !YouTube::videoId(urls[i].toString()).isEmpty())
		{
			if (YouTubeManager* yt = YouTubeManager::instance())
			{
				yt->saveUrlToButton(urls[i].toString(), buttonId + buttonNr);
				++buttonNr;
			}
			continue;
		}

		if (urls[i].isLocalFile())
		{
			QFileInfo info(urls[i].toLocalFile());
			if (info.isFile())
			{
				setButtonFile(buttonId + buttonNr, urls[i].toLocalFile(), buttonNr == 0);
				++buttonNr;
			}
			else if (buttonNr == 0)
			{
				QMessageBox msgBox(
					QMessageBox::Icon::Critical, L("Unsupported drop type"), L("Some things could not be dropped here :("),
					QMessageBox::Ok, this
				);
				msgBox.exec();
			}
		}
		else if (buttonNr == 0)
		{
			QMessageBox msgBox(
				QMessageBox::Icon::Critical, L("Unsupported link"),
				L("Only files and YouTube links can be dropped here.\n\n") + urls[i].toString(), QMessageBox::Ok, this
			);
			msgBox.exec();
		}
	}
}


void MainWindow::setButtonFile(size_t buttonId, const QString& fn, bool askForDisablingCrop)
{
	const SoundInfo* info = m_model->getSoundInfo(buttonId);
	if (askForDisablingCrop && info && info->cropEnabled && info->filename != fn)
	{
		QMessageBox mb(
			QMessageBox::Question, L("Keep crop settings?"),
			L("You selected a new file for a button that has 'crop sound' enabled."), QMessageBox::NoButton, this
		);
		QPushButton* btnDisable = mb.addButton(L("Disable cropping (recommended)"), QMessageBox::YesRole);
		QPushButton* btnKeep = mb.addButton(L("Keep old crop settings"), QMessageBox::NoRole);
		mb.setDefaultButton(btnDisable);
		mb.exec();
		if (mb.clickedButton() != btnKeep)
		{
			SoundInfo newInfo(*info);
			newInfo.cropEnabled = false;
			m_model->setSoundInfo(buttonId, newInfo);
		}
	}
	m_model->setFileName(buttonId, fn);
}


void MainWindow::onButtonPausePressed()
{
	sb_pauseButtonPressed();
}


void MainWindow::onButtonDroppedOnButton(SoundButton* button)
{
	SoundButton* btn0 = button;
	SoundButton* btn1 = qobject_cast<SoundButton*>(sender());
	int bid0 = btn0->property("buttonId").toInt();
	int bid1 = btn1->property("buttonId").toInt();
	const SoundInfo* info0 = m_model->getSoundInfo(bid0);
	const SoundInfo* info1 = m_model->getSoundInfo(bid1);

	// Copy sound info
	SoundInfo infoCopy0;
	SoundInfo infoCopy1;
	if (info0)
		infoCopy0 = *info0;
	if (info1)
		infoCopy1 = *info1;

	// And switch em
	m_model->setSoundInfo(bid0, infoCopy1);
	m_model->setSoundInfo(bid1, infoCopy0);

	// Switch button position and then animate the buttons to slide into place
	const int animDuration = 300;
	QPropertyAnimation* anim0 = new QPropertyAnimation(btn0, "pos");
	anim0->setStartValue(btn1->pos());
	anim0->setEndValue(btn0->pos());
	anim0->setDuration(animDuration);

	QPropertyAnimation* anim1 = new QPropertyAnimation(btn1, "pos");
	anim1->setStartValue(btn0->pos());
	anim1->setEndValue(btn1->pos());
	anim1->setDuration(animDuration);

	anim0->start();
	anim1->start();
	btn0->raise();
	btn1->raise();
}


void MainWindow::onFilterEditTextChanged(const QString& text)
{
	QString filter = text.trimmed();
	for (auto& button : m_buttons)
	{
		int buttonId = button->property("buttonId").toInt();
		const SoundInfo* info = m_model->getSoundInfo(buttonId);
		bool hasFile = info && !info->filename.isEmpty();
		QString buttonText = button->text();
		bool pass = filter.length() == 0 || (hasFile && buttonText.contains(filter, Qt::CaseInsensitive));
		button->setVisible(pass);
	}
}


void MainWindow::onVolumeSliderContextMenuLocal(const QPoint& point)
{
	QString hotkeyStringIncr = getShortcutString(HOTKEY_VOLUME_INCREASE);
	QString hotkeyTextIncr =
		L("Set 'increase 20%' hotkey (current: %1)").arg(hotkeyStringIncr.isEmpty() ? L("None") : hotkeyStringIncr);

	QString hotkeyStringDecr = getShortcutString(HOTKEY_VOLUME_DECREASE);
	QString hotkeyTextDecr =
		L("Set 'decrease 20%' hotkey (current: %1)").arg(hotkeyStringDecr.isEmpty() ? L("None") : hotkeyStringDecr);

	QMenu menu;
	QAction* actIncr = menu.addAction(hotkeyTextIncr);
	QAction* actDecr = menu.addAction(hotkeyTextDecr);
	QAction* action = menu.exec(ui->sl_volumeLocal->mapToGlobal(point));
	if (action == actIncr)
		sb_requestHotkeyInput(HOTKEY_VOLUME_INCREASE, this);
	else if (action == actDecr)
		sb_requestHotkeyInput(HOTKEY_VOLUME_DECREASE, this);
}


void MainWindow::onVolumeSliderContextMenuRemote(const QPoint& point)
{
	QString hotkeyStringIncr = getShortcutString(HOTKEY_VOLUME_INCREASE);
	QString hotkeyTextIncr =
		L("Set 'increase 20%' hotkey (current: %1)").arg(hotkeyStringIncr.isEmpty() ? L("None") : hotkeyStringIncr);

	QString hotkeyStringDecr = getShortcutString(HOTKEY_VOLUME_DECREASE);
	QString hotkeyTextDecr =
		L("Set 'decrease 20%' hotkey (current: %1)").arg(hotkeyStringDecr.isEmpty() ? L("None") : hotkeyStringDecr);

	QMenu menu;
	QAction* actIncr = menu.addAction(hotkeyTextIncr);
	QAction* actDecr = menu.addAction(hotkeyTextDecr);
	QAction* action = menu.exec(ui->sl_volumeRemote->mapToGlobal(point));
	if (action == actIncr)
		sb_requestHotkeyInput(HOTKEY_VOLUME_INCREASE, this);
	else if (action == actDecr)
		sb_requestHotkeyInput(HOTKEY_VOLUME_DECREASE, this);
}

void MainWindow::applyTheme(ThemeMode mode)
{
	if (m_nowPlaying)
		m_nowPlaying->setThemeMode(mode);
	if (m_levelMeter)
		m_levelMeter->setThemeMode(mode);
	SoundButton::setRetroStyle(themeIsRetro(mode));
	setStyleSheet(themeStylesheet(mode));
	ui->gridWidget->setStyleSheet(gridStylesheet(mode));
	applyWindowsTitleBarTheme(window(), mode);

	// The button shows the theme it switches to: Retro -> Dark (moon) -> Light (sun) -> Retro (palm)
	const int iconSize = 20;
	ThemeMode next = nextThemeMode(mode);
	if (next == ThemeMode::Dark)
		m_themeButton->setIcon(QIcon(makeMoonPixmap(iconSize, Retro::kLavender)));
	else if (next == ThemeMode::Light)
		m_themeButton->setIcon(QIcon(makeSunPixmap(iconSize, QColor(255, 208, 0))));
	else
		m_themeButton->setIcon(QIcon(Retro::logo(iconSize)));
	m_themeButton->setToolTip(
		QString(L("Theme: %1 - click to switch to %2")).arg(L(themeModeDisplayName(mode)), L(themeModeDisplayName(next)))
	);

	for (size_t i = 0; i < m_buttons.size(); i++)
		updateButtonText((int)i);

	if (!ui->playingIconLabel->isHidden())
		setPlayingLabelIcon(playingIconIndex);
}


void MainWindow::onThemeButtonClicked()
{
	m_model->setThemeMode(nextThemeMode(m_model->getThemeMode()));
}


/* ------------------------------------------------------------------------------------------------------------ */
/* YouTube                                                                                                        */
/* ------------------------------------------------------------------------------------------------------------ */

void MainWindow::openYouTube(int targetButton)
{
	if (!YouTubeManager::instance())
		return;

	// No parent on purpose: a disabled main window (not connected) must not disable the YouTube window
	if (!m_ytBrowser)
	{
		m_ytBrowser = new YouTubeBrowser(m_model, nullptr);
		connect(m_ytBrowser, &YouTubeBrowser::trimRequested, this, [this](int buttonId, QString videoId) {
			m_trimAfterDownload.insert(videoId, buttonId);
		});
	}

	m_ytBrowser->setTargetButton(targetButton);
	m_ytBrowser->showNormal();
	m_ytBrowser->raise();
	m_ytBrowser->activateWindow();
	m_ytBrowser->focusSearch();
}


void MainWindow::pasteYouTubeLink(size_t buttonId)
{
	YouTubeManager* yt = YouTubeManager::instance();
	if (!yt)
		return;

	QString clip = QApplication::clipboard()->text().trimmed();
	QString preset = YouTube::videoId(clip).isEmpty() ? QString() : clip;

	bool ok = false;
	QString link = QInputDialog::getText(
		this, QString(L("YouTube link for button %1")).arg(buttonId + 1), L("Paste a YouTube video link:"),
		QLineEdit::Normal, preset, &ok
	);
	if (!ok || link.trimmed().isEmpty())
		return;

	if (YouTube::videoId(link).isEmpty())
	{
		QMessageBox::warning(this, L("Not a YouTube link"), L("That doesn't look like a YouTube video link."));
		return;
	}
	yt->saveUrlToButton(link.trimmed(), (int)buttonId);
}


void MainWindow::openYouTubeSource(size_t buttonId)
{
	const SoundInfo* info = m_model->getSoundInfo(buttonId);
	if (info && !info->sourceUrl.isEmpty())
		QDesktopServices::openUrl(QUrl(info->sourceUrl));
}


void MainWindow::updateAllButtonTexts()
{
	for (size_t i = 0; i < m_buttons.size(); i++)
		updateButtonText((int)i);
}


void MainWindow::onYouTubeDownloadStarted(QString id, QString title)
{
	Q_UNUSED(id)
	m_ytProgress->setMaximum(100);
	m_ytProgress->setValue(0);
	m_ytProgress->setToolTip(L("Downloading \"%1\" from YouTube").arg(title));
	m_ytProgress->show();
	updateAllButtonTexts();
}


void MainWindow::onYouTubeDownloadProgress(QString id, int percent)
{
	Q_UNUSED(id)
	if (percent >= 0)
	{
		m_ytProgress->setMaximum(100);
		m_ytProgress->setValue(percent);
	}
	else
		m_ytProgress->setMaximum(0);
}


void MainWindow::onYouTubeDownloadFinished(QString id, QString file, QString error)
{
	if (m_trimAfterDownload.contains(id))
	{
		int buttonId = m_trimAfterDownload.take(id);
		if (error.isEmpty() && !file.isEmpty())
		{
			// the save just relinked the button: open its waveform to pick the part that plays
			QTimer::singleShot(0, this, [this, buttonId]() { openAdvanced(size_t(buttonId)); });
		}
	}
	YouTubeManager* yt = YouTubeManager::instance();
	if (!yt || yt->activeDownloads() == 0)
		m_ytProgress->hide();
	updateAllButtonTexts();
}


void MainWindow::onYouTubeStatusMessage(QString text, bool isError)
{
	QString shortText = text.length() > 70 ? text.left(67) + "..." : text;
	ui->labelStatus->setStyleSheet(isError ? "color: #e0453a;" : QString());
	ui->labelStatus->setText(shortText);
	ui->labelStatus->setToolTip(text);
	m_statusResetTimer->start(isError ? 8000 : 4000);
}


void MainWindow::ModelObserver::notify(ConfigModel& model, ConfigModel::notifications_e what, int data)
{
	switch (what)
	{
	case ConfigModel::NOTIFY_SET_ROWS:
		p.ui->sb_rows->setValue(model.getRows());
		p.createButtons();
		break;
	case ConfigModel::NOTIFY_SET_COLS:
		p.ui->sb_cols->setValue(model.getCols());
		p.createButtons();
		break;
	case ConfigModel::NOTIFY_SET_VOLUME_LOCAL:
		if (p.ui->sl_volumeLocal->value() != model.getVolumeLocal())
			p.ui->sl_volumeLocal->setValue(model.getVolumeLocal());
		break;
	case ConfigModel::NOTIFY_SET_VOLUME_REMOTE:
		if (p.ui->sl_volumeRemote->value() != model.getVolumeRemote())
			p.ui->sl_volumeRemote->setValue(model.getVolumeRemote());
		break;
	case ConfigModel::NOTIFY_SET_PLAYBACK_LOCAL:
		if (p.ui->cb_mute_locally->isChecked() != !model.getPlaybackLocal())
			p.ui->cb_mute_locally->setChecked(!model.getPlaybackLocal());
		break;
	case ConfigModel::NOTIFY_SET_SOUND:
		p.updateButtonText(data);
		break;
	case ConfigModel::NOTIFY_SET_MUTE_MYSELF_DURING_PB:
		if (p.ui->cb_mute_myself->isChecked() != model.getMuteMyselfDuringPb())
			p.ui->cb_mute_myself->setChecked(model.getMuteMyselfDuringPb());
		break;
	case ConfigModel::NOTIFY_SET_WINDOW_SIZE:
	{
		QSize s = p.size();
		int w = 0, h = 0;
		model.getWindowSize(&w, &h);
		if (s.width() != w || s.height() != h)
			p.resize(w, h);
	}
	break;
	case ConfigModel::NOTIFY_SET_SHOW_HOTKEYS_ON_BUTTONS:
		if (p.ui->cb_show_hotkeys_on_buttons->isChecked() != model.getShowHotkeysOnButtons())
			p.ui->cb_show_hotkeys_on_buttons->setChecked(model.getShowHotkeysOnButtons());
		for (size_t i = 0; i < p.m_buttons.size(); i++)
			p.updateButtonText(i);
		break;
	case ConfigModel::NOTIFY_SET_HOTKEYS_ENABLED:
		if (p.ui->cb_disable_hotkeys->isChecked() == model.getHotkeysEnabled())
			p.ui->cb_disable_hotkeys->setChecked(!model.getHotkeysEnabled());
		break;
	case ConfigModel::NOTIFY_SET_THEME_MODE:
		p.applyTheme(static_cast<ThemeMode>(data));
		break;
	case ConfigModel::NOTIFY_SET_AUDIO:
		p.updateAudioControls();
		break;
	default:
		break;
	}
}


void MainWindow::buildAudioSection()
{
	QGridLayout* l = new QGridLayout();
	l->setContentsMargins(15, 0, 3, 3);
	l->setHorizontalSpacing(16);
	l->setVerticalSpacing(2);

	m_cbSteady = new QCheckBox(L("Steady volume for listeners (recommended)"));
	m_cbSteady->setToolTip(
		L("Since TeamSpeak 3.5 the listeners' TeamSpeak evens out every voice automatically.\n"
		"A quiet sound gets louder and louder for them, and your next words come out far too loud.\n"
		"With this on, the sound is sent at about the level of your voice, so there is nothing to even out.\n"
		"The \"others\" volume slider then sets the sound relative to your voice.")
	);
	m_cbDucking = new QCheckBox(L("Quieter while I talk"));
	m_cbDucking->setToolTip(L("The sound is turned down while you speak and comes back when you stop"));
	m_slDucking = new QSlider(Qt::Horizontal);
	m_slDucking->setRange(0, 90);
	m_slDucking->setSingleStep(5);
	m_slDucking->setPageStep(10);
	m_slDucking->setMaximumWidth(140);
	m_slDucking->setToolTip(L("How much quieter: further right = quieter while you talk"));
	m_lblDucking = new QLabel();
	m_lblDucking->setMinimumWidth(40);
	m_cbNormalize = new QCheckBox(L("Even out loudness of sounds"));
	m_cbNormalize->setToolTip(
		L("Every sound is measured once in the background and played at a similar loudness.\n"
		"The volume of each button still works on top of that.")
	);
	m_cbFadeOut = new QCheckBox(L("Fade out when stopping"));
	m_cbFadeOut->setToolTip(L("Stop fades the sound out instead of cutting it. Press stop twice to cut right away."));

	QHBoxLayout* duckLine = new QHBoxLayout();
	duckLine->setSpacing(8);
	duckLine->addWidget(m_cbDucking);
	duckLine->addWidget(m_slDucking);
	duckLine->addWidget(m_lblDucking);
	duckLine->addStretch(1);

	l->addWidget(m_cbSteady, 0, 0);
	l->addLayout(duckLine, 1, 0);
	l->addWidget(m_cbNormalize, 0, 1);
	l->addWidget(m_cbFadeOut, 1, 1);
	l->setColumnStretch(2, 1);

	connect(m_cbSteady, &QCheckBox::toggled, this, [this](bool on) { m_model->setSteadyLevel(on); });
	connect(m_cbDucking, &QCheckBox::toggled, this, [this](bool on) { m_model->setDuckingEnabled(on); });
	connect(m_slDucking, &QSlider::valueChanged, this, [this](int v) {
		m_lblDucking->setText(QString("-%1%").arg(v));
		m_model->setDuckingPercent(100 - v);
	});
	connect(m_cbNormalize, &QCheckBox::toggled, this, [this](bool on) { m_model->setNormalizeLoudness(on); });
	connect(m_cbFadeOut, &QCheckBox::toggled, this, [this](bool on) { m_model->setFadeOutMs(on ? 350 : 0); });

	audioSection = new ExpandableSection(L("Audio"), 200, this);
	audioSection->setContentLayout(*l);
	audioSection->setContentsMargins(10, 0, 10, 0);
	QBoxLayout* root = static_cast<QBoxLayout*>(layout());
	root->insertWidget(root->indexOf(settingsSection) + 1, audioSection);
	updateAudioControls();
}


void MainWindow::updateAudioControls()
{
	if (!m_cbSteady)
		return;
	QSignalBlocker b1(m_cbSteady), b2(m_cbDucking), b3(m_slDucking), b4(m_cbNormalize), b5(m_cbFadeOut);
	m_cbSteady->setChecked(m_model->getSteadyLevel());
	m_cbDucking->setChecked(m_model->getDuckingEnabled());
	m_slDucking->setValue(100 - m_model->getDuckingPercent());
	m_slDucking->setEnabled(m_model->getDuckingEnabled());
	m_lblDucking->setText(QString("-%1%").arg(100 - m_model->getDuckingPercent()));
	m_cbNormalize->setChecked(m_model->getNormalizeLoudness());
	m_cbFadeOut->setChecked(m_model->getFadeOutMs() > 0);
}


void MainWindow::buildUpdateBanner()
{
	m_updateBanner = new QFrame(this);
	m_updateBanner->setObjectName("updateBanner");
	m_updateBanner->setStyleSheet(
		"#updateBanner { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 rgba(155,44,255,70), "
		"stop:1 rgba(255,122,24,55)); border: 1px solid rgba(217,70,143,160); border-radius: 10px; }"
		"#updateBanner QLabel { background: transparent; border: none; }"
	);
	QHBoxLayout* row = new QHBoxLayout(m_updateBanner);
	row->setContentsMargins(12, 6, 8, 6);
	row->setSpacing(8);
	m_updateText = new QLabel(m_updateBanner);
	m_updateText->setWordWrap(true);
	m_updateText->setTextFormat(Qt::PlainText);
	m_updPrimary = new QPushButton(m_updateBanner);
	m_updPrimary->setObjectName("accentButton");
	m_updSecondary = new QPushButton(m_updateBanner);
	m_updSecondary->setObjectName("ghostButton");
	m_updClose = new QPushButton(m_updateBanner);
	m_updClose->setObjectName("ghostButton");
	for (QPushButton* b : {m_updPrimary, m_updSecondary, m_updClose})
	{
		b->setCursor(Qt::PointingHandCursor);
		b->setMinimumHeight(26);
	}
	row->addWidget(m_updateText, 1);
	row->addWidget(m_updPrimary);
	row->addWidget(m_updSecondary);
	row->addWidget(m_updClose);
	m_updateBanner->hide();

	QWidget* holder = new QWidget(this);
	QVBoxLayout* hl = new QVBoxLayout(holder);
	hl->setContentsMargins(10, 8, 10, 0);
	hl->addWidget(m_updateBanner);
	holder->setVisible(false);
	static_cast<QBoxLayout*>(layout())->insertWidget(1, holder);
	m_updateHolder = holder;

	UpdateChecker* uc = UpdateChecker::instance();
	if (!uc)
		return;

	connect(uc, &UpdateChecker::updateAvailable, this, [this, uc](UpdateInfo info, bool manual) {
		Q_UNUSED(manual)
		Q_UNUSED(uc)
		m_updState = UpdState::Available;
		showUpdateBanner(
			QString(L("Update available: %1 (you have %2)")).arg(info.tag, UpdateChecker::currentVersion()),
			info.assetUrl.isEmpty() ? QString() : QString(L("Install")), L("What's new"), L("Later")
		);
	});
	connect(uc, &UpdateChecker::upToDate, this, [this](QString version) {
		m_updState = UpdState::Info;
		showUpdateBanner(QString(L("You have the latest version (%1).")).arg(version), QString(), QString(), "OK");
		QTimer::singleShot(8000, this, [this]() {
			if (m_updState == UpdState::Info)
				showUpdateBanner(QString(), QString(), QString(), QString());
		});
	});
	connect(uc, &UpdateChecker::checkFailed, this, [this](QString error, bool manual) {
		if (!manual)
			return; // automatic checks fail silently (offline, rate limit, ...)
		m_updState = UpdState::Info;
		showUpdateBanner(L("Could not check for updates: ") + error, QString(), L("Open releases"), "OK");
	});
	connect(uc, &UpdateChecker::downloadProgress, this, [this, uc](int percent) {
		m_updState = UpdState::Downloading;
		showUpdateBanner(
			QString(L("Downloading %1 ... %2")).arg(uc->available().tag, percent >= 0 ? QString("%1%").arg(percent) : ""),
			QString(), QString(), L("Cancel")
		);
	});
	connect(uc, &UpdateChecker::downloadFailed, this, [this](QString error) {
		m_updState = UpdState::Available;
		showUpdateBanner(L("Update failed: ") + error, L("Try again"), L("What's new"), L("Later"));
	});
	connect(uc, &UpdateChecker::installerReady, this, [this, uc](QString file) {
		m_updFile = file;
		m_updState = UpdState::Ready;
		Q_UNUSED(uc)
		askAndInstallUpdate();
	});

	connect(m_updPrimary, &QPushButton::clicked, this, [this, uc]() {
		if (m_updState == UpdState::Available)
		{
			m_updState = UpdState::Downloading;
			showUpdateBanner(QString(L("Downloading %1 ...")).arg(uc->available().tag), QString(), QString(), L("Cancel"));
			uc->download();
		}
		else if (m_updState == UpdState::Ready)
			askAndInstallUpdate();
	});
	connect(m_updSecondary, &QPushButton::clicked, this, [this, uc]() {
		if (m_updState == UpdState::Ready)
			QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(m_updFile).absolutePath()));
		else if (uc->available().isValid())
			QDesktopServices::openUrl(QUrl(uc->available().pageUrl));
		else
			QDesktopServices::openUrl(QUrl(QString("https://github.com/%1/releases").arg(UpdateChecker::kRepo)));
	});
	connect(m_updClose, &QPushButton::clicked, this, [this, uc]() {
		if (m_updState == UpdState::Downloading)
		{
			uc->cancelDownload();
			return;
		}
		if (m_updState == UpdState::Available)
			uc->skip(uc->available().tag); // remind again only for a newer release
		m_updState = UpdState::Hidden;
		showUpdateBanner(QString(), QString(), QString(), QString());
	});
}


void MainWindow::showUpdateBanner(
	const QString& text, const QString& primary, const QString& secondary, const QString& close
)
{
	bool show = !text.isEmpty();
	m_updateText->setText(text);
	m_updPrimary->setText(primary);
	m_updPrimary->setVisible(!primary.isEmpty());
	m_updSecondary->setText(secondary);
	m_updSecondary->setVisible(!secondary.isEmpty());
	m_updClose->setText(close);
	m_updClose->setVisible(!close.isEmpty());
	m_updateBanner->setVisible(show);
	m_updateHolder->setVisible(show);
}


void MainWindow::buildSpotifyRow()
{
	m_spotifyRow = new QWidget(this);
	QHBoxLayout* row = new QHBoxLayout(m_spotifyRow);
	row->setContentsMargins(22, 2, 22, 2);
	row->setSpacing(10);
	QLabel* label = new QLabel(L("Spotify for the others:"), m_spotifyRow);
	QSlider* slider = new QSlider(Qt::Horizontal, m_spotifyRow);
	slider->setRange(0, 150);
	slider->setSingleStep(5);
	slider->setPageStep(10);
	slider->setValue(m_model->getSpotifyVolume());
	QLabel* value = new QLabel(m_spotifyRow);
	Lang::keep(value);
	value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
	value->setMinimumWidth(value->fontMetrics().horizontalAdvance("150 %") + 4);
	value->setText(QString("%1 %").arg(slider->value()));
	const QString tip = L("How loud the others hear Spotify. 100 % is about as loud as your voice. What you hear yourself is set in Spotify.");
	label->setToolTip(tip);
	slider->setToolTip(tip);
	row->addWidget(label);
	row->addWidget(slider, 1);
	row->addWidget(value);

	QTimer* save = new QTimer(m_spotifyRow); // not at every step while dragging
	save->setSingleShot(true);
	save->setInterval(400);
	connect(save, &QTimer::timeout, this, [this, slider]() { m_model->setSpotifyVolume(slider->value()); });
	connect(slider, &QSlider::valueChanged, this, [value, save](int percent) {
		value->setText(QString("%1 %").arg(percent));
		if (Sampler* sampler = sb_getSampler())
			sampler->live().setVolume(percent);
		save->start();
	});
	SpotifyStream* spotify = SpotifyStream::instance();
	m_spotifyRow->setVisible(spotify && spotify->enabled());
}


void MainWindow::updateSpotifyButton()
{
	SpotifyStream* spotify = SpotifyStream::instance();
	if (!m_spotifyButton || !spotify)
		return;
	const bool on = spotify->enabled();
	m_spotifyButton->setChecked(on);
	if (m_spotifyRow)
		m_spotifyRow->setVisible(on);
	m_spotifyButton->setIcon(QIcon(Retro::checkIcon(16, on)));
	m_spotifyButton->setToolTip(
		L("Sends the music from your Spotify app to the channel while this is ticked. Your microphone only opens when you talk.")
	);
}


void MainWindow::askAndInstallUpdate()
{
	UpdateChecker* uc = UpdateChecker::instance();
	if (!uc)
		return;
	const QString tag = uc->available().tag;

#ifdef _WIN32
	QString text = QString(L("TeamSpeak has to be closed to install %1, because the soundboard is in use while it runs.")).arg(tag);
	text += "\n\n" + QString(L("You will be disconnected from the server. The installer opens as soon as TeamSpeak is closed."));
	if (InstallAfterExit::otherTeamSpeakClients() > 0)
		text += "\n\n" + QString(L("Another TeamSpeak is running too. Please close that one yourself before you install."));
	text += "\n\n" + QString(L("Close TeamSpeak now and install?"));

	QMessageBox box(QMessageBox::Question, L("Install update"), text, QMessageBox::NoButton, this);
	QPushButton* yes = box.addButton(L("Yes"), QMessageBox::YesRole);
	QPushButton* no = box.addButton(L("No"), QMessageBox::NoRole);
	box.setDefaultButton(yes);
	box.setEscapeButton(no);
	box.exec();
	if (box.clickedButton() != yes)
	{
		showUpdateBanner(
			QString(L("%1 is downloaded and can be installed whenever you like.")).arg(tag), L("Install"), L("Show file"),
			L("Close")
		);
		return;
	}

	const int timeoutSeconds = 60;
	if (InstallAfterExit::schedule(m_updFile, timeoutSeconds))
	{
		showUpdateBanner(L("Closing TeamSpeak, the installer opens right after ..."), QString(), QString(), QString());
		// still here after that time: TeamSpeak didn't close, the waiting helper has given up too
		QTimer::singleShot((timeoutSeconds + 1) * 1000, this, [this]() {
			showUpdateBanner(
				L("TeamSpeak was not closed. Try again, or close it and double-click the file."), L("Install"),
				L("Show file"), L("Close")
			);
		});
		m_model->writeConfig();
		InstallAfterExit::quitTeamSpeak();
		return;
	}
	showUpdateBanner(
		L("Could not prepare the installation. Close TeamSpeak and double-click the file."), L("Try again"), L("Show file"),
		L("Close")
	);
#else
	const bool ok = uc->runInstaller(m_updFile);
	showUpdateBanner(
		ok ? QString(L("The installer for %1 is open. Restart TeamSpeak afterwards.")).arg(tag)
		   : QString(L("Downloaded %1, but it could not be opened. Double-click the file to install.")).arg(tag),
		L("Open installer"), L("Show file"), L("Close")
	);
#endif
}
