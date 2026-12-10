#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <string>
#include "amxxmodule.h"
#include "ExecutionProfiler.h"

static void fakeLog(const char*, ...) {}
static void* request(const char* key)
{
	if (!strcmp(key, amxxprof::kSubscribe))
		return reinterpret_cast<void*>(amxxprof::subscribe);
	if (!strcmp(key, amxxprof::kUnsubscribe))
		return reinterpret_cast<void*>(amxxprof::unsubscribe);
	if (!strcmp(key, "Log"))
		return reinterpret_cast<void*>(fakeLog);
	// The SDK caches many services unused by this module; the smoke test
	// supplies non-null entries and must never call any of them.
	return reinterpret_cast<void*>(fakeLog);
}
extern "C" int AMXX_Query(int*, amxx_module_info_s*);
extern "C" int AMXX_Attach(PFN_REQ_FNPTR);
extern "C" int AMXX_Detach();

int main(int argc, char** argv)
{
	using namespace amxxprof;
	assert(argc == 2);
	int interface_version = AMXX_INTERFACE_VERSION;
	amxx_module_info_s info{};
	assert(AMXX_Query(&interface_version, &info) == AMXX_OK);
	assert(!strcmp(info.name, "Pawn Frame Profiler"));
	assert(AMXX_Attach(request) == AMXX_OK);
	assert(!activeObserver);
	frameBoundary();
	assert(activeObserver);
	const auto& obs = *activeObserver;
	const uint64_t start = timestamp();
	const auto pawn = obs.begin(Pawn, "fixture\".amxx", "DoWork", 4, start);
	const auto native = obs.begin(Native, "fixture\".amxx", "SlowNative", 9, start + 5);
	assert(pawn == 1 && native == 2);
	std::thread foreign([] { assert(!activeObserver); });
	foreign.join();
	const std::string hang = std::string(argv[1]) + ".hang.json";
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
	// The game thread remains inside the test native. The writer must detect
	// and save that breadcrumb before the native or the next frame returns.
	while (std::chrono::steady_clock::now() < deadline)
	{
		if (auto* report = fopen(hang.c_str(), "rb"))
		{
			fclose(report);
			break;
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
	assert(std::chrono::steady_clock::now() < deadline);
	obs.end(native, timestamp(), 3);
	obs.end(pawn, timestamp(), 0);
	for (unsigned i = 0; i < 1100; ++i)
	{
		auto token = obs.begin(Native, "fixture\".amxx", "Noise", 10, timestamp());
		if (token)
			obs.end(token, timestamp(), 0);
	}
	frameBoundary();
	resetFrame();
	assert(!activeObserver);
	assert(AMXX_Detach() == AMXX_OK); // waits until the writer saves the capture
	FILE* trace = fopen(argv[1], "rb");
	assert(trace);
	char header[200];
	assert(fgets(header, sizeof(header), trace));
	assert(strstr(header, "\"omitted_spans\":78"));
	assert(fclose(trace) == 0);
}
