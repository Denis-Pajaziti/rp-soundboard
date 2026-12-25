// src/SoundView.h
//----------------------------------
// RP Soundboard Source Code
// Copyright (c) 2015 Marius Graefe
// All rights reserved
// Contact: rp_soundboard@mgraefe.de
//----------------------------------
// Retro Soundboard: interactive waveform - drag the start/end markers to trim, playhead while previewing

#pragma once

#include <QWidget>
#include <QPainterPath>
#include <memory>

#include "SoundInfo.h"

class QTimer;

class SoundView : public QWidget
{
	Q_OBJECT

  public:
	SoundView(QWidget* parent = nullptr);
	void setSound(const SoundInfo& sound);

	/** Playhead in seconds from the start of the file, < 0 hides it */
	void setPlayhead(double seconds);

	QSize sizeHint() const override;

  signals:
	/** The user dragged a marker. Times in seconds from the start of the file. */
	void cropDragged(double startSeconds, double endSeconds);

  protected:
	void paintEvent(QPaintEvent* evt) override;
	void resizeEvent(QResizeEvent* evt) override;
	void mousePressEvent(QMouseEvent* evt) override;
	void mouseMoveEvent(QMouseEvent* evt) override;
	void mouseReleaseEvent(QMouseEvent* evt) override;

  private slots:
	void onTimer();

  private:
	enum Handle
	{
		NoHandle,
		StartHandle,
		EndHandle
	};

	void drawWaves(QPainter* painter);
	void preparePaths();
	QRectF waveRect() const;
	double songLength() const;
	double timeAt(double x) const;
	double xAt(double seconds) const;
	Handle handleAt(const QPoint& pos) const;
	void currentCrop(double* start, double* end) const;

  private:
	SoundInfo m_soundInfo;
	QTimer* m_timer;
	size_t m_drawnBins;
	QPainterPath m_path[2];

	Handle m_drag = NoHandle;
	double m_dragStart = 0.0;
	double m_dragEnd = 0.0;
	double m_playhead = -1.0;
};
