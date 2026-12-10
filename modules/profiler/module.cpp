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
uint64_t threshold_us, watchdog_us;
std::atomic_flag breadcrumb_lock = ATOMIC_FLAG_INIT;
Hang breadcrumb;
uint32_t active_token;
uint32_t parents[kCapacity];
char path[1024], hang_path[sizeof(path) + 10];
Unsubscribe unsubscribe;
#ifdef _WIN32
HANDLE worker;
#else
pthread_t worker;
#endif

template<class Record>
bool save(const char* output, const Record& capture)
{
	char temp[sizeof(hang_path) + 32];
#ifdef _WIN32
	// The output directory ACL must restrict who can read traces.
	snprintf(temp, sizeof(temp), "%s.tmp.%lu", output,
	         static_cast<unsigned long>(GetCurrentProcessId()));
	FILE* file = fopen(temp, "wbx");
#else
	snprintf(temp, sizeof(temp), "%s.tmp.XXXXXX", output);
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
	const bool ok = capture.serialize(file);
	const bool closed = fclose(file) == 0;
#ifdef _WIN32
	if (ok && closed && MoveFileExA(temp, output, MOVEFILE_REPLACE_EXISTING))
#else
	if (ok && closed && rename(temp, output) == 0)
#endif
		return true;
	remove(temp);
	return false;
}

uint64_t wallTime()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::system_clock::now().time_since_epoch()).count();
}

uint64_t steadyTime()
{
	return std::chrono::duration_cast<std::chrono::microseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count();
}

// The writer only copies a snapshot while holding this flag. The game thread
// never waits: a missed update can make the report stale, so it is a breadcrumb,
// not a stack trace or proof of the cause.
void publishBreadcrumb()
{
	if (!watchdog_us || breadcrumb_lock.test_and_set(std::memory_order_acquire))
		return;
	breadcrumb.frame_start = active.start;
	breadcrumb.in_span = active_token != 0;
	if (active_token)
		breadcrumb.span = active.spans[active_token - 1];
	breadcrumb_lock.clear(std::memory_order_release);
}

void checkHeartbeat(uint64_t& reported)
{
	if (!watchdog_us || breadcrumb_lock.test_and_set(std::memory_order_acquire))
		return;
	Hang sample = breadcrumb;
	breadcrumb_lock.clear(std::memory_order_release);
	if (!sample.frame_start || sample.frame_start == reported)
		return;
	sample.detected = steadyTime();
	if (sample.detected < sample.frame_start ||
	    sample.detected - sample.frame_start < watchdog_us)
		return;
	sample.unix_ms = wallTime();
	if (!save(hang_path, sample))
		fprintf(stderr, "[PROFILER] Cannot write heartbeat-timeout breadcrumb\n");
	reported = sample.frame_start;
}

#ifdef _WIN32
unsigned __stdcall run(void*)
#else
void* run(void*)
#endif
{
	uint64_t reported = 0;
	for (;;)
	{
		const auto status = state.load(std::memory_order_acquire);
		if (status == Stop)
			return 0;
		if (status == Ready)
		{
			if (!save(path, queued))
				fprintf(stderr, "[PROFILER] Cannot write slow-frame trace\n");
			state.store(Empty, std::memory_order_release);
		}
		checkHeartbeat(reported);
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
		active.unix_ms = wallTime();
		queued.start = active.start;
		queued.finish = active.finish;
		queued.unix_ms = active.unix_ms;
		queued.count = active.count;
		queued.omitted = active.omitted;
		memcpy(queued.spans, active.spans, active.count * sizeof(Span));
		state.store(Ready, std::memory_order_release);
	}
	active.reset(now);
	active_token = 0;
	publishBreadcrumb();
}

void reset()
{
	active.reset(0);
	active_token = 0;
	publishBreadcrumb();
}

uint32_t begin(Kind kind, const char* plugin, const char* symbol, int index, uint64_t now)
{
	const uint32_t token = active.add(kind, plugin, symbol, index, now);
	if (watchdog_us && token)
	{
		parents[token - 1] = active_token;
		active_token = token;
		publishBreadcrumb();
	}
	return token;
}

void end(uint32_t token, uint64_t now, int error)
{
	active.endSpan(token, now, error);
	if (watchdog_us && token && token == active_token)
	{
		active_token = parents[token - 1];
		publishBreadcrumb();
	}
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
	snprintf(hang_path, sizeof(hang_path), "%s.hang.json", path);
	watchdog_us = 0;
	const char* watchdog = getenv("AMXX_PROFILER_HANG_MS");
	if (watchdog && *watchdog)
	{
		errno = 0;
		const long maxGap = strtol(watchdog, &tail, 10);
		if (errno || *tail || maxGap < 40 || maxGap > 600000)
			MF_Log("AMXX_PROFILER_HANG_MS must be between 40 and 600000; watchdog disabled");
		else
			watchdog_us = static_cast<uint64_t>(maxGap) * 1000;
	}
	reset();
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
	reset();
	stopWorker();
}
