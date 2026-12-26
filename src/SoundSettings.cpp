// src/SoundSettings.cpp
//----------------------------------
// RP Soundboard Source Code
// Copyright (c) 2015 Marius Graefe
// All rights reserved
// Contact: rp_soundboard@mgraefe.de
//----------------------------------


#include "ui_SoundSettings.h"
#include "Lang.h"
#include "SoundSettings.h"
#include "ConfigModel.h"
#include "main.h"
#include "samples.h"
#include "SoundView.h"
#include <QFileDialog>
#include <QPainter>
#include <QFileInfo>
#include "MainWindow.h"
#include <QColorDialog>
#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSpinBox>


SoundSettingsQt::SoundSettingsQt(const SoundInfo& soundInfo, size_t buttonId, QWidget* parent /*= 0*/) :
	QDialog(parent),
	ui(new Ui::SoundSettingsQt),
	m_soundInfo(soundInfo),
	m_buttonId(buttonId),
	m_iconPlay(":/icon/img/playarrow_32.png"),
	m_iconStop(":/icon/img/stoparrow_32.png")
{
	m_soundview = new SoundView(this);
	m_soundview->setObjectName(QStringLiteral("soundview"));
	m_soundview->setSizePolicy(QSizePolicy(QSizePolicy::Preferred, QSizePolicy::MinimumExpanding));
	m_soundview->setMinimumSize(QSize(0, 30));

	ui->setupUi(this);

	// loop + fade in, below the button color
	m_loopCheck = new QCheckBox(L("Loop (repeat until stopped)"), this);
	m_fadeInSpin = new QSpinBox(this);
	m_fadeInSpin->setRange(0, 10000);
	m_fadeInSpin->setSingleStep(100);
	m_fadeInSpin->setSuffix(L(" ms"));
	m_fadeInSpin->setSpecialValueText("off");
	QHBoxLayout* extra = new QHBoxLayout();
	extra->addWidget(m_loopCheck);
	extra->addSpacing(20);
	extra->addWidget(new QLabel(L("Fade in:"), this));
	extra->addWidget(m_fadeInSpin);
	extra->addStretch(1);
	static_cast<QVBoxLayout*>(ui->groupBox_2->layout())->addLayout(extra);

	// trimming happens in the waveform now, the numbers still work and can be long
	ui->startSoundValueSpin->setMaximum(36000000);
	ui->stopSoundValueSpin->setMaximum(36000000);
	connect(m_soundview, &SoundView::cropDragged, this, &SoundSettingsQt::onCropDragged);
	ui->startSoundUnitCombo->addItem(L("milliseconds"));
	ui->startSoundUnitCombo->addItem(L("seconds"));
	ui->stopSoundUnitCombo->addItem(L("milliseconds"));
	ui->stopSoundUnitCombo->addItem(L("seconds"));
	ui->stopSoundAtAfterCombo->addItem(L("after"));
	ui->stopSoundAtAfterCombo->addItem(L("at"));
	connect(ui->soundVolumeSlider, SIGNAL(valueChanged(int)), this, SLOT(onVolumeChanged(int)));
	connect(ui->filenameBrowseButton, SIGNAL(released()), this, SLOT(onBrowsePressed()));
	connect(ui->previewSoundButton, SIGNAL(released()), this, SLOT(onPreviewPressed()));
	connect(ui->hotkeyChangeButton, SIGNAL(clicked()), this, SLOT(onHotkeyChangePressed()));
	connect(ui->colorCheckBox, SIGNAL(clicked()), this, SLOT(onColorEnabledPressed()));
	connect(ui->colorButton, SIGNAL(clicked()), this, SLOT(onChooseColorPressed()));
	connect(parent, SIGNAL(hotkeyRecordedEvent(QString, QString)), this, SLOT(updateHotkeyText()));
	connect(ui->startSoundUnitCombo, SIGNAL(currentIndexChanged(int)), this, SLOT(updateSoundView()));
	connect(ui->stopSoundUnitCombo, SIGNAL(currentIndexChanged(int)), this, SLOT(updateSoundView()));
	connect(ui->stopSoundAtAfterCombo, SIGNAL(currentIndexChanged(int)), this, SLOT(updateSoundView()));
	connect(ui->startSoundValueSpin, SIGNAL(valueChanged(int)), this, SLOT(updateSoundView()));
	connect(ui->stopSoundValueSpin, SIGNAL(valueChanged(int)), this, SLOT(updateSoundView()));
	connect(ui->groupCrop, SIGNAL(clicked(bool)), this, SLOT(updateSoundView()));
	initGui(m_soundInfo);

	m_timer = new QTimer(this);
	connect(m_timer, SIGNAL(timeout()), this, SLOT(onTimer()));

	ui->groupCrop->layout()->addWidget(m_soundview);

	Lang::track(this); // translate texts from the .ui file, and again when the language changes
}


void SoundSettingsQt::initGui(const SoundInfo& sound)
{
	ui->filenameEdit->setText(sound.filename);
	ui->customTextEdit->setPlaceholderText(QFileInfo(sound.filename).baseName());
	ui->customTextEdit->setText(sound.customText);
	ui->soundVolumeSlider->setValue(sound.volume);
	ui->groupCrop->setChecked(sound.cropEnabled);
	ui->startSoundValueSpin->setValue(sound.cropStartValue);
	ui->startSoundUnitCombo->setCurrentIndex(sound.cropStartUnit);
	ui->stopSoundAtAfterCombo->setCurrentIndex(sound.cropStopAfterAt);
	ui->stopSoundValueSpin->setValue(sound.cropStopValue);
	ui->stopSoundUnitCombo->setCurrentIndex(sound.cropStopUnit);
	ui->colorCheckBox->setChecked(sound.customColorEnabled());
	ui->colorButton->setEnabled(sound.customColorEnabled());
	ui->colorButton->setStyleSheet(QString("background-color: %1").arg(sound.customColor.name()));
	this->customColor = sound.customColor;

	updateHotkeyText();

	m_loopCheck->setChecked(sound.loop);
	m_fadeInSpin->setValue(sound.fadeInMs);

	m_soundview->setSound(sound);
}


