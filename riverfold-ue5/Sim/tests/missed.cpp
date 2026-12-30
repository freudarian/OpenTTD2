// Riverfold: part of every test. When a test ends, nothing may have been asked that was not there: see rv/safe.h. With gdb: break where Missed() counts.
#include "rv/safe.h"
#include <cstdio>
#include <cstdlib>

namespace {
struct Last {
	Last() { rv::Missed(); }
	~Last()
	{
		if (!rv::Missed()) return;
		std::printf("FAIL  asked for something that is not there, times: %u\n", unsigned(rv::Missed()));
		std::fflush(nullptr);
		std::_Exit(1);
	}
} last;
}
