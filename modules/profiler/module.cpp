#include <atomic>
#include <chrono>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#ifdef _WIN32
# define WIN32_LEAN_AND_MEAN
# include <windows.h>
# include <process.h>
#else
# include <pthread.h>
# include <unistd.h>
#endif
#include "amxxmodule.h"
#include "Trace.h"

namespace {
using namespace amxxprof;

Capture active, queued;
enum State { Empty, Ready, Stop };
std::atomic<int> state{Empty};
bool worker_started;
uint64_t threshold_us;
char path[1024];
Unsubscribe unsubscribe;
#ifdef _WIN32
HANDLE worker;
#else
pthread_t worker;
#endif

bool save(const Capture& capture)
{
	char temp[sizeof(path) + 32];
#ifdef _WIN32
	// The output directory ACL must restrict who can read traces.
	snprintf(temp, sizeof(temp), "%s.tmp.%lu", path,
	         static_cast<unsigned long>(GetCurrentProcessId()));
	FILE* file = fopen(temp, "wbx");
#else
	snprintf(temp, sizeof(temp), "%s.tmp.XXXXXX", path);
	const int fd = mkstemp(temp);
	if (fd == -1)
		return false;
	FILE* file = fdopen(fd, "wb");
	if (!file)
	{
		close(fd);
		remove(temp);
	}
#endif
	if (!file)
		return false;
	const bool ok = capture.write(file);
	const bool closed = fclose(file) == 0;
#ifdef _WIN32
	if (ok && closed && MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING))
#else
	if (ok && closed && rename(temp, path) == 0)
#endif
		return true;
	remove(temp);
	return false;
}

#ifdef _WIN32
unsigned __stdcall run(void*)
#else
void* run(void*)
#endif
{
	for (;;)
	{
		const auto status = state.load(std::memory_order_acquire);
		if (status == Stop)
			return 0;
		if (status == Ready)
		{
			if (!save(queued))
				fprintf(stderr, "[PROFILER] Cannot write slow-frame trace\n");
			state.store(Empty, std::memory_order_release);
		}
#ifdef _WIN32
		Sleep(20);
#else
		usleep(20000);
#endif
	}
}

void boundary(uint64_t now)
{
	if (active.start && now - active.start >= threshold_us &&
	    state.load(std::memory_order_acquire) == Empty)
	{
		active.finish = now;
		active.unix_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::system_clock::now().time_since_epoch()).count();
		queued.start = active.start;
		queued.finish = active.finish;
		queued.unix_ms = active.unix_ms;
		queued.count = active.count;
		queued.omitted = active.omitted;
		memcpy(queued.spans, active.spans, active.count * sizeof(Span));
		state.store(Ready, std::memory_order_release);
	}
	active.reset(now);
}

void reset()
{
	active.reset(0);
}

uint32_t begin(Kind kind, const char* plugin, const char* symbol, int index, uint64_t now)
{
	return active.add(kind, plugin, symbol, index, now);
}

void end(uint32_t token, uint64_t now, int error)
{
	active.close(token, now, error);
}

const Observer observer{boundary, reset, begin, end};

void stopWorker()
{
	if (!worker_started)
		return;
	// Do not overwrite Ready while the worker may still be using it.
	while (state.load(std::memory_order_acquire) == Ready)
	{
#ifdef _WIN32
		Sleep(1);
#else
		usleep(1000);
#endif
	}
	state.store(Stop, std::memory_order_release);
#ifdef _WIN32
	WaitForSingleObject(worker, INFINITE);
	CloseHandle(worker);
#else
	pthread_join(worker, nullptr);
#endif
	worker_started = false;
}
}

void OnAmxxAttach()
{
	const char* configured = getenv("AMXX_PROFILER_SLOW_MS");
	if (!configured || !*configured)
		return;
	char* tail;
	errno = 0;
	const long limit = strtol(configured, &tail, 10);
	if (errno || *tail || limit < 1 || limit > 60000)
	{
		MF_Log("AMXX_PROFILER_SLOW_MS must be between 1 and 60000");
		return;
	}

	const auto subscribe = reinterpret_cast<Subscribe>(MF_RequestFunction(kSubscribe));
	unsubscribe = reinterpret_cast<Unsubscribe>(MF_RequestFunction(kUnsubscribe));
	if (!subscribe || !unsubscribe)
	{
		MF_Log("This AMXX core does not provide ExecutionProfiler V1; disabled");
		return;
	}
	const char* output = getenv("AMXX_PROFILER_TRACE");
	if (!output || !*output || strlen(output) >= sizeof(path))
	{
		MF_Log("Set AMXX_PROFILER_TRACE to an output file in a private local directory");
		return;
	}
	strcpy(path, output);
	threshold_us = static_cast<uint64_t>(limit) * 1000;
	state.store(Empty, std::memory_order_relaxed);
#ifdef _WIN32
	worker = reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 0, run, nullptr, 0, nullptr));
	worker_started = worker != nullptr;
#else
	worker_started = pthread_create(&worker, nullptr, run, nullptr) == 0;
#endif
	if (!worker_started)
	{
		MF_Log("Cannot start the trace writer; disabled");
		return;
	}
	if (!subscribe(&observer))
	{
		MF_Log("Could not register the profiler observer; disabled");
		stopWorker();
		return;
	}
	MF_Log("Profiling StartFrame intervals of at least %ld ms", limit);
}

void OnAmxxDetach()
{
	if (unsubscribe)
		unsubscribe(&observer);
	stopWorker();
}
