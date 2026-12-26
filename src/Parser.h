#pragma once
// Recursive-descent parser: one method per grammar rule, lowest precedence first.
#include "AST.h"
#include "Lexer.h"
#include <algorithm>

class Parser {
public:
    explicit Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {}
    std::unique_ptr<ProgramNode> parse();

private:
    std::vector<Token> tokens_;
    size_t pos_ = 0;

    const Token& current() const { return tokens_[pos_]; }
    const Token& peek() const { return tokens_[std::min(pos_ + 1, tokens_.size() - 1)]; }
    bool check(TokenType t) const { return current().type == t; }
    bool match(TokenType t);
    Token expect(TokenType t, const std::string& what);
    [[noreturn]] void error(const std::string& msg) const;
    void skipNewlines();
    void expectEndOfStatement();
    bool atEndOfStatement() const;

    // statements
    NodePtr statement();
    NodePtr typedDecl();
    NodePtr funDecl();
    NodePtr ifStmt();
    NodePtr loopStmt();
    NodePtr whileStmt();
    NodePtr printStmt();
    NodePtr returnStmt();
    NodePtr tryCatch();
    NodeList block();   // { stmt* }
    NodeList body();    // a block, or a single statement (if/else/loop/while)

    // expressions, lowest precedence first
    NodePtr expression();
    NodePtr orExpr();
    NodePtr andExpr();
    NodePtr notExpr();
    NodePtr comparison();
    NodePtr addition();
    NodePtr multiplication();
    NodePtr unary();
    NodePtr power();
    NodePtr postfix();
    NodePtr primary();
    NodePtr initializerList(const std::string& typeName);
};
