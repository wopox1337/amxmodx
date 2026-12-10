#include "ExecutionProfiler.h"
#include <chrono>

namespace amxxprof {
static const Observer* installed;
thread_local const Observer* activeObserver;

bool subscribe(const Observer* observer)
{
	if (!observer || !observer->boundary || !observer->reset || !observer->begin ||
	    !observer->end || installed)
		return false;
	installed = observer;
	return true;
}

void unsubscribe(const Observer* observer)
{
	if (installed != observer)
		return;
	activeObserver = nullptr;
	installed = nullptr;
}

uint64_t timestamp()
{
	using namespace std::chrono;
	return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
}

void frameBoundary()
{
	activeObserver = installed;
	if (activeObserver)
		activeObserver->boundary(timestamp());
}

void resetFrame()
{
	activeObserver = nullptr;
	if (installed)
		installed->reset();
}
}
