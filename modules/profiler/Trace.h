#ifndef AMXX_PROFILER_TRACE_H
#define AMXX_PROFILER_TRACE_H

#include <stdio.h>
#include "IExecutionProfiler.h"

namespace amxxprof {
constexpr unsigned kCapacity = 1024;
struct Span
{
	Kind kind;
	uint64_t begin, end;
	int index, error;
	char plugin[96], symbol[64];
};
struct Hang
{
	uint64_t frame_start, detected, unix_ms;
	bool in_span;
	Span span;

	bool serialize(FILE* file) const;
};
struct Capture
{
	uint64_t start, finish, unix_ms;
	unsigned count, omitted;
	Span spans[kCapacity];

	uint32_t add(Kind kind, const char* plugin, const char* symbol,
	             int index, uint64_t now);
	void endSpan(uint32_t token, uint64_t now, int error);
	void reset(uint64_t now);
	bool serialize(FILE* file) const;
};
}
#endif
