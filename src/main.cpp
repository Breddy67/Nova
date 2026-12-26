// Nova entry point: run a file, or start the REPL.
#include "Bytecode/BytecodeCompiler.h"
#include "Bytecode/NovaVM.h"
#include "Lexer.h"
#include "Parser.h"
#include <fstream>
#include <iostream>
#include <sstream>

namespace {
// True while the source has more '{' than '}' tokens, so the REPL reads another line.
// Counting tokens, not characters, ignores braces inside strings and comments.
bool blockOpen(const std::string& source) {
    try {
        long depth = 0;
        for (const Token& t : Lexer(source).tokenize())
            depth += (t.type == TokenType::LBRACE) - (t.type == TokenType::RBRACE);
        return depth > 0;
    } catch (const std::exception&) {
        return false;   // a lexer error: stop reading and let runSource report it
    }
}

// Source -> tokens -> AST -> bytecode (appended to the compiler's program) -> run.
bool runSource(const std::string& source, BytecodeCompiler& compiler, NovaVM& vm) {
    try {
        auto ast = Parser(Lexer(source).tokenize()).parse();
        size_t start = compiler.compile(*ast);
        vm.run(compiler.program(), start);
        return true;
    } catch (const std::exception& e) {
        std::cerr << "[ERROR] " << e.what() << "\n";
        return false;
    }
}

void repl(bool debug) {
    std::cout << "Nova 2.2 - bytecode VM. Type 'exit' to quit, 'debug' to toggle the bytecode trace.\n";
    BytecodeCompiler compiler;   // kept across lines: earlier functions stay callable
    NovaVM vm;                   // kept across lines: earlier variables stay defined
    vm.setDebug(debug);
    std::string line;
    while (std::cout << "=> " && std::getline(std::cin, line)) {
        if (line == "exit" || line == "quit") break;
        if (line == "debug") {
            debug = !debug;
            vm.setDebug(debug);
            std::cout << "Debug mode: " << (debug ? "ON" : "OFF") << "\n";
            continue;
        }
        // Keep reading while braces are open, so blocks can span lines.
        std::string source = line;
        while (blockOpen(source) && std::cout << "... " && std::getline(std::cin, line)) source += "\n" + line;
        runSource(source, compiler, vm);
    }
}
}  // namespace

int main(int argc, char* argv[]) {
    bool debug = argc > 1 && std::string(argv[1]) == "--debug";
    int fileArg = debug ? 2 : 1;
    if (argc > fileArg + 1) {
        std::cerr << "Usage: nova [--debug] [file.nv]\n";
        return 1;
    }
    if (argc == fileArg) {
        repl(debug);
        return 0;
    }
    std::ifstream file(argv[fileArg]);
    if (!file) {
        std::cerr << "[ERROR] Cannot open file: " << argv[fileArg] << "\n";
        return 1;
    }
    std::stringstream ss;
    ss << file.rdbuf();
    BytecodeCompiler compiler;
    NovaVM vm;
    vm.setDebug(debug);
    return runSource(ss.str(), compiler, vm) ? 0 : 1;
}
