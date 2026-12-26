/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file ui.h Colours and text that all windows share. */

#ifndef RIVERFOLD_APP_UI_H
#define RIVERFOLD_APP_UI_H

#include "game.h"

#include <cstdarg>
#include <cstdio>

namespace rf {

inline const wi::Color PANEL(18, 24, 26, 222);
inline const wi::Color BUTTON(48, 58, 60, 235);
inline const wi::Color BUTTON_HOVER(68, 82, 84, 245);
inline const wi::Color BUTTON_ACTIVE(196, 122, 44, 255);
inline const wi::Color INK(236, 232, 222, 255);
inline const wi::Color INK_DIM(160, 166, 162, 255);
inline const wi::Color INK_BAD(255, 132, 104, 255);
inline const wi::Color INK_GOOD(150, 214, 150, 255);

inline std::string Format(const char *format, ...)
{
	char buffer[512];
	va_list args;
	va_start(args, format);
	std::vsnprintf(buffer, sizeof(buffer), format, args);
	va_end(args);
	return buffer;
}

inline std::string FormatMoney(Money money)
{
	std::string digits = std::to_string(std::abs(money));
	for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3) digits.insert(static_cast<size_t>(i), ",");
	return (money < 0 ? "-\u00A3" : "\u00A3") + digits;
}

} // namespace rf

#endif /* RIVERFOLD_APP_UI_H */
