#pragma once

#include "diag_types.h"
#include <string>

bool parseMasterOutput(
	const std::string& output,
	MasterSnapshot& snapshot);
