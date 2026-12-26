#include "Parser.h"
#include <algorithm>
#include <stdexcept>

namespace {
bool isTypeKeyword(TokenType t) { return t >= TokenType::NUMBER_TYPE && t <= TokenType::LINKEDLIST_TYPE; }
bool isContainerType(const std::string& t) {
    return t == "bunch" || t == "map" || t == "stack" || t == "queue" || t == "heap" || t == "linkedlist";
}

// Value a typed declaration gets when it has no initializer, e.g. `number x` -> 0.
NodePtr defaultValue(const std::string& type) {
    if (type == "number") return std::make_unique<NumberNode>(0);
    if (type == "string") return std::make_unique<StringNode>("");
    if (type == "bool") return std::make_unique<BoolNode>(false);
    if (type == "null") return std::make_unique<NullNode>();
    return std::make_unique<CallNode>(type, NodeList{});   // empty container, e.g. stack()
}
}  // namespace

void Parser::error(const std::string& msg) const {
    throw std::runtime_error("[Nova ParseError line " + std::to_string(current().line) + "] " + msg);
}

bool Parser::match(TokenType t) {
    if (!check(t)) return false;
    ++pos_;
    return true;
}

Token Parser::expect(TokenType t, const std::string& what) {
    if (!check(t)) error("Expected " + what + ", got '" + current().lexeme + "'");
    return tokens_[pos_++];
}

void Parser::skipNewlines() { while (match(TokenType::NEWLINE)) {} }

// A statement ends at ';', a newline, '}' or end of file ('}' and newline are left for the caller).
bool Parser::atEndOfStatement() const {
    return check(TokenType::SEMICOLON) || check(TokenType::NEWLINE) || check(TokenType::RBRACE) ||
           check(TokenType::EOF_) || check(TokenType::ELSE);
}

void Parser::expectEndOfStatement() {
    if (match(TokenType::SEMICOLON)) return;
    if (!atEndOfStatement())
        error("Expected end of statement, got '" + current().lexeme + "'");
}

std::unique_ptr<ProgramNode> Parser::parse() {
    NodeList stmts;
    skipNewlines();
    while (!check(TokenType::EOF_)) {
        stmts.push_back(statement());
        skipNewlines();
    }
    return std::make_unique<ProgramNode>(std::move(stmts));
}

// ── Statements ───────────────────────────────────────────────────────────────

NodePtr Parser::statement() {
    skipNewlines();
    int line = current().line;
    NodePtr node;
    switch (current().type) {
        case TokenType::PRINT: case TokenType::DEBUG: node = printStmt(); break;
        case TokenType::VAR: node = typedDecl(); break;
        case TokenType::FUN: node = funDecl(); break;
        case TokenType::IF: node = ifStmt(); break;
        case TokenType::LOOP: node = loopStmt(); break;
        case TokenType::WHILE: node = whileStmt(); break;
        case TokenType::RETURN: node = returnStmt(); break;
        case TokenType::TRY: node = tryCatch(); break;
        case TokenType::THROW:
            ++pos_;
            node = std::make_unique<ThrowNode>(expression());
            expectEndOfStatement();
            break;
        case TokenType::BREAK:
            ++pos_;
            node = std::make_unique<BreakNode>();
            expectEndOfStatement();
            break;
        case TokenType::CONTINUE:
            ++pos_;
            node = std::make_unique<ContinueNode>();
            expectEndOfStatement();
            break;
        default:
            if (isTypeKeyword(current().type) && peek().type == TokenType::IDENT) {
                node = typedDecl();
            } else {
                node = std::make_unique<ExprStmtNode>(expression());
                expectEndOfStatement();
            }
    }
    node->line = line;
    return node;
}

// var x = 1   |   number x = 1   |   stack s = {1, 2}   |   bool flag   (defaults to false)
NodePtr Parser::typedDecl() {
    std::string type = match(TokenType::VAR) ? "" : tokens_[pos_++].lexeme;
    std::string name = expect(TokenType::IDENT, "variable name").lexeme;
    if (type.empty()) expect(TokenType::EQ, "'='");   // var needs a value
    NodePtr value;
    if (!type.empty() && !match(TokenType::EQ)) value = defaultValue(type);
    else if (check(TokenType::LBRACE) && isContainerType(type)) value = initializerList(type);
    else value = expression();
    expectEndOfStatement();
    return std::make_unique<VarDeclNode>(name, type, std::move(value));
}

NodePtr Parser::funDecl() {
    ++pos_;   // 'fun'
    std::string name = expect(TokenType::IDENT, "function name").lexeme;
    expect(TokenType::LPAREN, "'('");
    std::vector<std::string> params;
    if (!check(TokenType::RPAREN)) {
        do params.push_back(expect(TokenType::IDENT, "parameter name").lexeme);
        while (match(TokenType::COMMA));
    }
    expect(TokenType::RPAREN, "')'");
    return std::make_unique<FunDeclNode>(name, std::move(params), block());
}

