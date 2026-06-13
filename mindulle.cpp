// ============================================================================
// Mindulle v1.0 - Programming Language Interpreter
// Copyright (c) 2026 VortexTech. All rights reserved.
// 
// Mindulle is a lightweight, dynamic, interpreted scripting language
// 
// Keywords: vrb, print, endl, if, then, else, while, for, loop, to, downto,
//           and, or, true, false, break, continue, def, func, return,
//           push, pop, len, import, scan, sys_command
// 
// Operators: + - * / % ( ) [ ] { } = : , > < >= <= == !=
// 
// ============================================================================

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <cctype>
#include <algorithm>
#include <filesystem>
#include <cstdlib>

using namespace std;

// Global debug flags
static bool debugMode = false;
static bool warningsEnabled = false;

// Forward declaration
static string readFile(const string& filename);

// ============================================================================
// Lexical Analyzer
// ============================================================================

enum class TokenType {
    // Keywords
    VRB, PRINT, ENDL, IF, THEN, ELSE, WHILE, FOR, LOOP, TO, DOWNTO,
    AND, OR, TRUE, FALSE,
    BREAK, CONTINUE,
    DEF, FUNC, RETURN,
    PUSH, POP, LEN,
    IMPORT, SCAN, SYS_COMMAND,
    // Operators
    GT, LT, GE, LE, EQ, NE,
    IDENTIFIER, NUMBER, STRING,
    ASSIGN, PLUS, MINUS, MULTIPLY, DIVIDE, MODULO,
    LPAREN, RPAREN, LBRACE, RBRACE, LBRACKET, RBRACKET, COLON, COMMA,
    END, COMMENT, INVALID
};

static string tokenTypeToString(TokenType type) {
    switch (type) {
    case TokenType::VRB: return "VRB";
    case TokenType::PRINT: return "PRINT";
    case TokenType::ENDL: return "ENDL";
    case TokenType::IF: return "IF";
    case TokenType::THEN: return "THEN";
    case TokenType::ELSE: return "ELSE";
    case TokenType::WHILE: return "WHILE";
    case TokenType::FOR: return "FOR";
    case TokenType::LOOP: return "LOOP";
    case TokenType::TO: return "TO";
    case TokenType::DOWNTO: return "DOWNTO";
    case TokenType::AND: return "AND";
    case TokenType::OR: return "OR";
    case TokenType::TRUE: return "TRUE";
    case TokenType::FALSE: return "FALSE";
    case TokenType::BREAK: return "BREAK";
    case TokenType::CONTINUE: return "CONTINUE";
    case TokenType::DEF: return "DEF";
    case TokenType::FUNC: return "FUNC";
    case TokenType::RETURN: return "RETURN";
    case TokenType::PUSH: return "PUSH";
    case TokenType::POP: return "POP";
    case TokenType::LEN: return "LEN";
    case TokenType::IMPORT: return "IMPORT";
    case TokenType::SCAN: return "SCAN";
    case TokenType::SYS_COMMAND: return "SYS_COMMAND";
    case TokenType::IDENTIFIER: return "IDENTIFIER";
    case TokenType::NUMBER: return "NUMBER";
    case TokenType::STRING: return "STRING";
    case TokenType::ASSIGN: return "ASSIGN";
    case TokenType::PLUS: return "PLUS";
    case TokenType::MINUS: return "MINUS";
    case TokenType::MULTIPLY: return "MULTIPLY";
    case TokenType::DIVIDE: return "DIVIDE";
    case TokenType::MODULO: return "MODULO";
    case TokenType::LPAREN: return "LPAREN";
    case TokenType::RPAREN: return "RPAREN";
    case TokenType::LBRACE: return "LBRACE";
    case TokenType::RBRACE: return "RBRACE";
    case TokenType::LBRACKET: return "LBRACKET";
    case TokenType::RBRACKET: return "RBRACKET";
    case TokenType::COLON: return "COLON";
    case TokenType::COMMA: return "COMMA";
    case TokenType::GT: return "GT";
    case TokenType::LT: return "LT";
    case TokenType::GE: return "GE";
    case TokenType::LE: return "LE";
    case TokenType::EQ: return "EQ";
    case TokenType::NE: return "NE";
    case TokenType::END: return "END";
    default: return "UNKNOWN";
    }
}

struct Token {
    TokenType type;
    string value;
    int line;
    int column;

    Token() : type(TokenType::INVALID), value(""), line(1), column(1) {}
    Token(TokenType t, const string& v, int l = 1, int c = 1)
        : type(t), value(v), line(l), column(c) {}
};

class Lexer {
private:
    string source;
    size_t pos;
    int line;
    int column;

    char current() { return pos < source.length() ? source[pos] : '\0'; }

    void advance() {
        if (current() == '\n') { line++; column = 1; }
        else { column++; }
        pos++;
    }

    string readIdentifier() {
        string result;
        while (isalnum(current()) || current() == '_') {
            result += current();
            advance();
        }
        return result;
    }

    string readNumber() {
        string result;
        bool hasDot = false;
        while (isdigit(current()) || (!hasDot && current() == '.')) {
            if (current() == '.') hasDot = true;
            result += current();
            advance();
        }
        return result;
    }

    string readString() {
        string result;
        advance();
        while (current() != '"' && current() != '\0' && current() != '\n') {
            result += current();
            advance();
        }
        if (current() == '"') advance();
        return result;
    }

public:
    Lexer(const string& src) : source(src), pos(0), line(1), column(1) {}

    char peek() { return pos + 1 < source.length() ? source[pos + 1] : '\0'; }