void SoundSettingsQt::fillFromGui(SoundInfo& sound)
{
	if (sound.filename != ui->filenameEdit->text())
		sound.sourceUrl.clear(); // a different file was chosen, it no longer comes from YouTube
	sound.filename = ui->filenameEdit->text();
	sound.customText = ui->customTextEdit->text();
	sound.volume = ui->soundVolumeSlider->value();
	sound.cropEnabled = ui->groupCrop->isChecked();
	sound.cropStartValue = ui->startSoundValueSpin->value();
	sound.cropStartUnit = ui->startSoundUnitCombo->currentIndex();
	sound.cropStopAfterAt = ui->stopSoundAtAfterCombo->currentIndex();
	sound.cropStopValue = ui->stopSoundValueSpin->value();
	sound.cropStopUnit = ui->stopSoundUnitCombo->currentIndex();
	sound.customColor = this->customColor;
	sound.loop = m_loopCheck->isChecked();
	sound.fadeInMs = m_fadeInSpin->value();
}

SoundSettingsQt::~SoundSettingsQt()
{
	delete ui;
}


void SoundSettingsQt::done(int r)
{
	Sampler* sampler = sb_getSampler();
	if (sampler->getState() == Sampler::ePLAYING_PREVIEW)
		sampler->stopPlayback();
	fillFromGui(m_soundInfo);
	QDialog::done(r);
}


void SoundSettingsQt::onVolumeChanged(int value)
{
	ui->soundVolumeDbLabel->setText(QString(L("%1%2 dB")).arg(value > 0 ? "+" : "", QString::number(value)));
}


void SoundSettingsQt::onBrowsePressed()
{
	QString filePath = ui->filenameEdit->text();
	QString fn = QFileDialog::getOpenFileName(this, L("Choose File"), filePath, L("Files (*.*)"));
	if (!fn.isNull())
	{
		ui->filenameEdit->setText(fn);
		ui->customTextEdit->setPlaceholderText(QFileInfo(fn).baseName());

		SoundInfo info;
		fillFromGui(info);
		m_soundview->setSound(info);
	}
}


void SoundSettingsQt::onPreviewPressed()
{
	Sampler* sampler = sb_getSampler();
	if (sampler->getState() != Sampler::ePLAYING_PREVIEW)
	{
		SoundInfo sound;
		fillFromGui(sound);
		if (sampler->playPreview(sound, sb_loudnessGain(sound)))
		{
			ui->previewSoundButton->setIcon(m_iconStop);
			m_timer->start(50);
		}
	}
	else
	{
		sampler->stopPlayback();
		ui->previewSoundButton->setIcon(m_iconPlay);
	}
}


void SoundSettingsQt::onTimer()
{
	Sampler* sampler = sb_getSampler();
	if (sampler->getState() != Sampler::ePLAYING_PREVIEW)
	{
		ui->previewSoundButton->setIcon(m_iconPlay);
		m_timer->stop();
		m_soundview->setPlayhead(-1.0);
	}
	else
		m_soundview->setPlayhead(sampler->currentSound().getStartTime() + sampler->position());
}


void SoundSettingsQt::onCropDragged(double startSeconds, double endSeconds)
{
	// store in milliseconds, "stop at" = absolute end time
	ui->groupCrop->setChecked(true);
	ui->startSoundUnitCombo->setCurrentIndex(0);
	ui->stopSoundUnitCombo->setCurrentIndex(0);
	ui->stopSoundAtAfterCombo->setCurrentIndex(1);
	ui->startSoundValueSpin->setValue(int(startSeconds * 1000.0 + 0.5));
	ui->stopSoundValueSpin->setValue(int(endSeconds * 1000.0 + 0.5));
	updateSoundView();
}


void SoundSettingsQt::onHotkeyChangePressed()
{
	MainWindow::openHotkeySetDialog(m_buttonId, this);
}


void SoundSettingsQt::updateHotkeyText()
{
	QString hotkeyText = MainWindow::getShortcutString(m_buttonId);
	ui->hotkeyCurrentLabel->setText(
		L("Current hotkey: %1").arg(hotkeyText.isEmpty() ? L("None") : hotkeyText)
	);
}


void SoundSettingsQt::onColorEnabledPressed()
{
	customColor.setAlpha(ui->colorCheckBox->isChecked() ? 255 : 0);
	ui->colorButton->setEnabled(ui->colorCheckBox->isChecked());
}


void SoundSettingsQt::onChooseColorPressed()
{
	int alpha = customColor.alpha();
	customColor = QColorDialog::getColor(customColor, this, L("Custom button color"));
	customColor.setAlpha(alpha);
	ui->colorButton->setStyleSheet(QString("background-color: %1").arg(customColor.name()));
}


void SoundSettingsQt::updateSoundView()
{
	SoundInfo info;
	fillFromGui(info);
	m_soundview->setSound(info);
	m_soundview->update();
}
