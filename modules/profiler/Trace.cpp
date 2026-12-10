#include "Trace.h"
#include <inttypes.h>
#include <string.h>

namespace amxxprof {
static void copyLabel(char* to, size_t size, const char* from)
{
	size_t i = 0;
	for (; from && from[i] && i + 1 < size; i++)
		to[i] = from[i];
	to[i] = 0;
}

uint32_t Capture::add(Kind kind, const char* plugin, const char* symbol,
                     int index, uint64_t now)
{
	if (!start)
		return 0;
	if (count == kCapacity)
	{
		++omitted;
		return 0;
	}
	Span& span = spans[count++];
	span.kind = kind;
	span.begin = now;
	span.end = 0;
	span.index = index;
	span.error = 0;
	copyLabel(span.plugin, sizeof(span.plugin), plugin);
	copyLabel(span.symbol, sizeof(span.symbol), symbol);
	return count;
}

void Capture::endSpan(uint32_t token, uint64_t now, int error)
{
	if (token == 0 || token > count)
		return;
	spans[token - 1].end = now;
	spans[token - 1].error = error;
}

void Capture::reset(uint64_t now)
{
	start = now;
	finish = unix_ms = 0;
	count = omitted = 0;
}

static void jsonLabel(FILE* file, const char* str)
{
	fputc('"', file);
	for (const unsigned char* p = reinterpret_cast<const unsigned char*>(str); *p; ++p)
	{
		if (*p == '"' || *p == '\\')
			fprintf(file, "\\%c", *p);
		else if (*p < 0x20 || *p > 0x7e)
			fprintf(file, "\\u%04x", unsigned(*p));
		else
			fputc(*p, file);
	}
	fputc('"', file);
}

bool Hang::serialize(FILE* file) const
{
	fprintf(file, "{\"kind\":\"frame_heartbeat_timeout\",\"unix_detected_ms\":%" PRIu64
	        ",\"frame_elapsed_us\":%" PRIu64 ",\"last_observed\":",
	        unix_ms, detected - frame_start);
	if (in_span)
	{
		fprintf(file, "{\"kind\":\"%s\",\"index\":%d,\"open_elapsed_us\":%" PRIu64 ",\"plugin\":",
		        span.kind == Native ? "native" : "pawn", span.index, detected - span.begin);
		jsonLabel(file, span.plugin);
		fputs(",\"symbol\":", file);
		jsonLabel(file, span.symbol);
		fputc('}', file);
	}
	else
		fputs("null", file);
	fputs("}\n", file);
	return !ferror(file);
}

bool Capture::serialize(FILE* file) const
{
	fprintf(file, "{\"displayTimeUnit\":\"ms\",\"unix_end_ms\":%" PRIu64
	        ",\"omitted_spans\":%u,\"traceEvents\":["
	        "{\"name\":\"StartFrame interval\",\"cat\":\"frame\",\"ph\":\"X\","
	        "\"pid\":1,\"tid\":1,\"ts\":0,\"dur\":%" PRIu64 "}",
	        unix_ms, omitted, finish - start);
	for (unsigned i = 0; i < count; ++i)
	{
		const auto& span = spans[i];
		const uint64_t end = span.end ? span.end : finish;
		const char* category = span.kind == Native ? "native" : "pawn";
		fprintf(file, ",{\"cat\":\"%s\",\"ph\":\"X\",\"pid\":1,\"tid\":1,"
		        "\"ts\":%" PRIu64 ",\"dur\":%" PRIu64 ",\"name\":",
		        category, span.begin - start, end - span.begin);
		jsonLabel(file, *span.symbol ? span.symbol : category);
		fputs(",\"args\":{\"plugin\":", file);
		jsonLabel(file, span.plugin);
		fprintf(file, ",\"index\":%d,\"error\":%d,\"complete\":%s}}",
		        span.index, span.error, span.end ? "true" : "false");
	}
	fputs("]}\n", file);
	return !ferror(file);
}
}