    vector<Token> tokenize() {
        vector<Token> tokens;

        while (pos < source.length()) {
            char c = current();

            if (isspace(c) && c != '\n') { advance(); continue; }

            if (c == '/' && peek() == '/') {
                advance(); advance();
                while (current() != '\n' && current() != '\0') advance();
                continue;
            }

            if (c == '\n') { advance(); continue; }

            if (isdigit(c) || (c == '.' && isdigit(peek()))) {
                tokens.push_back(Token(TokenType::NUMBER, readNumber(), line, column));
                continue;
            }

            if (isalpha(c) || c == '_') {
                string id = readIdentifier();
                if (id == "vrb")          tokens.push_back(Token(TokenType::VRB, id));
                else if (id == "print")   tokens.push_back(Token(TokenType::PRINT, id));
                else if (id == "endl")    tokens.push_back(Token(TokenType::ENDL, id));
                else if (id == "if")      tokens.push_back(Token(TokenType::IF, id));
                else if (id == "then")    tokens.push_back(Token(TokenType::THEN, id));
                else if (id == "else")    tokens.push_back(Token(TokenType::ELSE, id));
                else if (id == "while")   tokens.push_back(Token(TokenType::WHILE, id));
                else if (id == "for")     tokens.push_back(Token(TokenType::FOR, id));
                else if (id == "loop")    tokens.push_back(Token(TokenType::LOOP, id));
                else if (id == "to")      tokens.push_back(Token(TokenType::TO, id));
                else if (id == "downto")  tokens.push_back(Token(TokenType::DOWNTO, id));
                else if (id == "and")     tokens.push_back(Token(TokenType::AND, id));
                else if (id == "or")      tokens.push_back(Token(TokenType::OR, id));
                else if (id == "true")    tokens.push_back(Token(TokenType::TRUE, id));
                else if (id == "false")   tokens.push_back(Token(TokenType::FALSE, id));
                else if (id == "break")   tokens.push_back(Token(TokenType::BREAK, id));
                else if (id == "continue") tokens.push_back(Token(TokenType::CONTINUE, id));
                else if (id == "def")     tokens.push_back(Token(TokenType::DEF, id));
                else if (id == "func")    tokens.push_back(Token(TokenType::FUNC, id));
                else if (id == "return")  tokens.push_back(Token(TokenType::RETURN, id));
                else if (id == "push")    tokens.push_back(Token(TokenType::PUSH, id));
                else if (id == "pop")     tokens.push_back(Token(TokenType::POP, id));
                else if (id == "len")     tokens.push_back(Token(TokenType::LEN, id));
                else if (id == "import")  tokens.push_back(Token(TokenType::IMPORT, id));
                else if (id == "scan")    tokens.push_back(Token(TokenType::SCAN, id));
                else if (id == "sys_command") tokens.push_back(Token(TokenType::SYS_COMMAND, id));
                else tokens.push_back(Token(TokenType::IDENTIFIER, id));
                continue;
            }

            if (c == '"') {
                tokens.push_back(Token(TokenType::STRING, readString()));
                continue;
            }

            if (c == '>' && peek() == '=') { tokens.push_back(Token(TokenType::GE, ">=")); advance(); advance(); continue; }
            if (c == '<' && peek() == '=') { tokens.push_back(Token(TokenType::LE, "<=")); advance(); advance(); continue; }
            if (c == '=' && peek() == '=') { tokens.push_back(Token(TokenType::EQ, "==")); advance(); advance(); continue; }
            if (c == '!' && peek() == '=') { tokens.push_back(Token(TokenType::NE, "!=")); advance(); advance(); continue; }

            switch (c) {
            case '=': tokens.push_back(Token(TokenType::ASSIGN, "=")); break;
            case '+': tokens.push_back(Token(TokenType::PLUS, "+")); break;
            case '-': tokens.push_back(Token(TokenType::MINUS, "-")); break;
            case '*': tokens.push_back(Token(TokenType::MULTIPLY, "*")); break;
            case '/': tokens.push_back(Token(TokenType::DIVIDE, "/")); break;
            case '%': tokens.push_back(Token(TokenType::MODULO, "%")); break;
            case '(': tokens.push_back(Token(TokenType::LPAREN, "(")); break;
            case ')': tokens.push_back(Token(TokenType::RPAREN, ")")); break;
            case '{': tokens.push_back(Token(TokenType::LBRACE, "{")); break;
            case '}': tokens.push_back(Token(TokenType::RBRACE, "}")); break;
            case '[': tokens.push_back(Token(TokenType::LBRACKET, "[")); break;
            case ']': tokens.push_back(Token(TokenType::RBRACKET, "]")); break;
            case ':': tokens.push_back(Token(TokenType::COLON, ":")); break;
            case ',': tokens.push_back(Token(TokenType::COMMA, ",")); break;
            case '>': tokens.push_back(Token(TokenType::GT, ">")); break;
            case '<': tokens.push_back(Token(TokenType::LT, "<")); break;
            default: tokens.push_back(Token(TokenType::INVALID, string(1, c)));
            }
            advance();
        }
        tokens.push_back(Token(TokenType::END, ""));
        return tokens;
    }
};

// ============================================================================
// Runtime Value Representation
// ============================================================================

struct Value {
    enum Type { NUMBER, STRING, BOOL, ARRAY } type;
    double num;
    string* str;
    bool boolean;
    vector<Value>* arr;

    Value() : type(NUMBER), num(0), str(nullptr), boolean(false), arr(nullptr) {}
    Value(double n) : type(NUMBER), num(n), str(nullptr), boolean(false), arr(nullptr) {}
    Value(const string& s) : type(STRING), num(0), str(new string(s)), boolean(false), arr(nullptr) {}
    Value(bool b) : type(BOOL), num(0), str(nullptr), boolean(b), arr(nullptr) {}
    Value(const vector<Value>& a) : type(ARRAY), num(0), str(nullptr), boolean(false), arr(new vector<Value>(a)) {}

    Value(const Value& other) {
        type = other.type;
        if (type == NUMBER) {
            num = other.num;
            str = nullptr;
            boolean = false;
            arr = nullptr;
        }
        else if (type == STRING) {
            num = 0;
            str = new string(*other.str);
            boolean = false;
            arr = nullptr;
        }
        else if (type == BOOL) {
            num = 0;
            str = nullptr;
            boolean = other.boolean;
            arr = nullptr;
        }
        else {
            num = 0;
            str = nullptr;
            boolean = false;
            arr = new vector<Value>(*other.arr);
        }
    }

    ~Value() {
        if (type == STRING) delete str;
        if (type == ARRAY) delete arr;
    }

    Value& operator=(const Value& other) {
        if (this == &other) return *this;
        if (type == STRING) delete str;
        if (type == ARRAY) delete arr;

        type = other.type;
        if (type == NUMBER) {
            num = other.num;
            str = nullptr;
            boolean = false;
            arr = nullptr;
        }
        else if (type == STRING) {
            num = 0;
            str = new string(*other.str);
            boolean = false;
            arr = nullptr;
        }
        else if (type == BOOL) {
            num = 0;
            str = nullptr;
            boolean = other.boolean;
            arr = nullptr;
        }
        else {
            num = 0;
            str = nullptr;
            boolean = false;
            arr = new vector<Value>(*other.arr);
        }
        return *this;
    }

