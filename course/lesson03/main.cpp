#include "command_runner.h"

#include <iostream>

int main()
{
	const CommandResult result = execCommand("ethercat master -m 0");

	std::cout << "Exit Code:"
		<< result.exit_code
		<< "\n\n";
	
	std::cout << result.output;

	return 0;
}
