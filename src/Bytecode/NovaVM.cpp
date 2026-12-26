#include "NovaVM.h"
#include "Builtins.h"
#include <cmath>
#include <functional>
#include <iostream>

namespace {
constexpr size_t kMaxCallDepth = 10000;

double number(const NovaValue& v, const char* op) {
    if (auto* d = std::get_if<double>(&v)) return *d;
    throw std::runtime_error(std::string("Operator '") + op + "' expects numbers, got " + typeName(v));
}

// <, >, <=, >= work on two numbers or two strings.
template <class Cmp> bool compare(const NovaValue& a, const NovaValue& b, const char* op, Cmp cmp) {
    if (auto *x = std::get_if<std::string>(&a), *y = std::get_if<std::string>(&b); x && y) return cmp(*x, *y);
    return cmp(number(a, op), number(b, op));
}
}  // namespace

NovaValue NovaVM::pop() {
    NovaValue v = std::move(stack_.back());
    stack_.pop_back();
    return v;
}

void NovaVM::run(const BytecodeProgram& program, size_t start) {
    prog_ = &program;
    pc_ = start;
    stack_.clear();
    handlers_.clear();
    frames_ = {{0, globals_}};
    while (true) {
        size_t opPc = pc_;
        auto op = static_cast<OpCode>(readByte());
        if (op == OpCode::HALT) return;
        if (debug_) trace(opPc, op);
        // Runtime errors and `throw` both become Nova exceptions that `catch` can handle.
        // raise() and trace() run outside this try, so they must never throw
        // (that is also why toString prints a self-containing list as [...]).
        try {
            execute(op);
        } catch (const ThrownValue& t) {
            raise(t.value, opPc);
        } catch (const std::exception& e) {
            raise(std::string(e.what()), opPc);
        }
    }
}

// Jump to the innermost catch, discarding the stack values and call frames
// created inside its try block. Frames are a stack, so shrinking frames_ back to
// the count saved at TRY_START unwinds every call made inside the try.
// With no handler, the error leaves run().
void NovaVM::raise(const NovaValue& error, size_t opPc) {
    if (handlers_.empty())
        throw std::runtime_error("[Nova RuntimeError line " + std::to_string(prog_->lines[opPc]) + "] " + toString(error));
    Handler h = handlers_.back();
    handlers_.pop_back();
    stack_.resize(h.stackSize);
    frames_.resize(h.frameCount);
    push(error);   // the catch block's DEFINE stores it in the error variable
    pc_ = h.catchPc;
}

void NovaVM::trace(size_t opPc, OpCode op) const {
    std::cerr << "[trace] " << opPc << "\t" << opName(op) << "\tstack: [";
    for (size_t i = 0; i < stack_.size(); ++i) {
        const auto* str = std::get_if<std::string>(&stack_[i]);   // quote strings so "\n" and " " are visible
        std::cerr << (i ? ", " : "") << (str ? "\"" + *str + "\"" : toString(stack_[i]));
    }
    std::cerr << "]\n";
}