    string toString() const {
        if (type == NUMBER) {
            string s = to_string(num);
            s.erase(s.find_last_not_of('0') + 1, string::npos);
            if (s.back() == '.') s.pop_back();
            return s;
        }
        if (type == STRING) return *str;
        if (type == BOOL) return boolean ? "true" : "false";
        if (type == ARRAY) {
            string s = "[";
            for (size_t i = 0; i < arr->size(); i++) {
                if (i > 0) s += ", ";
                s += (*arr)[i].toString();
            }
            s += "]";
            return s;
        }
        return "null";
    }
};

// ============================================================================
// AST Nodes
// ============================================================================

struct Expr { virtual ~Expr() = default; };
struct Stmt { virtual ~Stmt() = default; };

struct NumberExpr : Expr { double value; NumberExpr(double v) : value(v) {} };
struct StringExpr : Expr { string value; StringExpr(const string& v) : value(v) {} };
struct BoolExpr : Expr { bool value; BoolExpr(bool v) : value(v) {} };
struct VariableExpr : Expr { string name; VariableExpr(const string& n) : name(n) {} };
struct ArrayExpr : Expr { vector<unique_ptr<Expr>> elements; };
struct ArrayIndexExpr : Expr {
    string name;
    unique_ptr<Expr> index;
    ArrayIndexExpr(const string& n, unique_ptr<Expr> i) : name(n), index(move(i)) {}
};
struct BinaryExpr : Expr {
    char op;
    unique_ptr<Expr> left, right;
    BinaryExpr(char o, unique_ptr<Expr> l, unique_ptr<Expr> r) : op(o), left(move(l)), right(move(r)) {}
};
struct CompareExpr : Expr {
    string op;
    unique_ptr<Expr> left, right;
    CompareExpr(const string& o, unique_ptr<Expr> l, unique_ptr<Expr> r) : op(o), left(move(l)), right(move(r)) {}
};
struct LogicalExpr : Expr {
    string op;
    unique_ptr<Expr> left, right;
    LogicalExpr(const string& o, unique_ptr<Expr> l, unique_ptr<Expr> r) : op(o), left(move(l)), right(move(r)) {}
};
struct CallExpr : Expr {
    string name;
    vector<unique_ptr<Expr>> args;
    CallExpr(const string& n) : name(n) {}
    void addArg(unique_ptr<Expr> arg) { args.push_back(move(arg)); }
};

struct VarStmt : Stmt {
    string name;
    unique_ptr<Expr> value;
    VarStmt(const string& n, unique_ptr<Expr> v) : name(n), value(move(v)) {}
};
struct AssignStmt : Stmt {
    string name;
    unique_ptr<Expr> value;
    AssignStmt(const string& n, unique_ptr<Expr> v) : name(n), value(move(v)) {}
};
struct ArrayAssignStmt : Stmt {
    string name;
    unique_ptr<Expr> index;
    unique_ptr<Expr> value;
    ArrayAssignStmt(const string& n, unique_ptr<Expr> i, unique_ptr<Expr> v)
        : name(n), index(move(i)), value(move(v)) {}
};
struct PrintStmt : Stmt {
    vector<unique_ptr<Expr>> items;
    void add(unique_ptr<Expr> e) { items.push_back(move(e)); }
};
struct IfStmt : Stmt {
    unique_ptr<Expr> condition;
    vector<unique_ptr<Stmt>> thenBody, elseBody;
};
struct WhileStmt : Stmt {
    unique_ptr<Expr> condition;
    vector<unique_ptr<Stmt>> body;
};
struct ForStmt : Stmt {
    string varName;
    unique_ptr<Expr> start;
    unique_ptr<Expr> end;
    bool isDownTo;
    vector<unique_ptr<Stmt>> body;
    ForStmt() : isDownTo(false) {}
};
struct BreakStmt : Stmt {};
struct ContinueStmt : Stmt {};
struct ReturnStmt : Stmt {
    unique_ptr<Expr> value;
    ReturnStmt(unique_ptr<Expr> v) : value(move(v)) {}
};
struct ImportStmt : Stmt {
    string filename;
    ImportStmt(const string& f) : filename(f) {}
};
struct PushStmt : Stmt {
    string arrName;
    unique_ptr<Expr> value;
    PushStmt(const string& n, unique_ptr<Expr> v) : arrName(n), value(move(v)) {}
};
struct PopStmt : Stmt {
    string arrName;
    string resultVar;
    PopStmt(const string& n, const string& r) : arrName(n), resultVar(r) {}
};
struct LenStmt : Stmt {
    string arrName;
    string resultVar;
    LenStmt(const string& n, const string& r) : arrName(n), resultVar(r) {}
};
struct FuncDefStmt : Stmt {
    string name;
    vector<string> params;
    vector<unique_ptr<Stmt>> body;
};
struct ScanStmt : Stmt {
    string varName;
    ScanStmt(const string& v) : varName(v) {}
};
struct SysCommandStmt : Stmt {
    string command;
    SysCommandStmt(const string& cmd) : command(cmd) {}
};

struct BreakException {};
struct ContinueException {};
struct ReturnException {
    Value value;
    ReturnException(const Value& v) : value(v) {}
};

struct Frame {
    unordered_map<string, Value> vars;
};

// ============================================================================
// Parser
// ============================================================================

class Parser {
    vector<Token> tokens;
    size_t pos;
    string currentFile;

    Token& cur() { return tokens[pos]; }
    void adv() { pos++; }

    void expect(TokenType type, const string& msg) {
        if (cur().type != type) throw runtime_error(msg);
        adv();
    }

    unique_ptr<Stmt> parseSingleStatement() {
        return parseStatement();
    }

    vector<unique_ptr<Stmt>> parseBlock(bool requireBraces = true) {
        vector<unique_ptr<Stmt>> stmts;

        if (cur().type == TokenType::LBRACE) {
            adv();
            while (cur().type != TokenType::RBRACE && cur().type != TokenType::END) {
                stmts.push_back(parseStatement());
            }
            expect(TokenType::RBRACE, "Expected '}'");
        }
        else if (!requireBraces) {
            stmts.push_back(parseStatement());
        }
        else {
            throw runtime_error("Expected '{'");
        }
        return stmts;
    }

    unique_ptr<Expr> parseExpression() { return parseLogical(); }

    unique_ptr<Expr> parseLogical() {
        auto left = parseCompare();
        while (cur().type == TokenType::AND || cur().type == TokenType::OR) {
            string op = (cur().type == TokenType::AND) ? "and" : "or";
            adv();
            auto right = parseCompare();
            left = make_unique<LogicalExpr>(op, move(left), move(right));
        }
        return left;
    }

