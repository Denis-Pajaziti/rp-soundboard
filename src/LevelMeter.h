// src/LevelMeter.h
// Retro Soundboard: shows how loud voice, sounds and Spotify together go out to the others

#pragma once

#include <QElapsedTimer>
#include <QVector>
#include <QWidget>

#include "Theme.h"

class QTimer;
class Sampler;

class LevelMeter : public QWidget
{
	Q_OBJECT

  public:
	explicit LevelMeter(Sampler* sampler, QWidget* parent = nullptr);
	void setThemeMode(ThemeMode mode);

	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;

	/** Average level of about the last second, dB below full scale */
	float averageDb() const
	{
		return m_averageDb;
	}
	bool clipping() const;

  protected:
	void paintEvent(QPaintEvent* evt) override;
	void showEvent(QShowEvent* evt) override;
	void hideEvent(QHideEvent* evt) override;

  private:
	struct Column
	{
		float peakDb = -100.0f;
		bool clipped = false;
		bool sent = false;
	};
	void poll();

	Sampler* m_sampler;
	QTimer* m_timer;
	QElapsedTimer m_clock;
	ThemeMode m_mode = ThemeMode::Retro;
	QVector<Column> m_history; // newest last
	Column m_column;
	int m_columnBlocks = 0;
	double m_averageMs = 0.0;
	float m_averageDb = -100.0f;
	float m_barDb = -100.0f;
	float m_holdDb = -100.0f;
	qint64 m_holdMs = 0;
	qint64 m_clipMs = -100000;
	qint64 m_dataMs = -100000;
	qint64 m_sentMs = -100000;
};