// if cond body [else if ... | else body]; `else if` becomes an IfNode inside the else body.
NodePtr Parser::ifStmt() {
    ++pos_;   // 'if'
    auto condition = expression();
    auto thenBody = body();
    NodeList elseBody;
    size_t save = pos_;
    skipNewlines();
    if (match(TokenType::ELSE)) {
        if (check(TokenType::IF)) {
            int line = current().line;
            elseBody.push_back(ifStmt());
            elseBody.back()->line = line;
        } else {
            elseBody = body();
        }
    } else {
        pos_ = save;   // no else: leave the newline to end this statement
    }
    return std::make_unique<IfNode>(std::move(condition), std::move(thenBody), std::move(elseBody));
}

// loop(init; condition; update) body. Each part is optional; `loop(;;)` runs until break.
// `i = 0` in the init slot declares i, so loops need no separate `var`.
NodePtr Parser::loopStmt() {
    ++pos_;   // 'loop'
    expect(TokenType::LPAREN, "'('");
    NodePtr init, condition, update;
    if (!check(TokenType::SEMICOLON)) {
        init = expression();
        if (auto* assign = dynamic_cast<AssignNode*>(init.get()))
            init = std::make_unique<VarDeclNode>(assign->name, "", std::move(assign->value));
        else
            init = std::make_unique<ExprStmtNode>(std::move(init));
    }
    expect(TokenType::SEMICOLON, "';'");
    if (!check(TokenType::SEMICOLON)) condition = expression();
    expect(TokenType::SEMICOLON, "';'");
    if (!check(TokenType::RPAREN)) update = std::make_unique<ExprStmtNode>(expression());
    expect(TokenType::RPAREN, "')'");
    return std::make_unique<LoopNode>(std::move(init), std::move(condition), std::move(update), body());
}

NodePtr Parser::whileStmt() {
    ++pos_;   // 'while'
    auto condition = expression();
    return std::make_unique<LoopNode>(nullptr, std::move(condition), nullptr, body());
}

// print(a, b, sep=", ", end="!\n"); `sep` and `end` are only special right before '='.
NodePtr Parser::printStmt() {
    bool isDebug = tokens_[pos_++].type == TokenType::DEBUG;
    expect(TokenType::LPAREN, "'('");
    NodeList args;
    NodePtr sep, end;
    while (!check(TokenType::RPAREN)) {
        const std::string& word = current().lexeme;
        bool named = check(TokenType::IDENT) && peek().type == TokenType::EQ && (word == "sep" || word == "end");
        if (named) {
            NodePtr& slot = (word == "sep") ? sep : end;
            pos_ += 2;   // name and '='
            slot = orExpr();
        } else {
            args.push_back(expression());
        }
        if (!match(TokenType::COMMA)) break;
    }
    expect(TokenType::RPAREN, "')'");
    expectEndOfStatement();
    return std::make_unique<PrintNode>(std::move(args), std::move(sep), std::move(end), isDebug);
}

NodePtr Parser::returnStmt() {
    ++pos_;   // 'return'
    NodePtr value;
    if (!atEndOfStatement()) value = expression();
    expectEndOfStatement();
    return std::make_unique<ReturnNode>(std::move(value));
}

NodePtr Parser::tryCatch() {
    ++pos_;   // 'try'
    auto tryBlock = block();
    skipNewlines();
    expect(TokenType::CATCH, "'catch'");
    expect(TokenType::LPAREN, "'('");
    std::string var = expect(TokenType::IDENT, "error variable").lexeme;
    expect(TokenType::RPAREN, "')'");
    return std::make_unique<TryCatchNode>(std::move(tryBlock), var, block());
}

NodeList Parser::block() {
    skipNewlines();
    expect(TokenType::LBRACE, "'{'");
    NodeList stmts;
    skipNewlines();
    while (!check(TokenType::RBRACE) && !check(TokenType::EOF_)) {
        stmts.push_back(statement());
        skipNewlines();
    }
    expect(TokenType::RBRACE, "'}'");
    return stmts;
}

NodeList Parser::body() {
    skipNewlines();
    if (check(TokenType::LBRACE)) return block();
    NodeList single;
    single.push_back(statement());
    return single;
}

// ── Expressions ──────────────────────────────────────────────────────────────

// Assignment is right-associative and is an expression: `a = b = 0` sets both.
NodePtr Parser::expression() {
    if (check(TokenType::IDENT) && peek().type == TokenType::EQ) {
        std::string name = tokens_[pos_].lexeme;
        pos_ += 2;
        return std::make_unique<AssignNode>(name, expression());
    }
    return orExpr();
}

NodePtr Parser::orExpr() {
    auto left = andExpr();
    while (match(TokenType::OR)) left = std::make_unique<BinOpNode>(std::move(left), "or", andExpr());
    return left;
}

NodePtr Parser::andExpr() {
    auto left = notExpr();
    while (match(TokenType::AND)) left = std::make_unique<BinOpNode>(std::move(left), "and", notExpr());
    return left;
}

