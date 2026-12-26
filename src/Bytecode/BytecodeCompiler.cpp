#include "BytecodeCompiler.h"
#include "Builtins.h"
#include <stdexcept>

void BytecodeCompiler::error(const std::string& msg) const {
    throw std::runtime_error("[Nova CompileError line " + std::to_string(line_) + "] " + msg);
}

size_t BytecodeCompiler::compile(ProgramNode& program) {
    // On error, undo everything this call added so the REPL can carry on. A copy is
    // simplest: a REPL redefinition overwrites functions[slot] in place, so truncating
    // the vectors would not be enough.
    BytecodeProgram savedProg = prog_;
    auto savedFunctions = functionIndex_;
    auto savedStrings = stringConstants_;
    size_t start = here();
    try {
        program.accept(*this);
    } catch (...) {
        prog_ = std::move(savedProg);
        functionIndex_ = std::move(savedFunctions);
        stringConstants_ = std::move(savedStrings);
        loops_.clear();
        tryDepth_ = 0;
        inFunction_ = false;
        throw;
    }
    return start;
}

// Layout of each compiled program (one file, or one REPL entry):
//   [top-level code][HALT][body of f][body of g]...
// Bodies sit after HALT so the top-level code never runs into them; CALL jumps in.
void BytecodeCompiler::visitProgram(ProgramNode& node) {
    // Pass 1: register every function first, so calls may come before declarations.
    std::vector<FunDeclNode*> fns;
    for (auto& stmt : node.statements) {
        if (auto* fn = dynamic_cast<FunDeclNode*>(stmt.get())) {
            fns.push_back(fn);
            line_ = fn->line;
            auto it = functionIndex_.find(fn->name);
            if (it == functionIndex_.end()) {   // a REPL redefinition reuses the old slot
                if (prog_.functions.size() > UINT16_MAX) error("Too many functions");
                it = functionIndex_.emplace(fn->name, static_cast<uint16_t>(prog_.functions.size())).first;
                prog_.functions.emplace_back();
            }
            prog_.functions[it->second] = {fn->name, fn->params, 0};
        }
    }
    // Pass 2: top-level statements.
    for (auto& stmt : node.statements)
        if (!dynamic_cast<FunDeclNode*>(stmt.get())) statement(*stmt);
    emit(OpCode::HALT);
    // Pass 3: function bodies. Each ends with an implicit `return null`.
    for (FunDeclNode* fn : fns) {
        line_ = fn->line;
        prog_.functions[functionIndex_.at(fn->name)].address = here();
        inFunction_ = true;
        block(fn->body);
        emitConstant(nullptr);
        emit(OpCode::RETURN);
        inFunction_ = false;
    }
}

void BytecodeCompiler::statement(Node& node) {
    if (node.line) line_ = node.line;
    node.accept(*this);
}

void BytecodeCompiler::block(const NodeList& stmts) {
    for (auto& s : stmts) statement(*s);
}

uint16_t BytecodeCompiler::constant(const NovaValue& v) {
    if (auto* s = std::get_if<std::string>(&v)) {
        auto it = stringConstants_.find(*s);
        if (it != stringConstants_.end()) return it->second;
    }
    if (prog_.constants.size() > UINT16_MAX) error("Too many constants");
    auto idx = static_cast<uint16_t>(prog_.constants.size());
    prog_.constants.push_back(v);
    if (auto* s = std::get_if<std::string>(&v)) stringConstants_[*s] = idx;
    return idx;
}

size_t BytecodeCompiler::emitJump(OpCode op, size_t target) {
    emit(op);
    size_t at = here();
    emitByte(0); emitByte(0); emitByte(0);
    patchJump(at, target);
    return at;
}

void BytecodeCompiler::patchJump(size_t at, size_t target) {
    if (target > 0xFFFFFF) error("Program too large");
    for (int i = 0; i < 3; ++i) prog_.code[at + i] = (target >> (8 * i)) & 0xFF;
}

// ── Expressions ──────────────────────────────────────────────────────────────

