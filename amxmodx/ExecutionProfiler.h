#ifndef AMXX_EXECUTIONPROFILER_H
#define AMXX_EXECUTIONPROFILER_H

#include "IExecutionProfiler.h"

namespace amxxprof {
bool subscribe(const Observer* observer);
void unsubscribe(const Observer* observer);
uint64_t timestamp();
extern thread_local const Observer* activeObserver;
void frameBoundary();
void resetFrame();
}
#endif
