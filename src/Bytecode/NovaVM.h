#pragma once
// Stack-based virtual machine: a fetch-decode-execute loop over BytecodeProgram.
#include "../Environment.h"
#include "BytecodeProgram.h"
#include <memory>
#include <vector>

class NovaVM {
public:
    // Runs from `start` until HALT. Globals persist between runs (REPL).
    // An error no `catch` handles is thrown out as std::runtime_error.
    void run(const BytecodeProgram& program, size_t start);
    void setDebug(bool on) { debug_ = on; }

private:
    struct Frame {
        size_t returnPc;
        std::shared_ptr<Environment> env;
    };
    struct Handler {   // installed by TRY_START: where to go, and what to unwind to
        size_t catchPc, stackSize, frameCount;
    };
    // Carries a Nova `throw` out of execute() to run()'s handler. THROW can't call
    // raise() itself: with no handler, raise() throws runtime_error, which run()
    // would catch again and report twice.
    struct ThrownValue { NovaValue value; };

    const BytecodeProgram* prog_ = nullptr;
    size_t pc_ = 0;
    std::vector<NovaValue> stack_;
    std::vector<Frame> frames_;   // frames_[0] is the global scope
    std::vector<Handler> handlers_;
    std::shared_ptr<Environment> globals_ = std::make_shared<Environment>();
    bool debug_ = false;

    void execute(OpCode op);
    void raise(const NovaValue& error, size_t opPc);
    void trace(size_t opPc, OpCode op) const;

    void push(NovaValue v) { stack_.push_back(std::move(v)); }
    NovaValue pop();
    Environment& env() { return *frames_.back().env; }
    uint8_t readByte() { return prog_->code[pc_++]; }
    uint16_t readU16() {   // little-endian, like the compiler's emitU16
        uint16_t v = prog_->code[pc_] | (prog_->code[pc_ + 1] << 8);
        pc_ += 2;
        return v;
    }
    size_t readU24() {
        size_t v = prog_->code[pc_] | (prog_->code[pc_ + 1] << 8) | (prog_->code[pc_ + 2] << 16);
        pc_ += 3;
        return v;
    }
    const std::string& readName() { return std::get<std::string>(prog_->constants[readU16()]); }
};
