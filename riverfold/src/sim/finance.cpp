/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file finance.cpp The economy as a whole, and the money of the companies. Adapted from OpenTTD's src/economy.cpp and src/company_cmd.cpp. */

#include "finance.h"
#include "world.h"

namespace rf {

CommandResult World::Run(const ChangeSetting &command, CompanyID)
{
	if (!ChangeSettingValue(this->settings, command.setting, command.value)) return {"This setting is not possible."};
	return {};
}

} // namespace rf
