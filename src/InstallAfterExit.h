// src/InstallAfterExit.h
// Retro Soundboard: the plugin can't be replaced while TeamSpeak has it loaded

#pragma once

#include <QString>

namespace InstallAfterExit
{
/** Starts a small background process that waits until this program has ended (at most timeoutSeconds) and then
 *  opens the file. Returns false if that is not possible. */
bool schedule(const QString& file, int timeoutSeconds);

/** Ends TeamSpeak like its own menu entry "Quit" does */
void quitTeamSpeak();

/** Number of other running TeamSpeak clients, they block the installation too */
int otherTeamSpeakClients();
} // namespace InstallAfterExit
