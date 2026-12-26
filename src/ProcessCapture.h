// src/ProcessCapture.h
// Retro Soundboard: records the sound of one program (and its child processes), Windows 10 2004 or newer

#pragma once

#include <atomic>
#include <functional>
#include <thread>

class ProcessCapture
{
  public:
	/** Called on the capture thread: 48 kHz, stereo, interleaved, full scale = 1.0 */
	typedef std::function<void(const float* samples, int frames)> Callback;

	ProcessCapture() = default;
	~ProcessCapture();

	/** Starts recording in the background. Result: see running() / error() */
	void start(unsigned long processId, Callback callback);
	void stop();

	bool running() const
	{
		return m_running;
	}
	/** 0 = no error, otherwise the HRESULT of the last failed start */
	long error() const
	{
		return m_error;
	}

	/** Process id of the oldest process with this exe name whose parent is another program, 0 = not running */
	static unsigned long findProcess(const wchar_t* exeName);

  private:
	void run(unsigned long processId);
	long record(unsigned long processId);

	Callback m_callback;
	std::thread m_thread;
	std::atomic<bool> m_stop{false};
	std::atomic<bool> m_running{false};
	std::atomic<long> m_error{0};
};
