/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file test.h A minimal test harness, so that the tests build without any dependency. */

#ifndef RIVERFOLD_TESTS_TEST_H
#define RIVERFOLD_TESTS_TEST_H

#include <cmath>
#include <cstdio>
#include <vector>

struct TestCase {
	const char *suite;
	const char *name;
	void (*run)();
};

std::vector<TestCase> &AllTests();
extern int _failures;

struct RegisterTest {
	RegisterTest(const char *suite, const char *name, void (*run)()) { AllTests().push_back({suite, name, run}); }
};

#define TEST(suite, name) \
	static void Test_##suite##_##name(); \
	static const RegisterTest _register_##suite##_##name(#suite, #name, &Test_##suite##_##name); \
	static void Test_##suite##_##name()

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			std::printf("    %s:%d: %s\n", __FILE__, __LINE__, #condition); \
			_failures++; \
		} \
	} while (false)

/** Stop the test when the rest of it makes no sense without this condition. */
#define REQUIRE(condition) \
	do { \
		if (!(condition)) { \
			std::printf("    %s:%d: %s\n", __FILE__, __LINE__, #condition); \
			_failures++; \
			return; \
		} \
	} while (false)

#define CHECK_NEAR(a, b, tolerance) \
	do { \
		const double _a = (a), _b = (b); \
		if (!(std::abs(_a - _b) <= (tolerance))) { \
			std::printf("    %s:%d: %s = %.9g, expected %.9g\n", __FILE__, __LINE__, #a, _a, _b); \
			_failures++; \
		} \
	} while (false)

#endif /* RIVERFOLD_TESTS_TEST_H */