NodePtr Parser::notExpr() {
    if (match(TokenType::NOT)) return std::make_unique<UnaryOpNode>("not", notExpr());
    return comparison();
}

NodePtr Parser::comparison() {
    auto left = addition();
    while (check(TokenType::EQEQ) || check(TokenType::NEQ) || check(TokenType::LT) ||
           check(TokenType::GT) || check(TokenType::LTE) || check(TokenType::GTE)) {
        std::string op = tokens_[pos_++].lexeme;
        left = std::make_unique<BinOpNode>(std::move(left), op, addition());
    }
    return left;
}

NodePtr Parser::addition() {
    auto left = multiplication();
    while (check(TokenType::PLUS) || check(TokenType::MINUS)) {
        std::string op = tokens_[pos_++].lexeme;
        left = std::make_unique<BinOpNode>(std::move(left), op, multiplication());
    }
    return left;
}

NodePtr Parser::multiplication() {
    auto left = unary();
    while (check(TokenType::STAR) || check(TokenType::SLASH) || check(TokenType::PERCENT)) {
        std::string op = tokens_[pos_++].lexeme;
        left = std::make_unique<BinOpNode>(std::move(left), op, unary());
    }
    return left;
}

// Unary minus binds looser than '**', as in Python: -2 ** 2 == -4.
NodePtr Parser::unary() {
    if (match(TokenType::MINUS)) return std::make_unique<UnaryOpNode>("-", unary());
    return power();
}

NodePtr Parser::power() {   // right-associative: 2 ** 3 ** 2 == 2 ** 9
    auto base = postfix();
    if (match(TokenType::POWER)) return std::make_unique<BinOpNode>(std::move(base), "**", unary());
    return base;
}

// Calls f(a, b), indexing x[i] and slicing x[a:b:c], chained left to right.
NodePtr Parser::postfix() {
    auto expr = primary();
    while (true) {
        if (match(TokenType::LPAREN)) {
            auto* callee = dynamic_cast<IdentNode*>(expr.get());
            if (!callee) error("Only named functions can be called");
            NodeList args;
            if (!check(TokenType::RPAREN)) {
                do args.push_back(expression());
                while (match(TokenType::COMMA));
            }
            expect(TokenType::RPAREN, "')'");
            expr = std::make_unique<CallNode>(callee->name, std::move(args));
        } else if (match(TokenType::LBRACKET)) {
            // Parse the first part, then the next token tells index from slice. No backtracking.
            NodePtr start = check(TokenType::COLON) ? nullptr : expression();
            if (match(TokenType::RBRACKET)) {
                expr = std::make_unique<IndexNode>(std::move(expr), std::move(start));
                continue;
            }
            expect(TokenType::COLON, "':' or ']'");
            NodePtr end, step;
            if (!check(TokenType::COLON) && !check(TokenType::RBRACKET)) end = expression();
            if (match(TokenType::COLON) && !check(TokenType::RBRACKET)) step = expression();
            expect(TokenType::RBRACKET, "']'");
            expr = std::make_unique<SliceNode>(std::move(expr), std::move(start), std::move(end), std::move(step));
        } else {
            return expr;
        }
    }
}

NodePtr Parser::primary() {
    const Token& tok = current();
    switch (tok.type) {
        case TokenType::NUMBER: ++pos_; return std::make_unique<NumberNode>(tok.number);
        case TokenType::STRING: ++pos_; return std::make_unique<StringNode>(tok.lexeme);
        case TokenType::BOOL: ++pos_; return std::make_unique<BoolNode>(tok.lexeme == "true");
        case TokenType::NULL_TYPE: ++pos_; return std::make_unique<NullNode>();
        case TokenType::IDENT: ++pos_; return std::make_unique<IdentNode>(tok.lexeme);
        case TokenType::LBRACE: return initializerList("bunch");
        case TokenType::LPAREN: {
            ++pos_;
            auto inner = expression();
            expect(TokenType::RPAREN, "')'");
            return inner;
        }
        default:
            // Container constructors: map(), stack(), bunch(1, 2) ... reuse the type keyword as a name.
            if (isTypeKeyword(tok.type) && peek().type == TokenType::LPAREN) {
                ++pos_;
                return std::make_unique<IdentNode>(tok.lexeme);
            }
            error("Unexpected token '" + tok.lexeme + "' in expression");
    }
}

// {a, b, c} -> constructor call of the declared type: bunch(a, b, c), stack(a, b, c), ...
NodePtr Parser::initializerList(const std::string& typeName) {
    expect(TokenType::LBRACE, "'{'");
    NodeList items;
    skipNewlines();
    while (!check(TokenType::RBRACE)) {
        items.push_back(expression());
        skipNewlines();
        if (!match(TokenType::COMMA)) break;
        skipNewlines();
    }
    expect(TokenType::RBRACE, "'}'");
    return std::make_unique<CallNode>(typeName, std::move(items));
}