    unique_ptr<Expr> parseCompare() {
        auto left = parseAddSub();
        TokenType op = cur().type;
        if (op == TokenType::GT || op == TokenType::LT || op == TokenType::GE ||
            op == TokenType::LE || op == TokenType::EQ || op == TokenType::NE) {
            string opStr;
            switch (op) {
            case TokenType::GT: opStr = ">"; break;
            case TokenType::LT: opStr = "<"; break;
            case TokenType::GE: opStr = ">="; break;
            case TokenType::LE: opStr = "<="; break;
            case TokenType::EQ: opStr = "=="; break;
            case TokenType::NE: opStr = "!="; break;
            default: break;
            }
            adv();
            auto right = parseAddSub();
            return make_unique<CompareExpr>(opStr, move(left), move(right));
        }
        return left;
    }

    unique_ptr<Expr> parseAddSub() {
        auto left = parseMulDivMod();
        while (cur().type == TokenType::PLUS || cur().type == TokenType::MINUS) {
            char op = (cur().type == TokenType::PLUS) ? '+' : '-';
            adv();
            auto right = parseMulDivMod();
            left = make_unique<BinaryExpr>(op, move(left), move(right));
        }
        return left;
    }

    unique_ptr<Expr> parseMulDivMod() {
        auto left = parsePrimary();
        while (cur().type == TokenType::MULTIPLY || cur().type == TokenType::DIVIDE || cur().type == TokenType::MODULO) {
            char op;
            if (cur().type == TokenType::MULTIPLY) op = '*';
            else if (cur().type == TokenType::DIVIDE) op = '/';
            else op = '%';
            adv();
            auto right = parsePrimary();
            left = make_unique<BinaryExpr>(op, move(left), move(right));
        }
        return left;
    }

    unique_ptr<Expr> parsePrimary() {
        if (cur().type == TokenType::ENDL) {
            adv();
            return make_unique<StringExpr>("\n");
        }

        if (cur().type == TokenType::NUMBER) {
            double v = stod(cur().value);
            adv();
            return make_unique<NumberExpr>(v);
        }
        if (cur().type == TokenType::STRING) {
            string v = cur().value;
            adv();
            return make_unique<StringExpr>(v);
        }
        if (cur().type == TokenType::TRUE) {
            adv();
            return make_unique<BoolExpr>(true);
        }
        if (cur().type == TokenType::FALSE) {
            adv();
            return make_unique<BoolExpr>(false);
        }
        if (cur().type == TokenType::LBRACKET) {
            adv();
            auto arr = make_unique<ArrayExpr>();
            if (cur().type != TokenType::RBRACKET) {
                arr->elements.push_back(parseExpression());
                while (cur().type == TokenType::COMMA) {
                    adv();
                    arr->elements.push_back(parseExpression());
                }
            }
            expect(TokenType::RBRACKET, "Expected ']'");
            return arr;
        }
        if (cur().type == TokenType::IDENTIFIER) {
            string name = cur().value;
            adv();

            if (cur().type == TokenType::LBRACKET) {
                adv();
                auto index = parseExpression();
                expect(TokenType::RBRACKET, "Expected ']'");
                return make_unique<ArrayIndexExpr>(name, move(index));
            }

            if (cur().type == TokenType::LPAREN) {
                auto call = make_unique<CallExpr>(name);
                adv();
                if (cur().type != TokenType::RPAREN) {
                    call->addArg(parseExpression());
                    while (cur().type == TokenType::COMMA) {
                        adv();
                        call->addArg(parseExpression());
                    }
                }
                expect(TokenType::RPAREN, "Expected ')'");
                return call;
            }

            return make_unique<VariableExpr>(name);
        }
        if (cur().type == TokenType::LPAREN) {
            adv();
            auto e = parseExpression();
            expect(TokenType::RPAREN, "Expected ')'");
            return e;
        }
        throw runtime_error("Syntax error: " + cur().value);
    }

