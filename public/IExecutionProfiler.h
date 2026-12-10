#ifndef AMXX_IEXECUTIONPROFILER_H
#define AMXX_IEXECUTIONPROFILER_H

#include <stdint.h>

// Optional module service. Call Subscribe/Unsubscribe only on the game thread.
// Event strings are borrowed for the duration of Begin. Token zero is ignored.
namespace amxxprof {
enum Kind { Pawn, Native };
struct Observer
{
	void (*boundary)(uint64_t time_us);
	void (*reset)();
	uint32_t (*begin)(Kind kind, const char* plugin, const char* symbol,
	                  int index, uint64_t time_us);
	void (*end)(uint32_t token, uint64_t time_us, int error);
};
using Subscribe = bool (*)(const Observer*);
using Unsubscribe = void (*)(const Observer*);
constexpr const char* kSubscribe = "ExecutionProfilerSubscribeV1";
constexpr const char* kUnsubscribe = "ExecutionProfilerUnsubscribeV1";
}
#endif
