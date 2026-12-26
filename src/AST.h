#pragma once
// Abstract syntax tree built by the Parser and walked by the BytecodeCompiler
// through the Visitor interface (double dispatch: node.accept(v) calls v.visitX(node)).
#include <memory>
#include <string>
#include <vector>

struct Node;
using NodePtr = std::unique_ptr<Node>;
using NodeList = std::vector<NodePtr>;

struct NumberNode; struct StringNode; struct BoolNode; struct NullNode;
struct IdentNode; struct BinOpNode; struct UnaryOpNode; struct CallNode;
struct IndexNode; struct SliceNode; struct AssignNode;
struct ProgramNode; struct VarDeclNode; struct ExprStmtNode; struct FunDeclNode;
struct IfNode; struct LoopNode; struct PrintNode; struct ReturnNode;
struct TryCatchNode; struct ThrowNode; struct BreakNode; struct ContinueNode;

struct Visitor {
    virtual ~Visitor() = default;
    virtual void visitNumber(NumberNode&) = 0;
    virtual void visitString(StringNode&) = 0;
    virtual void visitBool(BoolNode&) = 0;
    virtual void visitNull(NullNode&) = 0;
    virtual void visitIdent(IdentNode&) = 0;
    virtual void visitBinOp(BinOpNode&) = 0;
    virtual void visitUnaryOp(UnaryOpNode&) = 0;
    virtual void visitCall(CallNode&) = 0;
    virtual void visitIndex(IndexNode&) = 0;
    virtual void visitSlice(SliceNode&) = 0;
    virtual void visitAssign(AssignNode&) = 0;
    virtual void visitProgram(ProgramNode&) = 0;
    virtual void visitVarDecl(VarDeclNode&) = 0;
    virtual void visitExprStmt(ExprStmtNode&) = 0;
    virtual void visitFunDecl(FunDeclNode&) = 0;
    virtual void visitIf(IfNode&) = 0;
    virtual void visitLoop(LoopNode&) = 0;
    virtual void visitPrint(PrintNode&) = 0;
    virtual void visitReturn(ReturnNode&) = 0;
    virtual void visitTryCatch(TryCatchNode&) = 0;
    virtual void visitThrow(ThrowNode&) = 0;
    virtual void visitBreak(BreakNode&) = 0;
    virtual void visitContinue(ContinueNode&) = 0;
};

struct Node {
    int line = 0;   // source line, set on statements for runtime error messages
    virtual ~Node() = default;
    virtual void accept(Visitor& v) = 0;
};

#define VISIT(X) void accept(Visitor& v) override { v.visit##X(*this); }

// ── Expressions: each leaves exactly one value on the VM stack ──────────────
struct NumberNode : Node { VISIT(Number) double value; explicit NumberNode(double v) : value(v) {} };
struct StringNode : Node { VISIT(String) std::string value; explicit StringNode(std::string v) : value(std::move(v)) {} };
struct BoolNode : Node { VISIT(Bool) bool value; explicit BoolNode(bool v) : value(v) {} };
struct NullNode : Node { VISIT(Null) };
struct IdentNode : Node { VISIT(Ident) std::string name; explicit IdentNode(std::string n) : name(std::move(n)) {} };

struct BinOpNode : Node {   // arithmetic, comparison, and/or
    VISIT(BinOp)
    NodePtr left; std::string op; NodePtr right;
    BinOpNode(NodePtr l, std::string o, NodePtr r) : left(std::move(l)), op(std::move(o)), right(std::move(r)) {}
};
struct UnaryOpNode : Node {   // "-" or "not"
    VISIT(UnaryOp)
    std::string op; NodePtr operand;
    UnaryOpNode(std::string o, NodePtr n) : op(std::move(o)), operand(std::move(n)) {}
};
struct CallNode : Node {   // user function or builtin, called by name
    VISIT(Call)
    std::string name; NodeList args;
    CallNode(std::string n, NodeList a) : name(std::move(n)), args(std::move(a)) {}
};
struct IndexNode : Node {   // object[index]
    VISIT(Index)
    NodePtr object, index;
    IndexNode(NodePtr o, NodePtr i) : object(std::move(o)), index(std::move(i)) {}
};
struct SliceNode : Node {   // object[start:end:step]; any part may be missing (nullptr)
    VISIT(Slice)
    NodePtr object, start, end, step;
    SliceNode(NodePtr o, NodePtr s, NodePtr e, NodePtr st)
        : object(std::move(o)), start(std::move(s)), end(std::move(e)), step(std::move(st)) {}
};
struct AssignNode : Node {   // name = value; evaluates to value
    VISIT(Assign)
    std::string name; NodePtr value;
    AssignNode(std::string n, NodePtr v) : name(std::move(n)), value(std::move(v)) {}
};

// ── Statements: leave the stack as they found it ────────────────────────────
struct ProgramNode : Node { VISIT(Program) NodeList statements; explicit ProgramNode(NodeList s) : statements(std::move(s)) {} };
struct VarDeclNode : Node {   // `var x = e` (type "") or `number x = e`
    VISIT(VarDecl)
    std::string name, type; NodePtr value;
    VarDeclNode(std::string n, std::string t, NodePtr v) : name(std::move(n)), type(std::move(t)), value(std::move(v)) {}
};
struct ExprStmtNode : Node { VISIT(ExprStmt) NodePtr expr; explicit ExprStmtNode(NodePtr e) : expr(std::move(e)) {} };
struct FunDeclNode : Node {
    VISIT(FunDecl)
    std::string name; std::vector<std::string> params; NodeList body;
    FunDeclNode(std::string n, std::vector<std::string> p, NodeList b)
        : name(std::move(n)), params(std::move(p)), body(std::move(b)) {}
};
struct IfNode : Node {
    VISIT(If)
    NodePtr condition; NodeList body, elseBody;
    IfNode(NodePtr c, NodeList b, NodeList e) : condition(std::move(c)), body(std::move(b)), elseBody(std::move(e)) {}
};
struct LoopNode : Node {   // loop(init; cond; update) and while(cond); missing parts are nullptr
    VISIT(Loop)
    NodePtr init, condition, update; NodeList body;
    LoopNode(NodePtr i, NodePtr c, NodePtr u, NodeList b)
        : init(std::move(i)), condition(std::move(c)), update(std::move(u)), body(std::move(b)) {}
};
struct PrintNode : Node {   // print(...) or debug(...), with optional sep= and end=
    VISIT(Print)
    NodeList args; NodePtr sep, end; bool isDebug;
    PrintNode(NodeList a, NodePtr s, NodePtr e, bool d) : args(std::move(a)), sep(std::move(s)), end(std::move(e)), isDebug(d) {}
};
struct ReturnNode : Node { VISIT(Return) NodePtr value; explicit ReturnNode(NodePtr v) : value(std::move(v)) {} };
struct TryCatchNode : Node {
    VISIT(TryCatch)
    NodeList tryBlock; std::string catchVar; NodeList catchBlock;
    TryCatchNode(NodeList t, std::string c, NodeList cb) : tryBlock(std::move(t)), catchVar(std::move(c)), catchBlock(std::move(cb)) {}
};
struct ThrowNode : Node { VISIT(Throw) NodePtr value; explicit ThrowNode(NodePtr v) : value(std::move(v)) {} };
struct BreakNode : Node { VISIT(Break) };
struct ContinueNode : Node { VISIT(Continue) };

#undef VISIT