    unique_ptr<Stmt> parseStatement() {
        // scan 语句
        if (cur().type == TokenType::SCAN) {
            adv();
            expect(TokenType::LPAREN, "Expected '('");
            expect(TokenType::IDENTIFIER, "Expected variable name");
            string varName = tokens[pos - 1].value;
            expect(TokenType::RPAREN, "Expected ')'");
            return make_unique<ScanStmt>(varName);
        }

        // sys_command 语句
        if (cur().type == TokenType::SYS_COMMAND) {
            adv();
            expect(TokenType::LPAREN, "Expected '('");
            if (cur().type != TokenType::STRING) {
                throw runtime_error("sys_command requires a string command");
            }
            string command = cur().value;
            adv();
            expect(TokenType::RPAREN, "Expected ')'");
            return make_unique<SysCommandStmt>(command);
        }

        if (cur().type == TokenType::IMPORT) {
            adv();
            if (cur().type != TokenType::STRING) {
                throw runtime_error("Import requires a filename");
            }
            string filename = cur().value;
            adv();
            if (warningsEnabled) {
                cout << "[WARNING] Importing: " << filename << endl;
            }
            return make_unique<ImportStmt>(filename);
        }

        if (cur().type == TokenType::LOOP) {
            adv();
            expect(TokenType::LPAREN, "Expected '('");
            auto count = parseExpression();
            expect(TokenType::RPAREN, "Expected ')'");
            expect(TokenType::THEN, "Expected 'then'");
            expect(TokenType::COLON, "Expected ':'");

            auto forStmt = make_unique<ForStmt>();
            forStmt->varName = "__loop_i__";
            forStmt->start = make_unique<NumberExpr>(1);
            forStmt->end = move(count);
            forStmt->isDownTo = false;
            forStmt->body = parseBlock(true);
            return forStmt;
        }

        if (cur().type == TokenType::FOR) {
            adv();
            expect(TokenType::IDENTIFIER, "Expected variable name");
            string varName = tokens[pos - 1].value;
            expect(TokenType::ASSIGN, "Expected '='");
            auto start = parseExpression();

            bool isDownTo = false;
            if (cur().type == TokenType::TO) {
                adv();
                isDownTo = false;
            }
            else if (cur().type == TokenType::DOWNTO) {
                adv();
                isDownTo = true;
            }
            else {
                throw runtime_error("Expected 'to' or 'downto'");
            }

            auto end = parseExpression();
            expect(TokenType::THEN, "Expected 'then'");
            expect(TokenType::COLON, "Expected ':'");

            auto forStmt = make_unique<ForStmt>();
            forStmt->varName = varName;
            forStmt->start = move(start);
            forStmt->end = move(end);
            forStmt->isDownTo = isDownTo;
            forStmt->body = parseBlock(true);
            return forStmt;
        }

        if (cur().type == TokenType::FUNC) {
            adv();
            expect(TokenType::IDENTIFIER, "Expected function name");
            string name = tokens[pos - 1].value;
            expect(TokenType::LPAREN, "Expected '('");

            vector<string> params;
            if (cur().type != TokenType::RPAREN) {
                expect(TokenType::IDENTIFIER, "Expected parameter name");
                params.push_back(tokens[pos - 1].value);
                while (cur().type == TokenType::COMMA) {
                    adv();
                    expect(TokenType::IDENTIFIER, "Expected parameter name");
                    params.push_back(tokens[pos - 1].value);
                }
            }
            expect(TokenType::RPAREN, "Expected ')'");
            expect(TokenType::THEN, "Expected 'then'");
            expect(TokenType::COLON, "Expected ':'");

            auto func = make_unique<FuncDefStmt>();
            func->name = name;
            func->params = params;
            func->body = parseBlock(true);
            return func;
        }

        if (cur().type == TokenType::RETURN) {
            adv();
            auto expr = parseExpression();
            return make_unique<ReturnStmt>(move(expr));
        }

        if (cur().type == TokenType::DEF) {
            adv();
            expect(TokenType::IDENTIFIER, "Expected macro name");
            string name = tokens[pos - 1].value;
            expect(TokenType::LPAREN, "Expected '('");

            vector<string> params;
            if (cur().type != TokenType::RPAREN) {
                expect(TokenType::IDENTIFIER, "Expected parameter name");
                params.push_back(tokens[pos - 1].value);
                while (cur().type == TokenType::COMMA) {
                    adv();
                    expect(TokenType::IDENTIFIER, "Expected parameter name");
                    params.push_back(tokens[pos - 1].value);
                }
            }
            expect(TokenType::RPAREN, "Expected ')'");

            auto body = parseExpression();
            auto def = make_unique<VarStmt>(name, move(body));
            return def;
        }

        // 变量声明 vrb
        if (cur().type == TokenType::VRB) {
            adv();
            expect(TokenType::IDENTIFIER, "Expected variable name");
            string name = tokens[pos - 1].value;
            expect(TokenType::ASSIGN, "Expected '='");
            auto expr = parseExpression();
            return make_unique<VarStmt>(name, move(expr));
        }

        if (cur().type == TokenType::PUSH) {
            adv();
            expect(TokenType::LPAREN, "Expected '('");
            expect(TokenType::IDENTIFIER, "Expected array name");
            string arrName = tokens[pos - 1].value;
            expect(TokenType::COMMA, "Expected ','");
            auto value = parseExpression();
            expect(TokenType::RPAREN, "Expected ')'");
            return make_unique<PushStmt>(arrName, move(value));
        }

        if (cur().type == TokenType::POP) {
            adv();
            expect(TokenType::LPAREN, "Expected '('");
            expect(TokenType::IDENTIFIER, "Expected array name");
            string arrName = tokens[pos - 1].value;
            expect(TokenType::COMMA, "Expected ','");
            expect(TokenType::IDENTIFIER, "Expected variable name");
            string resultVar = tokens[pos - 1].value;
            expect(TokenType::RPAREN, "Expected ')'");
            return make_unique<PopStmt>(arrName, resultVar);
        }

        if (cur().type == TokenType::LEN) {
            adv();
            expect(TokenType::LPAREN, "Expected '('");
            expect(TokenType::IDENTIFIER, "Expected array name");
            string arrName = tokens[pos - 1].value;
            expect(TokenType::COMMA, "Expected ','");
            expect(TokenType::IDENTIFIER, "Expected variable name");
            string resultVar = tokens[pos - 1].value;
            expect(TokenType::RPAREN, "Expected ')'");
            return make_unique<LenStmt>(arrName, resultVar);
        }

        if (cur().type == TokenType::IDENTIFIER) {
            string name = cur().value;

            if (pos + 1 < tokens.size() && tokens[pos + 1].type == TokenType::LBRACKET) {
                adv();
                adv();
                auto index = parseExpression();
                expect(TokenType::RBRACKET, "Expected ']'");
                expect(TokenType::ASSIGN, "Expected '='");
                auto value = parseExpression();
                return make_unique<ArrayAssignStmt>(name, move(index), move(value));
            }

            if (pos + 1 < tokens.size() && tokens[pos + 1].type == TokenType::ASSIGN) {
                adv();
                adv();
                auto expr = parseExpression();
                return make_unique<AssignStmt>(name, move(expr));
            }
        }

        if (cur().type == TokenType::PRINT) {
            adv();
            expect(TokenType::COLON, "Expected ':'");
            auto ps = make_unique<PrintStmt>();

            auto parsePrintItem = [&]() {
                if (cur().type == TokenType::ENDL) {
                    ps->add(make_unique<StringExpr>("\n"));
                    adv();
                }
                else if (cur().type == TokenType::STRING) {
                    ps->add(make_unique<StringExpr>(cur().value));
                    adv();
                }
                else {
                    ps->add(parseExpression());
                }
                };

            parsePrintItem();
            while (cur().type == TokenType::PLUS) {
                adv();
                parsePrintItem();
            }
            return ps;
        }

        if (cur().type == TokenType::IF) {
            adv();
            expect(TokenType::LPAREN, "Expected '('");
            auto cond = parseExpression();
            expect(TokenType::RPAREN, "Expected ')'");
            expect(TokenType::THEN, "Expected 'then'");
            expect(TokenType::COLON, "Expected ':'");

            auto ifs = make_unique<IfStmt>();
            ifs->condition = move(cond);

            if (cur().type == TokenType::LBRACE) {
                ifs->thenBody = parseBlock(true);
            }
            else {
                ifs->thenBody.push_back(parseSingleStatement());
            }

            if (cur().type == TokenType::ELSE) {
                adv();
                expect(TokenType::COLON, "Expected ':'");
                if (cur().type == TokenType::LBRACE) {
                    ifs->elseBody = parseBlock(true);
                }
                else {
                    ifs->elseBody.push_back(parseSingleStatement());
                }
            }
            return ifs;
        }

        if (cur().type == TokenType::WHILE) {
            adv();
            expect(TokenType::LPAREN, "Expected '('");
            auto cond = parseExpression();
            expect(TokenType::RPAREN, "Expected ')'");
            expect(TokenType::THEN, "Expected 'then'");
            expect(TokenType::COLON, "Expected ':'");

            auto ws = make_unique<WhileStmt>();
            ws->condition = move(cond);
            ws->body = parseBlock(true);
            return ws;
        }

        if (cur().type == TokenType::BREAK) {
            adv();
            return make_unique<BreakStmt>();
        }

        if (cur().type == TokenType::CONTINUE) {
            adv();
            return make_unique<ContinueStmt>();
        }

        throw runtime_error("Unknown statement: " + cur().value);
    }

public:
    Parser(const vector<Token>& tok, const string& file = "") : tokens(tok), pos(0), currentFile(file) {}