void BytecodeCompiler::visitNumber(NumberNode& n) { emitConstant(n.value); }
void BytecodeCompiler::visitString(StringNode& n) { emitConstant(n.value); }
void BytecodeCompiler::visitBool(BoolNode& n) { emitConstant(n.value); }
void BytecodeCompiler::visitNull(NullNode&) { emitConstant(nullptr); }
void BytecodeCompiler::visitIdent(IdentNode& n) { emit(OpCode::LOAD); emitU16(constant(n.name)); }

void BytecodeCompiler::visitBinOp(BinOpNode& n) {
    // `and`/`or` short-circuit and yield an operand, as in Python:
    //   left; DUP; JUMP_IF_NOT (and) / JUMP_IF (or) -> end; POP; right; end:
    // The jump pops the copy, so on a short-circuit the original `left` is the result;
    // otherwise POP drops it and `right` becomes the result.
    if (n.op == "and" || n.op == "or") {
        expression(*n.left);
        emit(OpCode::DUP);
        size_t skip = emitJump(n.op == "and" ? OpCode::JUMP_IF_NOT : OpCode::JUMP_IF);
        emit(OpCode::POP);
        expression(*n.right);
        patchJump(skip, here());
        return;
    }
    static const std::unordered_map<std::string, OpCode> ops = {
        {"+", OpCode::ADD}, {"-", OpCode::SUB}, {"*", OpCode::MUL},  {"/", OpCode::DIV},
        {"%", OpCode::MOD}, {"**", OpCode::POW}, {"==", OpCode::EQ}, {"!=", OpCode::NEQ},
        {"<", OpCode::LT},  {">", OpCode::GT},   {"<=", OpCode::LTE}, {">=", OpCode::GTE}};
    expression(*n.left);
    expression(*n.right);
    emit(ops.at(n.op));
}

void BytecodeCompiler::visitUnaryOp(UnaryOpNode& n) {
    expression(*n.operand);
    emit(n.op == "-" ? OpCode::NEGATE : OpCode::NOT);
}

void BytecodeCompiler::visitCall(CallNode& n) {
    auto argCountError = [&](size_t expected) {
        error(n.name + " expects " + std::to_string(expected) + " argument(s), got " + std::to_string(n.args.size()));
    };
    if (n.args.size() > 255) error("Too many arguments");
    // Arity is checked here for a clear message; the VM checks again because a REPL
    // line can redefine a function with a different number of parameters.
    if (auto it = functionIndex_.find(n.name); it != functionIndex_.end()) {
        if (n.args.size() != prog_.functions[it->second].params.size())
            argCountError(prog_.functions[it->second].params.size());
        for (auto& a : n.args) expression(*a);
        emit(OpCode::CALL);
        emitU16(it->second);
        emitByte(static_cast<uint8_t>(n.args.size()));
        return;
    }
    int id = findBuiltin(n.name);
    if (id < 0) error("Undefined function: " + n.name);
    const Builtin& b = builtins()[id];
    if (b.arity >= 0 && n.args.size() != static_cast<size_t>(b.arity)) argCountError(b.arity);
    for (auto& a : n.args) expression(*a);
    emit(OpCode::BUILTIN);
    emitByte(static_cast<uint8_t>(id));
    emitByte(static_cast<uint8_t>(n.args.size()));
    // string_set(s, i, c) updates the variable s, since strings are values.
    if (!b.writesBack) return;
    if (auto* var = dynamic_cast<IdentNode*>(n.args[0].get())) {   // args[0] exists: string_set has arity 3
        emit(OpCode::STORE);
        emitU16(constant(var->name));
    }
}

void BytecodeCompiler::visitIndex(IndexNode& n) {
    expression(*n.object);
    expression(*n.index);
    emit(OpCode::INDEX);
}

void BytecodeCompiler::visitSlice(SliceNode& n) {
    expression(*n.object);
    for (Node* part : {n.start.get(), n.end.get(), n.step.get()}) {
        if (part) expression(*part);
        else emitConstant(nullptr);   // missing part: the VM applies Python's default
    }
    emit(OpCode::SLICE);
}

void BytecodeCompiler::visitAssign(AssignNode& n) {
    expression(*n.value);
    emit(OpCode::STORE);
    emitU16(constant(n.name));
}

// ── Statements ───────────────────────────────────────────────────────────────

