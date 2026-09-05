#include "command_runner.h"
#include <cassert>
#include <iostream>

int main()
{
	const CommandResult result = execCommand("printf 'hello\\n'");
	assert(result.exit_code == 0);
	assert(result.output == "hello\n");

	std::cout << "testCapturesStdout passed\n";
	return 0;
}