    vector<unique_ptr<Stmt>> parse() {
        if (debugMode) {
            cout << "[DEBUG Parser] Starting parse, token count: " << tokens.size() << endl;
            if (tokens.size() > 0) {
                cout << "[DEBUG Parser] First token: " << tokenTypeToString(tokens[0].type) << " (" << tokens[0].value << ")" << endl;
            }
        }

        vector<unique_ptr<Stmt>> stmts;
        while (pos < tokens.size() && tokens[pos].type != TokenType::END) {
            if (debugMode) {
                cout << "[DEBUG Parser] Parsing statement " << (stmts.size() + 1)
                    << ", token " << pos << ": " << tokenTypeToString(tokens[pos].type)
                    << " (" << tokens[pos].value << ")" << endl;
            }
            stmts.push_back(parseStatement());
        }

        if (debugMode) {
            cout << "[DEBUG Parser] Total statements parsed: " << stmts.size() << endl;
        }

        return stmts;
    }
};

// ============================================================================
// Interpreter
// ============================================================================

class Interpreter {
private:
    static unordered_map<string, Value> globals;
    vector<vector<unique_ptr<Stmt>>> importedStmts;
    static unordered_map<string, FuncDefStmt*> functions;
    vector<Frame> frames;
    vector<string> importedFiles;

    bool isTrue(const Value& v) {
        if (v.type == Value::BOOL) return v.boolean;
        if (v.type == Value::NUMBER) return v.num != 0;
        if (v.type == Value::STRING) return !v.str->empty();
        if (v.type == Value::ARRAY) return v.arr->size() > 0;
        return false;
    }

    unordered_map<string, Value>& currentVars() {
        if (frames.empty()) return globals;
        return frames.back().vars;
    }

    Value eval(Expr* e) {
        if (auto n = dynamic_cast<NumberExpr*>(e)) return Value(n->value);
        if (auto s = dynamic_cast<StringExpr*>(e)) return Value(s->value);
        if (auto b = dynamic_cast<BoolExpr*>(e)) return Value(b->value);
        if (auto v = dynamic_cast<VariableExpr*>(e)) {
            auto& vars = currentVars();
            if (vars.find(v->name) != vars.end()) return vars[v->name];
            if (globals.find(v->name) != globals.end()) return globals[v->name];
            throw runtime_error("Undefined variable: " + v->name);
        }

        if (auto call = dynamic_cast<CallExpr*>(e)) {
            auto it = functions.find(call->name);
            if (it == functions.end()) {
                throw runtime_error("Undefined function: " + call->name);
            }
            FuncDefStmt* func = it->second;
            if (call->args.size() != func->params.size()) {
                throw runtime_error("Parameter count mismatch: " + call->name +
                    " expected " + to_string(func->params.size()) +
                    " got " + to_string(call->args.size()));
            }

            Frame frame;
            for (size_t i = 0; i < func->params.size(); i++) {
                frame.vars[func->params[i]] = eval(call->args[i].get());
            }
            frames.push_back(frame);

            try {
                for (auto& stmt : func->body) {
                    exec(stmt.get());
                }
            }
            catch (const ReturnException& ret) {
                frames.pop_back();
                return ret.value;
            }

            frames.pop_back();
            return Value();
        }

        if (auto a = dynamic_cast<ArrayExpr*>(e)) {
            vector<Value> arr;
            for (auto& elem : a->elements) {
                arr.push_back(eval(elem.get()));
            }
            return Value(arr);
        }

        if (auto ai = dynamic_cast<ArrayIndexExpr*>(e)) {
            auto& vars = currentVars();
            Value arr;
            if (vars.find(ai->name) != vars.end()) arr = vars[ai->name];
            else if (globals.find(ai->name) != globals.end()) arr = globals[ai->name];
            else throw runtime_error("Undefined variable: " + ai->name);

            if (arr.type != Value::ARRAY) throw runtime_error(ai->name + " is not an array");
            int idx = (int)eval(ai->index.get()).num;
            if (idx < 0 || idx >= (int)arr.arr->size()) throw runtime_error("Array index out of bounds");
            return (*arr.arr)[idx];
        }

        if (auto b = dynamic_cast<BinaryExpr*>(e)) {
            Value left = eval(b->left.get());
            Value right = eval(b->right.get());
            if (left.type == Value::STRING || right.type == Value::STRING) {
                return Value(left.toString() + right.toString());
            }
            double l = left.num, r = right.num;
            switch (b->op) {
            case '+': return Value(l + r);
            case '-': return Value(l - r);
            case '*': return Value(l * r);
            case '/': if (r == 0) throw runtime_error("Division by zero"); return Value(l / r);
            case '%': {
                int intL = (int)l;
                int intR = (int)r;
                if (intR == 0) throw runtime_error("Modulo by zero");
                return Value((double)(intL % intR));
            }
            default: throw runtime_error("Unknown operator");
            }
        }
        if (auto c = dynamic_cast<CompareExpr*>(e)) {
            Value leftVal = eval(c->left.get());
            Value rightVal = eval(c->right.get());
            double l, r;

            // Convert values to numbers for comparison
            if (leftVal.type == Value::BOOL) l = leftVal.boolean ? 1.0 : 0.0;
            else l = leftVal.num;
            if (rightVal.type == Value::BOOL) r = rightVal.boolean ? 1.0 : 0.0;
            else r = rightVal.num;
            if (c->op == ">") return Value(l > r);
            if (c->op == "<") return Value(l < r);
            if (c->op == ">=") return Value(l >= r);
            if (c->op == "<=") return Value(l <= r);
            if (c->op == "==") return Value(l == r);
            if (c->op == "!=") return Value(l != r);
        }
        if (auto l = dynamic_cast<LogicalExpr*>(e)) {
            bool left = isTrue(eval(l->left.get()));
            bool right = isTrue(eval(l->right.get()));
            if (l->op == "and") return Value(left && right);
            if (l->op == "or") return Value(left || right);
        }
        throw runtime_error("Invalid expression");
    }

