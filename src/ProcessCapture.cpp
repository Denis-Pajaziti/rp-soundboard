// src/ProcessCapture.cpp
// Retro Soundboard: records the sound of one program (and its child processes), Windows 10 2004 or newer

#include "ProcessCapture.h"

ProcessCapture::~ProcessCapture()
{
	stop();
}


void ProcessCapture::stop()
{
	m_stop = true;
	if (m_thread.joinable())
		m_thread.join();
}


void ProcessCapture::start(unsigned long processId, Callback callback)
{
	stop();
	m_callback = std::move(callback);
	m_stop = false;
	m_error = 0;
	m_running = true;
	m_thread = std::thread(&ProcessCapture::run, this, processId);
}


#ifdef _WIN32

#include <windows.h>
#include <objbase.h>
#include <objidl.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <mmreg.h>
#include <tlhelp32.h>

#include <map>
#include <vector>

namespace {

// Same layout as in audioclientactivationparams.h, which older Windows SDKs don't have
struct LoopbackParams
{
	int activationType; // 1 = process loopback
	DWORD targetProcessId;
	int loopbackMode; // 0 = this process and its children
};

const wchar_t* const kLoopbackDevice = L"VAD\\Process_Loopback";

typedef HRESULT(STDAPICALLTYPE* ActivateFn)(
	LPCWSTR, REFIID, PROPVARIANT*, IActivateAudioInterfaceCompletionHandler*, IActivateAudioInterfaceAsyncOperation**
);

// Windows calls this on one of its own threads, so it has to be agile and live as long as it is referenced
class ActivateHandler : public IActivateAudioInterfaceCompletionHandler, public IAgileObject
{
  public:
	ActivateHandler() : m_event(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {}

	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override
	{
		if (iid == __uuidof(IUnknown) || iid == __uuidof(IActivateAudioInterfaceCompletionHandler))
			*out = static_cast<IActivateAudioInterfaceCompletionHandler*>(this);
		else if (iid == __uuidof(IAgileObject))
			*out = static_cast<IAgileObject*>(this);
		else
		{
			*out = nullptr;
			return E_NOINTERFACE;
		}
		AddRef();
		return S_OK;
	}
	ULONG STDMETHODCALLTYPE AddRef() override
	{
		return ++m_refs;
	}
	ULONG STDMETHODCALLTYPE Release() override
	{
		ULONG refs = --m_refs;
		if (refs == 0)
			delete this;
		return refs;
	}
	HRESULT STDMETHODCALLTYPE ActivateCompleted(IActivateAudioInterfaceAsyncOperation*) override
	{
		SetEvent(m_event);
		return S_OK;
	}
	bool wait(DWORD ms)
	{
		return WaitForSingleObject(m_event, ms) == WAIT_OBJECT_0;
	}

  private:
	virtual ~ActivateHandler()
	{
		CloseHandle(m_event);
	}
	std::atomic<ULONG> m_refs{1};
	HANDLE m_event;
};

} // namespace


void ProcessCapture::run(unsigned long processId)
{
	HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	m_error = record(processId);
	if (SUCCEEDED(init))
		CoUninitialize();
	m_running = false;
}


long ProcessCapture::record(unsigned long processId)
{
	// not linked, so the plugin still loads on Windows versions without it
	HMODULE dll = LoadLibraryW(L"Mmdevapi.dll");
	ActivateFn activate = dll ? (ActivateFn)GetProcAddress(dll, "ActivateAudioInterfaceAsync") : nullptr;
	if (!activate)
		return E_NOTIMPL;

	LoopbackParams params = {1, processId, 0};
	PROPVARIANT prop = {};
	prop.vt = VT_BLOB;
	prop.blob.cbSize = sizeof(params);
	prop.blob.pBlobData = (BYTE*)&params;

	ActivateHandler* handler = new ActivateHandler();
	IActivateAudioInterfaceAsyncOperation* op = nullptr;
	IUnknown* unknown = nullptr;
	HRESULT hr = activate(kLoopbackDevice, __uuidof(IAudioClient), &prop, handler, &op);
	if (SUCCEEDED(hr))
	{
		HRESULT result = E_FAIL;
		hr = handler->wait(5000) ? op->GetActivateResult(&result, &unknown) : HRESULT_FROM_WIN32(ERROR_TIMEOUT);
		if (SUCCEEDED(hr))
			hr = result;
	}
	if (op)
		op->Release();
	handler->Release();

	IAudioClient* client = nullptr;
	if (SUCCEEDED(hr))
		hr = unknown->QueryInterface(__uuidof(IAudioClient), (void**)&client);
	if (unknown)
		unknown->Release();
	if (FAILED(hr))
		return hr;

	WAVEFORMATEX format = {};
	format.wFormatTag = WAVE_FORMAT_IEEE_FLOAT; // music can arrive very quiet, 16 bit would turn into noise when amplified
	format.nChannels = 2;
	format.nSamplesPerSec = 48000;
	format.wBitsPerSample = 32;
	format.nBlockAlign = 8;
	format.nAvgBytesPerSec = 48000 * 8;

	HANDLE ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
	HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, processId);
	IAudioCaptureClient* capture = nullptr;
	hr = client->Initialize(
		AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK, 2000000, 0, &format,
		nullptr
	);
	if (SUCCEEDED(hr))
		hr = client->SetEventHandle(ready);
	if (SUCCEEDED(hr))
		hr = client->GetService(__uuidof(IAudioCaptureClient), (void**)&capture);
	if (SUCCEEDED(hr))
		hr = client->Start();

