#pragma once
#include <string>
#include <vector>

enum class TokenType {
    NUMBER, STRING, BOOL, IDENT,
    // keywords
    VAR, FUN, RETURN, IF, ELSE, LOOP, WHILE, BREAK, CONTINUE,
    PRINT, DEBUG, TRY, CATCH, THROW, AND, OR, NOT,
    // type keywords; NULL_TYPE doubles as the `null` literal
    NUMBER_TYPE, STRING_TYPE, BOOL_TYPE, NULL_TYPE,
    BUNCH_TYPE, MAP_TYPE, STACK_TYPE, QUEUE_TYPE, HEAP_TYPE, LINKEDLIST_TYPE,
    // operators
    PLUS, MINUS, STAR, SLASH, PERCENT, POWER,
    EQEQ, NEQ, LT, GT, LTE, GTE, EQ,
    // delimiters
    LPAREN, RPAREN, LBRACE, RBRACE, LBRACKET, RBRACKET, COMMA, SEMICOLON, COLON,
    NEWLINE, EOF_,
};

struct Token {
    TokenType type;
    std::string lexeme;   // source text; for STRING, the decoded contents
    double number = 0;    // value of a NUMBER token
    int line;
};

class Lexer {
public:
    explicit Lexer(std::string source) : src_(std::move(source)) {}
    std::vector<Token> tokenize();

private:
    std::string src_;
    size_t pos_ = 0;
    int line_ = 1;

    char peek(size_t ahead = 0) const { return pos_ + ahead < src_.size() ? src_[pos_ + ahead] : '\0'; }
    [[noreturn]] void error(const std::string& msg) const;
    Token readNumber();
    Token readString();
    Token readWord();
};
