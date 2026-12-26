#pragma once
// Walks the AST once and emits stack-machine bytecode.
#include "../AST.h"
#include "BytecodeProgram.h"
#include <unordered_map>

class BytecodeCompiler : public Visitor {
public:
    // Compiles one program (a file, or one REPL entry) and appends it to program().
    // Returns the address where its top-level code starts. Functions from earlier
    // calls stay known, which is how the REPL remembers them between lines.
    size_t compile(ProgramNode& program);
    const BytecodeProgram& program() const { return prog_; }

    void visitNumber(NumberNode&) override;
    void visitString(StringNode&) override;
    void visitBool(BoolNode&) override;
    void visitNull(NullNode&) override;
    void visitIdent(IdentNode&) override;
    void visitBinOp(BinOpNode&) override;
    void visitUnaryOp(UnaryOpNode&) override;
    void visitCall(CallNode&) override;
    void visitIndex(IndexNode&) override;
    void visitSlice(SliceNode&) override;
    void visitAssign(AssignNode&) override;
    void visitProgram(ProgramNode&) override;
    void visitVarDecl(VarDeclNode&) override;
    void visitExprStmt(ExprStmtNode&) override;
    void visitFunDecl(FunDeclNode&) override;
    void visitIf(IfNode&) override;
    void visitLoop(LoopNode&) override;
    void visitPrint(PrintNode&) override;
    void visitReturn(ReturnNode&) override;
    void visitTryCatch(TryCatchNode&) override;
    void visitThrow(ThrowNode&) override;
    void visitBreak(BreakNode&) override;
    void visitContinue(ContinueNode&) override;

private:
    struct LoopContext {
        std::vector<size_t> breaks, continues;   // jumps to patch once the targets are known
        int tryDepth;                            // try blocks open when the loop started
    };

    BytecodeProgram prog_;
    std::unordered_map<std::string, uint16_t> functionIndex_;
    std::unordered_map<std::string, uint16_t> stringConstants_;   // de-duplicates names and literals
    std::vector<LoopContext> loops_;
    int tryDepth_ = 0;
    bool inFunction_ = false;
    int line_ = 0;

    [[noreturn]] void error(const std::string& msg) const;
    void statement(Node& node);
    void block(const NodeList& stmts);
    void expression(Node& node) { node.accept(*this); }

    void emit(OpCode op) { emitByte(static_cast<uint8_t>(op)); }
    void emitByte(uint8_t b) { prog_.code.push_back(b); prog_.lines.push_back(line_); }
    void emitU16(uint16_t v) { emitByte(v & 0xFF); emitByte(v >> 8); }
    void emitConstant(const NovaValue& v) { emit(OpCode::CONST); emitU16(constant(v)); }
    uint16_t constant(const NovaValue& v);
    size_t emitJump(OpCode op, size_t target = 0);   // returns the position to patch
    void patchJump(size_t at, size_t target);
    size_t here() const { return prog_.code.size(); }
};