	std::vector<float> silence;
	while (SUCCEEDED(hr) && !m_stop)
	{
		WaitForSingleObject(ready, 100);
		if (process && WaitForSingleObject(process, 0) == WAIT_OBJECT_0)
			break; // the program was closed

		UINT32 packet = 0;
		while (!m_stop && SUCCEEDED(hr = capture->GetNextPacketSize(&packet)) && packet > 0)
		{
			BYTE* data = nullptr;
			UINT32 frames = 0;
			DWORD flags = 0;
			hr = capture->GetBuffer(&data, &frames, &flags, nullptr, nullptr);
			if (FAILED(hr) || hr == AUDCLNT_S_BUFFER_EMPTY)
				break;
			if (flags & AUDCLNT_BUFFERFLAGS_SILENT)
			{
				silence.assign(size_t(frames) * 2, 0.0f);
				m_callback(silence.data(), int(frames));
			}
			else
				m_callback((const float*)data, int(frames));
			capture->ReleaseBuffer(frames);
		}
	}

	client->Stop();
	if (capture)
		capture->Release();
	client->Release();
	if (process)
		CloseHandle(process);
	CloseHandle(ready);
	return FAILED(hr) ? hr : 0;
}


unsigned long ProcessCapture::findProcess(const wchar_t* exeName)
{
	HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (snap == INVALID_HANDLE_VALUE)
		return 0;
	std::map<DWORD, DWORD> found; // id -> parent
	PROCESSENTRY32W entry = {};
	entry.dwSize = sizeof(entry);
	for (BOOL ok = Process32FirstW(snap, &entry); ok; ok = Process32NextW(snap, &entry))
		if (_wcsicmp(entry.szExeFile, exeName) == 0)
			found[entry.th32ProcessID] = entry.th32ParentProcessID;
	CloseHandle(snap);
	for (const auto& p : found)
		if (!found.count(p.second))
			return p.first; // the others are its children and recorded with it
	return 0;
}

#else

void ProcessCapture::run(unsigned long)
{
	m_error = -1; // only available on Windows
	m_running = false;
}


long ProcessCapture::record(unsigned long)
{
	return -1;
}


unsigned long ProcessCapture::findProcess(const wchar_t*)
{
	return 0;
}

#endif
