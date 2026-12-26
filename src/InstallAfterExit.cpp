// src/InstallAfterExit.cpp
// Retro Soundboard: the plugin can't be replaced while TeamSpeak has it loaded

#include "InstallAfterExit.h"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QKeySequence>
#include <QMetaObject>
#include <QProcess>
#include <QWidget>

#ifdef _WIN32
#include <windows.h>
#include <tlhelp32.h>
#endif


bool InstallAfterExit::schedule(const QString& file, int timeoutSeconds)
{
#ifdef _WIN32
	const QString powershell = QDir(qEnvironmentVariable("SystemRoot", "C:\\Windows"))
								   .filePath("System32/WindowsPowerShell/v1.0/powershell.exe");
	const QString path = QDir::toNativeSeparators(file).replace("'", "''");
	const QString script =
		QString("$p = Get-Process -Id %1 -ErrorAction SilentlyContinue; "
				"if ($p -and -not $p.WaitForExit(%2)) { exit 1 }; "
				"Start-Sleep -Milliseconds 500; " // let Windows release the plugin file
				"Start-Process -FilePath '%3'")
			.arg(QCoreApplication::applicationPid())
			.arg(timeoutSeconds * 1000)
			.arg(path);

	QProcess process;
	process.setProgram(powershell);
	process.setArguments({"-NoProfile", "-NonInteractive", "-Command", script});
	process.setWorkingDirectory(QDir::tempPath()); // don't keep TeamSpeak's folder in use
	process.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* args) {
		args->flags &= ~DWORD(CREATE_NEW_CONSOLE);
		args->flags |= CREATE_NO_WINDOW;
	});
	return process.startDetached();
#else
	Q_UNUSED(file)
	Q_UNUSED(timeoutSeconds)
	return false;
#endif
}


void InstallAfterExit::quitTeamSpeak()
{
	const QWidgetList windows = QApplication::topLevelWidgets();
	for (QWidget* window : windows)
		for (QAction* action : window->findChildren<QAction*>())
			if (action->isEnabled() &&
				(action->menuRole() == QAction::QuitRole || action->shortcut() == QKeySequence("Ctrl+Q")))
			{
				QMetaObject::invokeMethod(action, "trigger", Qt::QueuedConnection);
				return;
			}
	for (QWidget* window : windows)
		if (window->metaObject()->indexOfMethod("onQuit()") >= 0)
		{
			QMetaObject::invokeMethod(window, "onQuit", Qt::QueuedConnection);
			return;
		}
	QMetaObject::invokeMethod(qApp, "quit", Qt::QueuedConnection);
}


int InstallAfterExit::otherTeamSpeakClients()
{
	int count = 0;
#ifdef _WIN32
	HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (snap == INVALID_HANDLE_VALUE)
		return 0;
	PROCESSENTRY32W entry = {};
	entry.dwSize = sizeof(entry);
	for (BOOL ok = Process32FirstW(snap, &entry); ok; ok = Process32NextW(snap, &entry))
		if (entry.th32ProcessID != GetCurrentProcessId() &&
			(_wcsicmp(entry.szExeFile, L"ts3client_win64.exe") == 0 ||
			 _wcsicmp(entry.szExeFile, L"ts3client_win32.exe") == 0))
			count++;
	CloseHandle(snap);
#endif
	return count;
}
