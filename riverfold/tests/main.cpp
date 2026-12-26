/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file main.cpp Runs the tests. Pass the name of a suite or test to run only those. */

#include "test.h"

#include <chrono>
#include <cstring>

int _failures = 0;

std::vector<TestCase> &AllTests()
{
	static std::vector<TestCase> tests;
	return tests;
}

int main(int argc, char **argv)
{
	std::setvbuf(stdout, nullptr, _IONBF, 0); // Show how far it came if a test crashes.
	int run = 0;
	int failed = 0;
	for (const TestCase &test : AllTests()) {
		if (argc > 1 && std::strcmp(argv[1], test.suite) != 0 && std::strcmp(argv[1], test.name) != 0) continue;
		const int before = _failures;
		const auto start = std::chrono::steady_clock::now();
		test.run();
		const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
		std::printf("%s %s.%s (%lld ms)\n", _failures == before ? "ok  " : "FAIL", test.suite, test.name, static_cast<long long>(ms));
		run++;
		failed += _failures != before;
	}
	std::printf("%d tests, %d failed\n", run, failed);
	return run == 0 || failed != 0;
}
