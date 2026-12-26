#include "Lexer.h"
#include <cstdlib>
#include <cctype>
#include <stdexcept>
#include <unordered_map>

void Lexer::error(const std::string& msg) const {
    throw std::runtime_error("[Nova SyntaxError line " + std::to_string(line_) + "] " + msg);
}

std::vector<Token> Lexer::tokenize() {
    static const std::unordered_map<std::string, TokenType> twoChar = {
        {"**", TokenType::POWER}, {"==", TokenType::EQEQ}, {"!=", TokenType::NEQ},
        {"<=", TokenType::LTE},   {">=", TokenType::GTE}};
    static const std::unordered_map<char, TokenType> oneChar = {
        {'+', TokenType::PLUS},     {'-', TokenType::MINUS},    {'*', TokenType::STAR},
        {'/', TokenType::SLASH},    {'%', TokenType::PERCENT},  {'=', TokenType::EQ},
        {'<', TokenType::LT},       {'>', TokenType::GT},       {'(', TokenType::LPAREN},
        {')', TokenType::RPAREN},   {'{', TokenType::LBRACE},   {'}', TokenType::RBRACE},
        {'[', TokenType::LBRACKET}, {']', TokenType::RBRACKET}, {',', TokenType::COMMA},
        {';', TokenType::SEMICOLON}, {':', TokenType::COLON}};

    std::vector<Token> tokens;
    while (char c = peek()) {
        if (c == ' ' || c == '\t' || c == '\r') { ++pos_; continue; }
        if (c == '#') { while (peek() && peek() != '\n') ++pos_; continue; }
        if (c == '\n') {   // newlines end statements; collapse runs of them into one token
            if (!tokens.empty() && tokens.back().type != TokenType::NEWLINE)
                tokens.push_back({TokenType::NEWLINE, "\\n", 0, line_});
            ++pos_; ++line_;
            continue;
        }
        if (std::isdigit(static_cast<unsigned char>(c))) { tokens.push_back(readNumber()); continue; }
        if (c == '"') { tokens.push_back(readString()); continue; }
        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') { tokens.push_back(readWord()); continue; }

        std::string two = src_.substr(pos_, 2);
        if (auto it = twoChar.find(two); it != twoChar.end()) {
            tokens.push_back({it->second, two, 0, line_});
            pos_ += 2;
        } else if (auto it1 = oneChar.find(c); it1 != oneChar.end()) {
            tokens.push_back({it1->second, std::string(1, c), 0, line_});
            ++pos_;
        } else {
            error(std::string("Unexpected character: '") + c + "'");
        }
    }
    tokens.push_back({TokenType::EOF_, "end of file", 0, line_});
    return tokens;
}

Token Lexer::readNumber() {
    size_t start = pos_;
    while (std::isdigit(static_cast<unsigned char>(peek()))) ++pos_;
    if (peek() == '.' && std::isdigit(static_cast<unsigned char>(peek(1)))) {
        ++pos_;
        while (std::isdigit(static_cast<unsigned char>(peek()))) ++pos_;
    }
    std::string text = src_.substr(start, pos_ - start);
    return {TokenType::NUMBER, text, std::strtod(text.c_str(), nullptr), line_};
}

Token Lexer::readString() {
    ++pos_;   // opening quote
    std::string value;
    while (peek() != '"') {
        char c = peek();
        if (c == '\0' || c == '\n') error("Unterminated string");
        ++pos_;
        if (c != '\\') { value += c; continue; }
        switch (char e = peek()) {   // escape sequence
            case 'n': value += '\n'; break;
            case 't': value += '\t'; break;
            case '"': value += '"'; break;
            case '\\': value += '\\'; break;
            default: error(std::string("Unknown escape: \\") + e);
        }
        ++pos_;
    }
    ++pos_;   // closing quote
    return {TokenType::STRING, value, 0, line_};
}

Token Lexer::readWord() {
    static const std::unordered_map<std::string, TokenType> keywords = {
        {"var", TokenType::VAR},         {"fun", TokenType::FUN},
        {"return", TokenType::RETURN},   {"if", TokenType::IF},
        {"else", TokenType::ELSE},       {"loop", TokenType::LOOP},
        {"while", TokenType::WHILE},     {"break", TokenType::BREAK},
        {"continue", TokenType::CONTINUE}, {"print", TokenType::PRINT},
        {"debug", TokenType::DEBUG},     {"try", TokenType::TRY},
        {"catch", TokenType::CATCH},     {"throw", TokenType::THROW},
        {"and", TokenType::AND},         {"or", TokenType::OR},
        {"not", TokenType::NOT},         {"true", TokenType::BOOL},
        {"false", TokenType::BOOL},      {"null", TokenType::NULL_TYPE},
        {"number", TokenType::NUMBER_TYPE}, {"string", TokenType::STRING_TYPE},
        {"bool", TokenType::BOOL_TYPE},  {"bunch", TokenType::BUNCH_TYPE},
        {"map", TokenType::MAP_TYPE},    {"stack", TokenType::STACK_TYPE},
        {"queue", TokenType::QUEUE_TYPE}, {"heap", TokenType::HEAP_TYPE},
        {"linkedlist", TokenType::LINKEDLIST_TYPE}};

    size_t start = pos_;
    while (std::isalnum(static_cast<unsigned char>(peek())) || peek() == '_') ++pos_;
    std::string word = src_.substr(start, pos_ - start);
    auto it = keywords.find(word);
    return {it == keywords.end() ? TokenType::IDENT : it->second, word, 0, line_};
}
