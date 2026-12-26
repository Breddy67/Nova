#pragma once
// Native functions for the data structures (bunch_push, map_get, ...).
// The compiler resolves a call by name to an index in builtins(); the VM runs
// it with one BUILTIN instruction, so adding a builtin needs no new opcode.
#include "../Value.h"
#include <string>
#include <vector>

struct Builtin {
    const char* name;
    int arity;          // -1 = any number of arguments (constructors)
    NovaValue (*fn)(std::vector<NovaValue>& args);
    bool writesBack = false;   // returns an updated copy of a value-type first argument (string_set)
};

const std::vector<Builtin>& builtins();
int findBuiltin(const std::string& name);   // index into builtins(), or -1

// Shared by the INDEX/SLICE instructions and the *_get builtins. Python rules:
// negative indices count from the end; slice parts may be null (defaults).
NovaValue indexValue(const NovaValue& object, const NovaValue& index);
NovaValue sliceValue(const NovaValue& object, const NovaValue& start, const NovaValue& end, const NovaValue& step);