    void exec(Stmt* s) {
        auto& vars = currentVars();

        if (auto vs = dynamic_cast<VarStmt*>(s)) {
            vars[vs->name] = eval(vs->value.get());
            if (debugMode) {
                cout << "[DEBUG] Variable declared: " << vs->name << " = " << vars[vs->name].toString() << endl;
            }
        }
        else if (auto as = dynamic_cast<AssignStmt*>(s)) {
            if (vars.find(as->name) != vars.end()) {
                vars[as->name] = eval(as->value.get());
            }
            else if (globals.find(as->name) != globals.end()) {
                globals[as->name] = eval(as->value.get());
            }
            else {
                throw runtime_error("Undefined variable: " + as->name);
            }
            if (debugMode) {
                cout << "[DEBUG] Variable assigned: " << as->name << " = " << vars[as->name].toString() << endl;
            }
        }
        else if (auto sc = dynamic_cast<ScanStmt*>(s)) {
            string input;
            getline(cin, input);
            vars[sc->varName] = Value(input);
            if (debugMode) {
                cout << "[DEBUG] Scanned input: " << input << " -> " << sc->varName << endl;
            }
        }
        else if (auto scmd = dynamic_cast<SysCommandStmt*>(s)) {
            int result = system(scmd->command.c_str());
            if (debugMode) {
                cout << "[DEBUG] System command: " << scmd->command << " (result: " << result << ")" << endl;
            }
        }
        else if (auto imp = dynamic_cast<ImportStmt*>(s)) {
            string filename = imp->filename;

            if (find(importedFiles.begin(), importedFiles.end(), filename) != importedFiles.end()) {
                if (debugMode) cout << "[DEBUG] Already imported: " << filename << endl;
                return;
            }
            importedFiles.push_back(filename);

            string fullPath;
            if (filesystem::exists(filename)) {
                fullPath = filename;
            }
            else if (filesystem::exists(filename + ".mind")) {
                fullPath = filename + ".mind";
            }
            else {
                throw runtime_error("File not found: " + filename);
            }

            if (debugMode) cout << "[DEBUG] Importing file: " << fullPath << endl;

            string code = readFile(fullPath);
            Lexer lexer(code);
            auto tokens = lexer.tokenize();

            if (debugMode) {
                cout << "[DEBUG] Tokens from " << filename << ":" << endl;
                for (const auto& tok : tokens) {
                    if (tok.type != TokenType::END && tok.type != TokenType::COMMENT) {
                        cout << "  " << tokenTypeToString(tok.type) << ": " << tok.value << endl;
                    }
                }
            }

            Parser parser(tokens, filename);
            auto stmts = parser.parse();

            if (debugMode) cout << "[DEBUG] Parsed " << stmts.size() << " statements from " << filename << endl;

            for (auto& stmt : stmts) {
                exec(stmt.get());
            }

            importedStmts.push_back(move(stmts));

            if (debugMode) cout << "[DEBUG] Import complete: " << filename << endl;
        }
        else if (auto fs = dynamic_cast<ForStmt*>(s)) {
            double startVal = eval(fs->start.get()).num;
            double endVal = eval(fs->end.get()).num;

            vars[fs->varName] = Value(startVal);

            if (!fs->isDownTo) {
                for (double i = startVal; i <= endVal; i++) {
                    vars[fs->varName] = Value(i);
                    try {
                        for (auto& stmt : fs->body) exec(stmt.get());
                    }
                    catch (const BreakException&) { break; }
                    catch (const ContinueException&) { continue; }
                }
            }
            else {
                for (double i = startVal; i >= endVal; i--) {
                    vars[fs->varName] = Value(i);
                    try {
                        for (auto& stmt : fs->body) exec(stmt.get());
                    }
                    catch (const BreakException&) { break; }
                    catch (const ContinueException&) { continue; }
                }
            }

            vars.erase(fs->varName);
        }
        else if (auto aa = dynamic_cast<ArrayAssignStmt*>(s)) {
            Value arr;
            if (vars.find(aa->name) != vars.end()) arr = vars[aa->name];
            else if (globals.find(aa->name) != globals.end()) arr = globals[aa->name];
            else throw runtime_error("Undefined variable: " + aa->name);

            if (arr.type != Value::ARRAY) throw runtime_error(aa->name + " is not an array");
            int idx = (int)eval(aa->index.get()).num;
            if (idx < 0 || idx >= (int)arr.arr->size()) throw runtime_error("Array index out of bounds");
            (*arr.arr)[idx] = eval(aa->value.get());
            if (vars.find(aa->name) != vars.end()) vars[aa->name] = arr;
            else globals[aa->name] = arr;
        }
        else if (auto ps = dynamic_cast<PushStmt*>(s)) {
            Value arr;
            if (vars.find(ps->arrName) != vars.end()) arr = vars[ps->arrName];
            else if (globals.find(ps->arrName) != globals.end()) arr = globals[ps->arrName];
            else throw runtime_error("Undefined variable: " + ps->arrName);

            if (arr.type != Value::ARRAY) throw runtime_error(ps->arrName + " is not an array");
            arr.arr->push_back(eval(ps->value.get()));
            if (vars.find(ps->arrName) != vars.end()) vars[ps->arrName] = arr;
            else globals[ps->arrName] = arr;
        }
        else if (auto ps = dynamic_cast<PopStmt*>(s)) {
            Value arr;
            if (vars.find(ps->arrName) != vars.end()) arr = vars[ps->arrName];
            else if (globals.find(ps->arrName) != globals.end()) arr = globals[ps->arrName];
            else throw runtime_error("Undefined variable: " + ps->arrName);

            if (arr.type != Value::ARRAY) throw runtime_error(ps->arrName + " is not an array");
            if (arr.arr->empty()) throw runtime_error("Cannot pop from empty array");
            Value result = arr.arr->back();
            arr.arr->pop_back();
            if (vars.find(ps->arrName) != vars.end()) vars[ps->arrName] = arr;
            else globals[ps->arrName] = arr;
            vars[ps->resultVar] = result;
        }
        else if (auto ls = dynamic_cast<LenStmt*>(s)) {
            Value arr;
            if (vars.find(ls->arrName) != vars.end()) arr = vars[ls->arrName];
            else if (globals.find(ls->arrName) != globals.end()) arr = globals[ls->arrName];
            else throw runtime_error("Undefined variable: " + ls->arrName);

            if (arr.type != Value::ARRAY) throw runtime_error(ls->arrName + " is not an array");
            vars[ls->resultVar] = Value((double)arr.arr->size());
        }
        else if (auto fd = dynamic_cast<FuncDefStmt*>(s)) {
            functions[fd->name] = fd;
            if (debugMode) {
                cout << "[DEBUG] Function defined: " << fd->name << "(";
                for (size_t i = 0; i < fd->params.size(); i++) {
                    if (i > 0) cout << ", ";
                    cout << fd->params[i];
                }
                cout << ")" << endl;
            }
        }
        else if (auto rs = dynamic_cast<ReturnStmt*>(s)) {
            throw ReturnException(eval(rs->value.get()));
        }
        else if (auto ps = dynamic_cast<PrintStmt*>(s)) {
            for (auto& item : ps->items) cout << eval(item.get()).toString();
        }
        else if (auto ifs = dynamic_cast<IfStmt*>(s)) {
            if (isTrue(eval(ifs->condition.get()))) {
                for (auto& stmt : ifs->thenBody) exec(stmt.get());
            }
            else {
                for (auto& stmt : ifs->elseBody) exec(stmt.get());
            }
        }
        else if (auto ws = dynamic_cast<WhileStmt*>(s)) {
            while (isTrue(eval(ws->condition.get()))) {
                try {
                    for (auto& stmt : ws->body) exec(stmt.get());
                }
                catch (const BreakException&) { break; }
                catch (const ContinueException&) { continue; }
            }
        }
        else if (dynamic_cast<BreakStmt*>(s)) throw BreakException();
        else if (dynamic_cast<ContinueStmt*>(s)) throw ContinueException();
    }

public:
    void execute(const vector<unique_ptr<Stmt>>& stmts) {
        for (auto& stmt : stmts) exec(stmt.get());
    }
};