void BytecodeCompiler::visitVarDecl(VarDeclNode& n) {
    expression(*n.value);
    emit(OpCode::DEFINE);
    emitU16(constant(n.name));
    emitU16(constant(n.type));
}

void BytecodeCompiler::visitExprStmt(ExprStmtNode& n) {
    expression(*n.expr);
    emit(OpCode::POP);   // the value is unused; keep the stack balanced
}

void BytecodeCompiler::visitFunDecl(FunDeclNode&) {
    error("Functions must be declared at the top level");   // top-level ones are handled in visitProgram
}

//   cond; JUMP_IF_NOT else; then; JUMP end; else: elseBody; end:
void BytecodeCompiler::visitIf(IfNode& n) {
    expression(*n.condition);
    size_t toElse = emitJump(OpCode::JUMP_IF_NOT);
    block(n.body);
    if (n.elseBody.empty()) {
        patchJump(toElse, here());
        return;
    }
    size_t toEnd = emitJump(OpCode::JUMP);
    patchJump(toElse, here());
    block(n.elseBody);
    patchJump(toEnd, here());
}

//   init; start: cond; JUMP_IF_NOT exit; body; continue: update; JUMP start; exit:
void BytecodeCompiler::visitLoop(LoopNode& n) {
    if (n.init) statement(*n.init);
    size_t start = here();
    size_t toExit = 0;
    if (n.condition) {   // no condition (loop(;;)) runs until break
        expression(*n.condition);
        toExit = emitJump(OpCode::JUMP_IF_NOT);
    }
    loops_.push_back({{}, {}, tryDepth_});
    block(n.body);
    LoopContext loop = std::move(loops_.back());
    loops_.pop_back();
    for (size_t at : loop.continues) patchJump(at, here());
    if (n.update) statement(*n.update);
    emitJump(OpCode::JUMP, start);
    if (n.condition) patchJump(toExit, here());
    for (size_t at : loop.breaks) patchJump(at, here());
}

// A break or continue that jumps out of try blocks must remove their handlers,
// or a later throw would land in a catch that is no longer active.
void BytecodeCompiler::visitBreak(BreakNode&) {
    if (loops_.empty()) error("break outside a loop");
    for (int i = loops_.back().tryDepth; i < tryDepth_; ++i) emit(OpCode::TRY_END);   // leaving try blocks
    loops_.back().breaks.push_back(emitJump(OpCode::JUMP));
}

void BytecodeCompiler::visitContinue(ContinueNode&) {
    if (loops_.empty()) error("continue outside a loop");
    for (int i = loops_.back().tryDepth; i < tryDepth_; ++i) emit(OpCode::TRY_END);
    loops_.back().continues.push_back(emitJump(OpCode::JUMP));
}

void BytecodeCompiler::visitPrint(PrintNode& n) {
    if (n.args.size() > 255) error("Too many arguments to print");
    for (auto& a : n.args) expression(*a);
    if (n.sep) expression(*n.sep); else emitConstant(std::string(" "));
    if (n.end) expression(*n.end); else emitConstant(std::string("\n"));
    emit(OpCode::PRINT);
    emitByte(static_cast<uint8_t>(n.args.size()));
    emitByte(n.isDebug ? 1 : 0);
}

void BytecodeCompiler::visitReturn(ReturnNode& n) {
    if (!inFunction_) error("return outside a function");
    if (n.value) expression(*n.value); else emitConstant(nullptr);
    emit(OpCode::RETURN);
}

//   TRY_START catch; try body; TRY_END; JUMP end; catch: DEFINE err; catch body; end:
void BytecodeCompiler::visitTryCatch(TryCatchNode& n) {
    size_t toCatch = emitJump(OpCode::TRY_START);
    ++tryDepth_;
    block(n.tryBlock);
    --tryDepth_;
    emit(OpCode::TRY_END);
    size_t toEnd = emitJump(OpCode::JUMP);
    patchJump(toCatch, here());
    emit(OpCode::DEFINE);   // the VM pushed the error value before jumping here
    emitU16(constant(n.catchVar));
    emitU16(constant(std::string()));
    block(n.catchBlock);
    patchJump(toEnd, here());
}

void BytecodeCompiler::visitThrow(ThrowNode& n) {
    expression(*n.value);
    emit(OpCode::THROW);
}
