#pragma once

#include <string>

struct MasterSnapshot
{
	std::string phase;
	bool active{};
	bool link_up{};
	int slave_count{};
};

bool parseMasterOutput(
	const std::string& output,
	MasterSnapshot& snapshot);
