// src/About.cpp
//----------------------------------
// RP Soundboard Source Code
// Copyright (c) 2015 Marius Graefe
// All rights reserved
// Contact: rp_soundboard@mgraefe.de
//----------------------------------


#include "About.h"
#include "Lang.h"
#include "buildinfo.h"

// Import from ffmpeg
extern "C" const char* av_version_info();


AboutQt::AboutQt(QWidget* parent) :
	QWidget(parent, Qt::Window | Qt::WindowTitleHint /*| Qt::CustomizeWindowHint*/ | Qt::WindowCloseButtonHint),
	ui(new Ui::AboutQt)
{
	const char* ffmpeg_version = av_version_info();
	ui->setupUi(this);
	ui->l_version->setText(
		QString(buildinfo_getPluginVersion()) + L("\nBuild on ") + buildinfo_getBuildDate() + " " +
		buildinfo_getBuildTime() + L("\nFFmpeg Version: ") + (ffmpeg_version ? ffmpeg_version : "unknown") +
		L("\nLinked against Qt ") + QT_VERSION_STR
	);
	setFixedSize(size());

	Lang::track(this); // translate texts from the .ui file, and again when the language changes
}


AboutQt::~AboutQt()
{
	delete ui;
}