void NovaVM::execute(OpCode op) {
    switch (op) {
        case OpCode::CONST: push(prog_->constants[readU16()]); break;
        case OpCode::POP: pop(); break;
        case OpCode::DUP: push(stack_.back()); break;

        case OpCode::ADD: {   // numbers add; if either side is a string, concatenate
            NovaValue b = pop(), a = pop();
            if (std::holds_alternative<double>(a) && std::holds_alternative<double>(b))
                push(std::get<double>(a) + std::get<double>(b));
            else if (std::holds_alternative<std::string>(a) || std::holds_alternative<std::string>(b))
                push(toString(a) + toString(b));
            else
                throw std::runtime_error("Cannot add " + typeName(a) + " and " + typeName(b));
            break;
        }
        case OpCode::SUB: { double b = number(pop(), "-"), a = number(pop(), "-"); push(a - b); break; }
        case OpCode::MUL: { double b = number(pop(), "*"), a = number(pop(), "*"); push(a * b); break; }
        case OpCode::DIV: {
            double b = number(pop(), "/"), a = number(pop(), "/");
            if (b == 0) throw std::runtime_error("Division by zero");
            push(a / b);
            break;
        }
        case OpCode::MOD: {
            double b = number(pop(), "%"), a = number(pop(), "%");
            if (b == 0) throw std::runtime_error("Modulo by zero");
            push(std::fmod(a, b));
            break;
        }
        case OpCode::POW: { double b = number(pop(), "**"), a = number(pop(), "**"); push(std::pow(a, b)); break; }
        case OpCode::NEGATE: push(-number(pop(), "-")); break;
        case OpCode::NOT: push(!isTruthy(pop())); break;

        case OpCode::EQ: { NovaValue b = pop(), a = pop(); push(a == b); break; }
        case OpCode::NEQ: { NovaValue b = pop(), a = pop(); push(a != b); break; }
        case OpCode::LT: { NovaValue b = pop(), a = pop(); push(compare(a, b, "<", std::less<>{})); break; }
        case OpCode::GT: { NovaValue b = pop(), a = pop(); push(compare(a, b, ">", std::greater<>{})); break; }
        case OpCode::LTE: { NovaValue b = pop(), a = pop(); push(compare(a, b, "<=", std::less_equal<>{})); break; }
        case OpCode::GTE: { NovaValue b = pop(), a = pop(); push(compare(a, b, ">=", std::greater_equal<>{})); break; }

        case OpCode::LOAD: push(env().get(readName())); break;
        case OpCode::STORE: env().set(readName(), stack_.back()); break;
        case OpCode::DEFINE: {
            const std::string& name = readName();
            const std::string& type = readName();
            env().define(name, pop(), type);
            break;
        }

        case OpCode::JUMP: pc_ = readU24(); break;
        case OpCode::JUMP_IF: { size_t t = readU24(); if (isTruthy(pop())) pc_ = t; break; }
        case OpCode::JUMP_IF_NOT: { size_t t = readU24(); if (!isTruthy(pop())) pc_ = t; break; }

        case OpCode::CALL: {
            const FunctionInfo& fn = prog_->functions[readU16()];
            uint8_t argc = readByte();
            if (argc != fn.params.size())   // possible after a REPL redefinition changed the arity
                throw std::runtime_error(fn.name + " expects " + std::to_string(fn.params.size()) +
                                         " argument(s), got " + std::to_string(argc));
            if (frames_.size() >= kMaxCallDepth) throw std::runtime_error("Maximum recursion depth exceeded");
            auto scope = std::make_shared<Environment>(globals_);   // parent = globals, not the caller
            for (int i = argc - 1; i >= 0; --i) scope->define(fn.params[i], pop(), "");
            frames_.push_back({pc_, scope});
            pc_ = fn.address;
            break;
        }
        case OpCode::RETURN: {
            NovaValue result = pop();
            pc_ = frames_.back().returnPc;
            frames_.pop_back();
            // Handlers saved with a larger frame count belong to the frame that just
            // ended (a `return` from inside a try block), so drop them.
            while (!handlers_.empty() && handlers_.back().frameCount > frames_.size()) handlers_.pop_back();
            push(std::move(result));
            break;
        }

        case OpCode::BUILTIN: {
            const Builtin& b = builtins()[readByte()];
            uint8_t argc = readByte();
            std::vector<NovaValue> args(stack_.end() - argc, stack_.end());
            stack_.resize(stack_.size() - argc);
            try {
                push(b.fn(args));
            } catch (const std::runtime_error& e) {
                throw std::runtime_error(std::string(b.name) + ": " + e.what());
            }
            break;
        }
        case OpCode::INDEX: { NovaValue i = pop(), obj = pop(); push(indexValue(obj, i)); break; }
        case OpCode::SLICE: {
            NovaValue step = pop(), end = pop(), start = pop(), obj = pop();
            push(sliceValue(obj, start, end, step));
            break;
        }

        case OpCode::PRINT: {
            uint8_t argc = readByte();
            bool isDebug = readByte();
            std::string end = toString(pop()), sep = toString(pop());
            std::ostream& out = isDebug ? std::cerr : std::cout;   // debug() keeps stdout clean
            if (isDebug) out << "[debug] ";
            size_t first = stack_.size() - argc;
            for (size_t i = first; i < stack_.size(); ++i) out << (i > first ? sep : "") << toString(stack_[i]);
            out << end;
            stack_.resize(stack_.size() - argc);
            break;
        }

        case OpCode::THROW: throw ThrownValue{pop()};
        case OpCode::TRY_START: handlers_.push_back({readU24(), stack_.size(), frames_.size()}); break;
        case OpCode::TRY_END: handlers_.pop_back(); break;
        case OpCode::HALT: break;   // handled by run()
    }
}
