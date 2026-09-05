#include <iostream>
#include <sstream>
#include <string>
#include <vector>

int main() {
    std::string input = "  1  1000:1  PREOP  +  Renesas EtherCAT RZ/T2 1-5ARM Foe V1.0.1\n";
    std::istringstream iss(input);
    std::vector<std::string> tokens;
    std::string token;

    while (iss >> token) {
        tokens.push_back(token);
    }

    // 输出结果
    for (const auto& t : tokens) {
        std::cout << '[' << t << "]\n";
    }
    return 0;
}
