// src/NowPlayingBar.h
//----------------------------------
// Retro Soundboard
// Shows what is playing: title, progress (click or drag to jump), time, loop toggle and the queue.
//----------------------------------

#pragma once

#include <QWidget>
#include "Theme.h"

class Sampler;
class QTimer;
class QToolButton;

class NowPlayingBar : public QWidget
{
	Q_OBJECT

  public:
	explicit NowPlayingBar(Sampler* sampler, QWidget* parent = nullptr);
	void setThemeMode(ThemeMode mode);

	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;

  protected:
	void paintEvent(QPaintEvent* evt) override;
	void mousePressEvent(QMouseEvent* evt) override;
	void mouseMoveEvent(QMouseEvent* evt) override;
	void mouseReleaseEvent(QMouseEvent* evt) override;
	void resizeEvent(QResizeEvent* evt) override;

  private:
	void poll();
	void updateButtons();
	QRectF trackRect() const;
	double positionAt(int x) const;

	Sampler* m_sampler;
	QTimer* m_timer;
	QToolButton* m_loopButton;
	QToolButton* m_clearQueueButton;
	ThemeMode m_mode = ThemeMode::Retro;

	QString m_title;
	QString m_next;
	QString m_streamText;
	int m_queueSize = 0;
	double m_pos = 0.0;
	double m_dur = 0.0;
	bool m_paused = false;
	bool m_preview = false;
	bool m_stream = false; // no sound, but Spotify is switched on
	bool m_streamSending = false;
	bool m_dragging = false;
	double m_dragPos = 0.0;
};
