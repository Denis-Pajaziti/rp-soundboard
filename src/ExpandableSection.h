#pragma once
#include <QFrame>
#include <QGridLayout>
#include <QParallelAnimationGroup>
#include <QScrollArea>
#include <QToolButton>
#include <QWidget>

class ExpandableSection : public QWidget
{
	Q_OBJECT
  public:
	explicit ExpandableSection(const QString& title = "", int animationDuration = 300, QWidget* parent = 0);
	void setContentLayout(QLayout& contentLayout);

  public slots:
	void setExpanded(bool expanded);

  protected:
	bool eventFilter(QObject* watched, QEvent* event) override;

  private:
	/** Measures the content again: buttons may be added later, texts change with the language */
	void updateHeights();

	QGridLayout mainLayout;
	QToolButton toggleButton;
	QFrame headerLine;
	QParallelAnimationGroup toggleAnimation;
	QScrollArea contentArea;
	int animationDuration = 300;
};
