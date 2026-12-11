#pragma once

#include <QPushButton>
#include <QList>
#include <QUrl>

class ConfigModel;

class SoundButton : public QPushButton
{
	Q_OBJECT

  public:
	SoundButton(QWidget* parent);
	virtual ~SoundButton();

	virtual void dragEnterEvent(QDragEnterEvent* evt) override;
	virtual void dragMoveEvent(QDragMoveEvent* evt) override;
	virtual void dragLeaveEvent(QDragLeaveEvent* evt) override;
	virtual void dropEvent(QDropEvent* evt) override;
	virtual void mousePressEvent(QMouseEvent* evt) override;
	virtual void mouseReleaseEvent(QMouseEvent* evt) override;
	virtual void mouseMoveEvent(QMouseEvent* evt) override;

	void setBackgroundColor(const QColor& color);

	enum class Source
	{
		File,
		YouTube, // file comes from YouTube but is not downloaded yet
		Downloading,
	};

	/** Text and state shown on the button. title is plain text (no mnemonic escaping). */
	void setContent(const QString& title, bool empty, Source source, const QString& hotkey);

	/** Retro theme: the buttons paint themselves as neon cards instead of using the style sheet */
	static void setRetroStyle(bool retro);
	static bool retroStyle();

  protected:
	void paintEvent(QPaintEvent* evt) override;

  signals:
	void fileDropped(const QList<QUrl>&);
	void buttonDropped(SoundButton* button);

  private:
	void applyBackgroundColor(const QColor& color);

	bool pressing;
	bool dragging;
	QPoint dragStart;
	QColor backgroundColor;
	QString m_title;
	QString m_hotkey;
	bool m_empty = true;
	Source m_source = Source::File;
	bool m_dragOver = false;

	static bool s_retro;
};