// 静态成员定义
unordered_map<string, Value> Interpreter::globals;
unordered_map<string, FuncDefStmt*> Interpreter::functions;

// ============================================================================
// Utility Functions
// ============================================================================

static string readFile(const string& filename) {
    ifstream file(filename);
    if (!file.is_open()) throw runtime_error("Cannot open file: " + filename);
    stringstream buf;
    buf << file.rdbuf();
    return buf.str();
}

static void fileMode(const string& filename) {
    try {
        if (debugMode) cout << "[DEBUG] Reading file: " << filename << endl;

        string code = readFile(filename);
        Lexer lexer(code);
        auto tokens = lexer.tokenize();

        if (debugMode) {
            cout << "[DEBUG] Tokens:" << endl;
            for (const auto& tok : tokens) {
                if (tok.type != TokenType::END && tok.type != TokenType::COMMENT) {
                    cout << "  " << tokenTypeToString(tok.type) << ": " << tok.value << endl;
                }
            }
        }

        Parser parser(tokens, filename);
        auto stmts = parser.parse();

        if (debugMode) cout << "[DEBUG] Parsed " << stmts.size() << " statements" << endl;

        Interpreter().execute(stmts);
    }
    catch (const exception& e) {
        cerr << "Error: " << e.what() << endl;
    }
}

static void interactiveMode() {
    cout << "Mindulle v1.0 - Dandelion Programming Language" << endl;
    cout << "Copyright (c) 2026 VortexTech. All rights reserved." << endl;
    cout << "Type 'exit' to quit. Use '\\' at line end to continue." << endl;
    cout << "----------------------------------------" << endl;

    string fullLine;
    string line;
    Interpreter interpreter;

    while (true) {
        if (fullLine.empty()) {
            cout << ">>> ";
        }
        else {
            cout << "... ";
        }

        getline(cin, line);
        if (line == "exit") break;

        bool continueLine = false;
        if (!line.empty()) {
            while (!line.empty() && line.back() == ' ') line.pop_back();
            if (!line.empty() && line.back() == '\\') {
                continueLine = true;
                line.pop_back();
            }
        }

        if (!fullLine.empty() && !line.empty()) fullLine += "\n";
        fullLine += line;

        if (continueLine) continue;
        if (fullLine.empty()) continue;

        try {
            Lexer lexer(fullLine);
            auto tokens = lexer.tokenize();

            if (debugMode) {
                cout << "[DEBUG] Tokens:" << endl;
                for (const auto& tok : tokens) {
                    if (tok.type != TokenType::END && tok.type != TokenType::COMMENT) {
                        cout << "  " << tokenTypeToString(tok.type) << ": " << tok.value << endl;
                    }
                }
            }

            Parser parser(tokens);
            auto stmts = parser.parse();
            interpreter.execute(stmts);
            cout << endl;
        }
        catch (const exception& e) {
            cerr << "Error: " << e.what() << endl;
        }
        fullLine.clear();
    }
}

static void printUsage() {
    cout << "Mindulle v1.0 - Dandelion Programming Language" << endl;
    cout << "Usage:" << endl;
    cout << "  mindulle <file.mind>              - Run script file" << endl;
    cout << "  mindulle <file.mind> -d           - Run with debug output" << endl;
    cout << "  mindulle <file.mind> -wall        - Run with warnings" << endl;
    cout << "  mindulle <file.mind> -d -wall     - Run with debug and warnings" << endl;
    cout << "  mindulle                          - Interactive mode" << endl;
    cout << endl;
}

// ============================================================================
// Main Entry Point
// ============================================================================

int main(int argc, char* argv[]) {
    system("chcp 65001 >nul");
    if (argc >= 2) {
        string arg1 = argv[1];

        if (arg1 == "-h" || arg1 == "--help") {
            printUsage();
            return 0;
        }

        string filename;
        for (int i = 1; i < argc; i++) {
            string arg = argv[i];
            if (arg == "-d") {
                debugMode = true;
                cout << "[DEBUG] Debug mode enabled" << endl;
            }
            else if (arg == "-wall") {
                warningsEnabled = true;
                cout << "[WARNING] Warning mode enabled" << endl;
            }
            else if (filename.empty() && (arg.find(".mind") != string::npos || i == 1)) {
                filename = arg;
            }
        }

        if (!filename.empty()) {
            fileMode(filename);
        }
        else {
            interactiveMode();
        }
    }
    else {
        interactiveMode();
    }
    return 0;
}