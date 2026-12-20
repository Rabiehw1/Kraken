// Modified by Kraken contributors, 2026-12-20.
// SPDX-License-Identifier: GPL-2.0-only

#include "../kraken/ArcadiaStartup.h"

#include <iostream>

using namespace ArcadiaStartup;

#define CHECK(condition)                                                           \
	do                                                                             \
	{                                                                              \
		if (!(condition))                                                          \
		{                                                                          \
			std::cerr << "Failed at line " << __LINE__ << ": " #condition << '\n'; \
			return 1;                                                              \
		}                                                                          \
	} while (false)

int main()
{
	Launch launch;
	CHECK(!launch.parse(L"", "42"));
	CHECK(!launch.parse(L"movie", ""));
	CHECK(!launch.parse(L"movie", "-1"));
	CHECK(!launch.parse(L"movie", "1.iso"));
	CHECK(!launch.parse(L"movie", "18446744073709551616"));
	CHECK(launch.parse(L"Arcadia \u65e5\u672c/power on.mp4", "123456"));
	CHECK(launch.cover == 123456 && launch.power_on == L"Arcadia \u65e5\u672c/power on.mp4");
	CHECK(!launch.parse(L"duplicate", "0"));
	CHECK(Launch{}.parse(L"no cover", "0"));

	const auto both = Sequence::select(true, true, true);
	CHECK(both.power_on && both.console && both.lengthMs() == 9000);
	CHECK(Sequence::frameAt(3999) == 119);
	CHECK(Sequence::frameAt(4000) == 120);
	CHECK(Sequence::frameAt(8999) == 269);
	CHECK(Sequence::frameAt(both.lengthMs()) == 270);
	CHECK(Sequence::select(true, true, false).lengthMs() == 4000);
	CHECK(Sequence::select(true, false, true).lengthMs() == 0);
	CHECK(Sequence::select(false, false, true).lengthMs() == 5000);
	CHECK(Sequence::select(false, false, false).lengthMs() == 0);

	// A launch press, including one held through the entire film, is not a skip.
	Controls buttons;
	CHECK(!buttons.poll(1, true, true, true));
	CHECK(!buttons.poll(9001, true, true, true));
	CHECK(!buttons.released(9001));
	CHECK(!buttons.poll(9010, true, false, false));
	CHECK(!buttons.released(9059));
	CHECK(buttons.released(9060));

	for (auto time : {1000, 5000})
	{
		Controls skip;
		CHECK(!skip.poll(5, true, true, true));
		CHECK(!skip.poll(850, true, false, false));
		CHECK(skip.poll(time, true, true, true));
		CHECK(!skip.poll(time + 50, true, true, true));
		CHECK(!skip.released(time + 50));
		CHECK(!skip.poll(time + 100, true, false, true));
		CHECK(!skip.released(time + 150));
		CHECK(!skip.poll(time + 160, true, false, false));
		CHECK(skip.released(time + 210));
	}

	Controls background;
	CHECK(!background.poll(1, true, false, false));
	CHECK(!background.poll(20, false, true, true));
	CHECK(!background.poll(30, true, true, true));
	std::cout << "Arcadia startup checks passed.\n";
}
