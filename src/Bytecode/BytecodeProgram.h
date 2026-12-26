#pragma once
#include "../Value.h"
#include "OpCodes.h"
#include <string>
#include <vector>

struct FunctionInfo {
    std::string name;
    std::vector<std::string> params;
    size_t address = 0;   // where the body starts in `code`
};

// Output of the compiler, input of the VM.
struct BytecodeProgram {
    std::vector<uint8_t> code;
    std::vector<int> lines;            // source line of every byte in `code`, for error messages
    std::vector<NovaValue> constants;  // literals and variable names
    std::vector<FunctionInfo> functions;
};
