// ============================================================================
// Mindulle v2.0.5 - Bytecode Virtual Machine
// Copyright (c) 2026 VortexTech. All rights reserved.
// 
// Mindulle is a lightweight, dynamic, interpreted scripting language
// 
// v2.0.5: Added Bytecode VM for improved performance
//   - AST → Bytecode compiler
//   - Stack-based virtual machine
//   - Frame-based call stack management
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
static bool vmMode = false;

// ============================================================================
// Source location and error reporting (GCC-style)
// ============================================================================

struct SourceLocation {
    string file;
    int line;
    int column;
    SourceLocation() : file("<unknown>"), line(1), column(1) {}
    SourceLocation(const string& f, int l, int c) : file(f), line(l), column(c) {}
};

static vector<string> sourceLines; // Cached source lines for context display
static string currentSourceFile;

static void loadSourceLines(const string& filename) {
    sourceLines.clear();
    currentSourceFile = filename;
    ifstream file(filename);
    if (!file.is_open()) return;
    string line;
    sourceLines.push_back(""); // 1-indexed
    while (getline(file, line)) {
        sourceLines.push_back(line);
    }
}

static const string& getSourceLine(int lineNum) {
    static string empty;
    if (lineNum >= 1 && lineNum < (int)sourceLines.size()) {
        return sourceLines[lineNum];
    }
    empty = "";
    return empty;
}

// Severity levels
enum class DiagSeverity { Error, Warning, Note };

static string severityLabel(DiagSeverity sev) {
    switch (sev) {
    case DiagSeverity::Error:   return "error";
    case DiagSeverity::Warning: return "warning";
    case DiagSeverity::Note:    return "note";
    }
    return "unknown";
}

// Terminal color codes (works on most modern terminals)
static const string COLOR_RED    = "\033[01;31m";
static const string COLOR_YELLOW = "\033[01;35m";
static const string COLOR_BLUE   = "\033[01;34m";
static const string COLOR_GREEN  = "\033[01;32m";
static const string COLOR_BOLD   = "\033[01m";
static const string COLOR_RESET  = "\033[0m";

static void reportDiagnostic(const SourceLocation& loc, DiagSeverity sev, const string& msg, const string& hint = "") {
    // Output: file:line:col: severity: message
    string sevStr = severityLabel(sev);
    string sevColor;
    switch (sev) {
    case DiagSeverity::Error:   sevColor = COLOR_RED; break;
    case DiagSeverity::Warning: sevColor = COLOR_YELLOW; break;
    case DiagSeverity::Note:    sevColor = COLOR_BLUE; break;
    }

    cerr << COLOR_BOLD << loc.file << ":" << loc.line << ":" << loc.column << ": " << sevColor << sevStr << COLOR_RESET << COLOR_BOLD << ": " << msg << COLOR_RESET << endl;

    // Show source line context
    const string& srcLine = getSourceLine(loc.line);
    if (!srcLine.empty()) {
        cerr << "  " << srcLine << endl;

        // Caret pointing at the column
        string caret(loc.column + 1, ' ');
        caret += "^";
        cerr << COLOR_GREEN << "  " << caret << COLOR_RESET << endl;
    }

    // Show hint/help message
    if (!hint.empty()) {
        cerr << COLOR_BLUE << "  help: " << hint << COLOR_RESET << endl;
    }
}

// Global state for error handling
static bool hasError = false;
static vector<pair<SourceLocation, string>> warnings;

// Forward declarations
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
    SourceLocation loc;

    Token() : type(TokenType::INVALID), value(""), line(1), column(1), loc() {}
    Token(TokenType t, const string& v, int l = 1, int c = 1, const string& file = "")
        : type(t), value(v), line(l), column(c), loc(file.empty() ? currentSourceFile : file, l, c) {}
};

class Lexer {
private:
    string source;
    string filename;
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

    Token makeToken(TokenType t, const string& v, int l, int c) {
        return Token(t, v, l, c, filename);
    }

public:
    Lexer(const string& src, const string& file = "") : source(src), filename(file), pos(0), line(1), column(1) {}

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
                tokens.push_back(makeToken(TokenType::NUMBER, readNumber(), line, column));
                continue;
            }

            if (isalpha(c) || c == '_') {
                string id = readIdentifier();
                if (id == "vrb")          tokens.push_back(makeToken(TokenType::VRB, id, line, column));
                else if (id == "print")   tokens.push_back(makeToken(TokenType::PRINT, id, line, column));
                else if (id == "endl")    tokens.push_back(makeToken(TokenType::ENDL, id, line, column));
                else if (id == "if")      tokens.push_back(makeToken(TokenType::IF, id, line, column));
                else if (id == "then")    tokens.push_back(makeToken(TokenType::THEN, id, line, column));
                else if (id == "else")    tokens.push_back(makeToken(TokenType::ELSE, id, line, column));
                else if (id == "while")   tokens.push_back(makeToken(TokenType::WHILE, id, line, column));
                else if (id == "for")     tokens.push_back(makeToken(TokenType::FOR, id, line, column));
                else if (id == "loop")    tokens.push_back(makeToken(TokenType::LOOP, id, line, column));
                else if (id == "to")      tokens.push_back(makeToken(TokenType::TO, id, line, column));
                else if (id == "downto")  tokens.push_back(makeToken(TokenType::DOWNTO, id, line, column));
                else if (id == "and")     tokens.push_back(makeToken(TokenType::AND, id, line, column));
                else if (id == "or")      tokens.push_back(makeToken(TokenType::OR, id, line, column));
                else if (id == "true")    tokens.push_back(makeToken(TokenType::TRUE, id, line, column));
                else if (id == "false")   tokens.push_back(makeToken(TokenType::FALSE, id, line, column));
                else if (id == "break")   tokens.push_back(makeToken(TokenType::BREAK, id, line, column));
                else if (id == "continue") tokens.push_back(makeToken(TokenType::CONTINUE, id, line, column));
                else if (id == "def")     tokens.push_back(makeToken(TokenType::DEF, id, line, column));
                else if (id == "func")    tokens.push_back(makeToken(TokenType::FUNC, id, line, column));
                else if (id == "return")  tokens.push_back(makeToken(TokenType::RETURN, id, line, column));
                else if (id == "push")    tokens.push_back(makeToken(TokenType::PUSH, id, line, column));
                else if (id == "pop")     tokens.push_back(makeToken(TokenType::POP, id, line, column));
                else if (id == "len")     tokens.push_back(makeToken(TokenType::LEN, id, line, column));
                else if (id == "import")  tokens.push_back(makeToken(TokenType::IMPORT, id, line, column));
                else if (id == "scan")    tokens.push_back(makeToken(TokenType::SCAN, id, line, column));
                else if (id == "sys_command") tokens.push_back(makeToken(TokenType::SYS_COMMAND, id, line, column));
                else tokens.push_back(makeToken(TokenType::IDENTIFIER, id, line, column));
                continue;
            }

            if (c == '"') {
                int strLine = line, strCol = column;
                tokens.push_back(makeToken(TokenType::STRING, readString(), strLine, strCol));
                continue;
            }

            if (c == '>' && peek() == '=') { tokens.push_back(makeToken(TokenType::GE, ">=", line, column)); advance(); advance(); continue; }
            if (c == '<' && peek() == '=') { tokens.push_back(makeToken(TokenType::LE, "<=", line, column)); advance(); advance(); continue; }
            if (c == '=' && peek() == '=') { tokens.push_back(makeToken(TokenType::EQ, "==", line, column)); advance(); advance(); continue; }
            if (c == '!' && peek() == '=') { tokens.push_back(makeToken(TokenType::NE, "!=", line, column)); advance(); advance(); continue; }

            switch (c) {
            case '=': tokens.push_back(makeToken(TokenType::ASSIGN, "=", line, column)); break;
            case '+': tokens.push_back(makeToken(TokenType::PLUS, "+", line, column)); break;
            case '-': tokens.push_back(makeToken(TokenType::MINUS, "-", line, column)); break;
            case '*': tokens.push_back(makeToken(TokenType::MULTIPLY, "*", line, column)); break;
            case '/': tokens.push_back(makeToken(TokenType::DIVIDE, "/", line, column)); break;
            case '%': tokens.push_back(makeToken(TokenType::MODULO, "%", line, column)); break;
            case '(': tokens.push_back(makeToken(TokenType::LPAREN, "(", line, column)); break;
            case ')': tokens.push_back(makeToken(TokenType::RPAREN, ")", line, column)); break;
            case '{': tokens.push_back(makeToken(TokenType::LBRACE, "{", line, column)); break;
            case '}': tokens.push_back(makeToken(TokenType::RBRACE, "}", line, column)); break;
            case '[': tokens.push_back(makeToken(TokenType::LBRACKET, "[", line, column)); break;
            case ']': tokens.push_back(makeToken(TokenType::RBRACKET, "]", line, column)); break;
            case ':': tokens.push_back(makeToken(TokenType::COLON, ":", line, column)); break;
            case ',': tokens.push_back(makeToken(TokenType::COMMA, ",", line, column)); break;
            case '>': tokens.push_back(makeToken(TokenType::GT, ">", line, column)); break;
            case '<': tokens.push_back(makeToken(TokenType::LT, "<", line, column)); break;
            default: tokens.push_back(makeToken(TokenType::INVALID, string(1, c), line, column));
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

// Forward declarations for exceptions and frames
struct Frame;
struct BreakException : exception {};
struct ContinueException : exception {};
struct ReturnException : exception {
    Value value;
    ReturnException(const Value& v) : value(v) {}
};

struct Frame {
    unordered_map<string, Value> vars;
};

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

// ============================================================================
// Bytecode VM
// ============================================================================

enum class OpCode : uint8_t {
    // Constants
    OP_CONST_NUM,     // Push number constant
    OP_CONST_STR,     // Push string constant
    OP_CONST_BOOL,    // Push boolean constant
    OP_CONST_ARR,     // Create array from top N stack items

    // Variables
    OP_GET_VAR,       // Push variable value onto stack
    OP_SET_VAR,       // Set variable from top of stack
    OP_GET_GLOBAL,    // Get global variable
    OP_SET_GLOBAL,    // Set global variable

    // Array operations
    OP_GET_INDEX,     // Get array[index]
    OP_SET_INDEX,     // Set array[index] = value
    OP_ARRAY_PUSH,    // Push value to array
    OP_ARRAY_POP,     // Pop value from array
    OP_ARRAY_LEN,     // Get array length

    // Binary operators
    OP_ADD,
    OP_SUB,
    OP_MUL,
    OP_DIV,
    OP_MOD,

    // Comparison operators
    OP_GT,
    OP_LT,
    OP_GE,
    OP_LE,
    OP_EQ,
    OP_NE,

    // Logical operators
    OP_AND,
    OP_OR,
    OP_NOT,

    // Control flow
    OP_JUMP,          // Unconditional jump
    OP_JUMP_IF_FALSE, // Jump if top of stack is false
    OP_JUMP_IF_TRUE,  // Jump if top of stack is true
    OP_LOOP_START,    // Mark loop start (for break/continue)
    OP_LOOP_END,      // Mark loop end

    // Function calls
    OP_CALL,          // Call function with N args
    OP_RETURN,        // Return from function
    OP_FUNC_DEF,      // Define function

    // I/O
    OP_PRINT,         // Print top N stack items
    OP_SCAN,          // Read input into variable
    OP_SYS_COMMAND,   // Execute system command

    // Import
    OP_IMPORT,        // Import module

    // Stack
    OP_POP,           // Pop top of stack
    OP_DUP,           // Duplicate top of stack

    // End
    OP_HALT,          // End execution
};

struct Instruction {
    OpCode op;
    double argNum;      // For numeric arguments
    string argStr;      // For string arguments
    int argInt;         // For integer arguments (jump targets, etc.)

    Instruction(OpCode o) : op(o), argNum(0), argStr(""), argInt(0) {}
    Instruction(OpCode o, double n) : op(o), argNum(n), argStr(""), argInt(0) {}
    Instruction(OpCode o, const string& s) : op(o), argNum(0), argStr(s), argInt(0) {}
    Instruction(OpCode o, int i) : op(o), argNum(0), argStr(""), argInt(i) {}
};

struct FunctionBytecode {
    vector<string> params;
    vector<Instruction> code;
};

struct VMFrame {
    unordered_map<string, Value> vars;
    size_t ip;          // Instruction pointer (for function calls)
    string funcName;
};

class VM {
private:
    vector<Value> stack;
    vector<VMFrame> frames;
    unordered_map<string, Value> globals;
    unordered_map<string, FunctionBytecode> functions;
    vector<Instruction> bytecode;
    vector<string> importedFiles;
    bool running;

    bool isTrue(const Value& v) {
        if (v.type == Value::BOOL) return v.boolean;
        if (v.type == Value::NUMBER) return v.num != 0;
        if (v.type == Value::STRING) return !v.str->empty();
        if (v.type == Value::ARRAY) return v.arr->size() > 0;
        return false;
    }

    Value pop() {
        if (stack.empty()) throw runtime_error("VM stack underflow");
        Value v = move(stack.back());
        stack.pop_back();
        return v;
    }

    void push(const Value& v) { stack.push_back(v); }
    void push(Value&& v) { stack.push_back(move(v)); }

    Value& currentVar(const string& name) {
        if (!frames.empty()) {
            auto it = frames.back().vars.find(name);
            if (it != frames.back().vars.end()) return it->second;
        }
        auto git = globals.find(name);
        if (git != globals.end()) return git->second;
        throw runtime_error("Undefined variable: " + name);
    }

    bool hasVar(const string& name) {
        if (!frames.empty()) {
            if (frames.back().vars.count(name)) return true;
        }
        return globals.count(name) > 0;
    }

    void setVar(const string& name, const Value& v) {
        if (!frames.empty()) {
            auto it = frames.back().vars.find(name);
            if (it != frames.back().vars.end()) {
                it->second = v;
                return;
            }
        }
        auto git = globals.find(name);
        if (git != globals.end()) {
            git->second = v;
        } else {
            // If not found anywhere, set in current scope
            if (!frames.empty()) {
                frames.back().vars[name] = v;
            } else {
                globals[name] = v;
            }
        }
    }

    void setVarGlobal(const string& name, const Value& v) {
        globals[name] = v;
    }

    string opCodeToString(OpCode op) {
        switch (op) {
        case OpCode::OP_CONST_NUM: return "CONST_NUM";
        case OpCode::OP_CONST_STR: return "CONST_STR";
        case OpCode::OP_CONST_BOOL: return "CONST_BOOL";
        case OpCode::OP_CONST_ARR: return "CONST_ARR";
        case OpCode::OP_GET_VAR: return "GET_VAR";
        case OpCode::OP_SET_VAR: return "SET_VAR";
        case OpCode::OP_GET_GLOBAL: return "GET_GLOBAL";
        case OpCode::OP_SET_GLOBAL: return "SET_GLOBAL";
        case OpCode::OP_GET_INDEX: return "GET_INDEX";
        case OpCode::OP_SET_INDEX: return "SET_INDEX";
        case OpCode::OP_ARRAY_PUSH: return "ARRAY_PUSH";
        case OpCode::OP_ARRAY_POP: return "ARRAY_POP";
        case OpCode::OP_ARRAY_LEN: return "ARRAY_LEN";
        case OpCode::OP_ADD: return "ADD";
        case OpCode::OP_SUB: return "SUB";
        case OpCode::OP_MUL: return "MUL";
        case OpCode::OP_DIV: return "DIV";
        case OpCode::OP_MOD: return "MOD";
        case OpCode::OP_GT: return "GT";
        case OpCode::OP_LT: return "LT";
        case OpCode::OP_GE: return "GE";
        case OpCode::OP_LE: return "LE";
        case OpCode::OP_EQ: return "EQ";
        case OpCode::OP_NE: return "NE";
        case OpCode::OP_AND: return "AND";
        case OpCode::OP_OR: return "OR";
        case OpCode::OP_NOT: return "NOT";
        case OpCode::OP_JUMP: return "JUMP";
        case OpCode::OP_JUMP_IF_FALSE: return "JUMP_IF_FALSE";
        case OpCode::OP_JUMP_IF_TRUE: return "JUMP_IF_TRUE";
        case OpCode::OP_LOOP_START: return "LOOP_START";
        case OpCode::OP_LOOP_END: return "LOOP_END";
        case OpCode::OP_CALL: return "CALL";
        case OpCode::OP_RETURN: return "RETURN";
        case OpCode::OP_FUNC_DEF: return "FUNC_DEF";
        case OpCode::OP_PRINT: return "PRINT";
        case OpCode::OP_SCAN: return "SCAN";
        case OpCode::OP_SYS_COMMAND: return "SYS_COMMAND";
        case OpCode::OP_IMPORT: return "IMPORT";
        case OpCode::OP_POP: return "POP";
        case OpCode::OP_DUP: return "DUP";
        case OpCode::OP_HALT: return "HALT";
        default: return "UNKNOWN";
        }
    }

public:
    VM() : running(false) {}

    void load(const vector<Instruction>& code) {
        bytecode = code;
    }

    void addFunction(const string& name, const FunctionBytecode& func) {
        functions[name] = func;
    }

    // Unified instruction execution for a single step
    bool executeInstruction(const vector<Instruction>& code, size_t& ip) {
        if (ip >= code.size()) return false;
        const Instruction& inst = code[ip];

        switch (inst.op) {
        case OpCode::OP_CONST_NUM:
            push(Value(inst.argNum));
            break;
        case OpCode::OP_CONST_STR:
            push(Value(inst.argStr));
            break;
        case OpCode::OP_CONST_BOOL:
            push(Value(inst.argNum != 0));
            break;
        case OpCode::OP_CONST_ARR: {
            int count = (int)inst.argNum;
            vector<Value> arr;
            for (int i = 0; i < count; i++) {
                arr.insert(arr.begin(), pop());
            }
            push(Value(arr));
            break;
        }
        case OpCode::OP_GET_VAR:
            push(currentVar(inst.argStr));
            break;
        case OpCode::OP_SET_VAR:
            setVar(inst.argStr, pop());
            break;
        case OpCode::OP_GET_GLOBAL:
            push(globals[inst.argStr]);
            break;
        case OpCode::OP_SET_GLOBAL:
            setVarGlobal(inst.argStr, pop());
            break;
        case OpCode::OP_GET_INDEX: {
            Value idx = pop();
            Value& arr = currentVar(inst.argStr);
            if (arr.type != Value::ARRAY) throw runtime_error(inst.argStr + " is not an array");
            int i = (int)idx.num;
            if (i < 0 || i >= (int)arr.arr->size()) throw runtime_error("Array index out of bounds");
            push((*arr.arr)[i]);
            break;
        }
        case OpCode::OP_SET_INDEX: {
            Value val = pop();
            Value idx = pop();
            Value& arr = currentVar(inst.argStr);
            if (arr.type != Value::ARRAY) throw runtime_error(inst.argStr + " is not an array");
            int i = (int)idx.num;
            if (i < 0 || i >= (int)arr.arr->size()) throw runtime_error("Array index out of bounds");
            (*arr.arr)[i] = val;
            break;
        }
        case OpCode::OP_ARRAY_PUSH: {
            Value val = pop();
            Value& arr = currentVar(inst.argStr);
            if (arr.type != Value::ARRAY) throw runtime_error(inst.argStr + " is not an array");
            arr.arr->push_back(val);
            break;
        }
        case OpCode::OP_ARRAY_POP: {
            Value& arr = currentVar(inst.argStr);
            if (arr.type != Value::ARRAY) throw runtime_error(inst.argStr + " is not an array");
            if (arr.arr->empty()) throw runtime_error("Cannot pop from empty array");
            Value result = arr.arr->back();
            arr.arr->pop_back();
            push(result);
            break;
        }
        case OpCode::OP_ARRAY_LEN: {
            Value& arr = currentVar(inst.argStr);
            if (arr.type != Value::ARRAY) throw runtime_error(inst.argStr + " is not an array");
            push(Value((double)arr.arr->size()));
            break;
        }
        case OpCode::OP_ADD: {
            Value right = pop(); Value left = pop();
            if (left.type == Value::STRING || right.type == Value::STRING) {
                push(Value(left.toString() + right.toString()));
            } else {
                push(Value(left.num + right.num));
            }
            break;
        }
        case OpCode::OP_SUB: {
            Value right = pop(); Value left = pop();
            push(Value(left.num - right.num));
            break;
        }
        case OpCode::OP_MUL: {
            Value right = pop(); Value left = pop();
            push(Value(left.num * right.num));
            break;
        }
        case OpCode::OP_DIV: {
            Value right = pop(); Value left = pop();
            if (right.num == 0) throw runtime_error("Division by zero");
            push(Value(left.num / right.num));
            break;
        }
        case OpCode::OP_MOD: {
            Value right = pop(); Value left = pop();
            int intL = (int)left.num, intR = (int)right.num;
            if (intR == 0) throw runtime_error("Modulo by zero");
            push(Value((double)(intL % intR)));
            break;
        }
        case OpCode::OP_GT: {
            Value right = pop(); Value left = pop();
            double l = (left.type == Value::BOOL) ? (left.boolean ? 1.0 : 0.0) : left.num;
            double r = (right.type == Value::BOOL) ? (right.boolean ? 1.0 : 0.0) : right.num;
            push(Value(l > r));
            break;
        }
        case OpCode::OP_LT: {
            Value right = pop(); Value left = pop();
            double l = (left.type == Value::BOOL) ? (left.boolean ? 1.0 : 0.0) : left.num;
            double r = (right.type == Value::BOOL) ? (right.boolean ? 1.0 : 0.0) : right.num;
            push(Value(l < r));
            break;
        }
        case OpCode::OP_GE: {
            Value right = pop(); Value left = pop();
            double l = (left.type == Value::BOOL) ? (left.boolean ? 1.0 : 0.0) : left.num;
            double r = (right.type == Value::BOOL) ? (right.boolean ? 1.0 : 0.0) : right.num;
            push(Value(l >= r));
            break;
        }
        case OpCode::OP_LE: {
            Value right = pop(); Value left = pop();
            double l = (left.type == Value::BOOL) ? (left.boolean ? 1.0 : 0.0) : left.num;
            double r = (right.type == Value::BOOL) ? (right.boolean ? 1.0 : 0.0) : right.num;
            push(Value(l <= r));
            break;
        }
        case OpCode::OP_EQ: {
            Value right = pop(); Value left = pop();
            double l = (left.type == Value::BOOL) ? (left.boolean ? 1.0 : 0.0) : left.num;
            double r = (right.type == Value::BOOL) ? (right.boolean ? 1.0 : 0.0) : right.num;
            push(Value(l == r));
            break;
        }
        case OpCode::OP_NE: {
            Value right = pop(); Value left = pop();
            double l = (left.type == Value::BOOL) ? (left.boolean ? 1.0 : 0.0) : left.num;
            double r = (right.type == Value::BOOL) ? (right.boolean ? 1.0 : 0.0) : right.num;
            push(Value(l != r));
            break;
        }
        case OpCode::OP_AND: {
            Value right = pop(); Value left = pop();
            push(Value(isTrue(left) && isTrue(right)));
            break;
        }
        case OpCode::OP_OR: {
            Value right = pop(); Value left = pop();
            push(Value(isTrue(left) || isTrue(right)));
            break;
        }
        case OpCode::OP_NOT: {
            Value v = pop();
            push(Value(!isTrue(v)));
            break;
        }
        case OpCode::OP_JUMP:
            ip = inst.argInt;
            return true; // Don't auto-increment ip
        case OpCode::OP_JUMP_IF_FALSE: {
            Value v = pop();
            if (!isTrue(v)) {
                ip = inst.argInt;
                return true;
            }
            break;
        }
        case OpCode::OP_JUMP_IF_TRUE: {
            Value v = pop();
            if (isTrue(v)) {
                ip = inst.argInt;
                return true;
            }
            break;
        }
        case OpCode::OP_LOOP_START:
        case OpCode::OP_LOOP_END:
            break;
        case OpCode::OP_CALL: {
            int argCount = inst.argInt;
            string funcName = inst.argStr;
            auto it = functions.find(funcName);
            if (it == functions.end()) {
                throw runtime_error("Undefined function: " + funcName);
            }
            const FunctionBytecode& func = it->second;
            if (argCount != (int)func.params.size()) {
                throw runtime_error("Parameter count mismatch: " + funcName);
            }
            vector<Value> args;
            for (int i = argCount - 1; i >= 0; i--) {
                args.push_back(pop());
            }
            VMFrame frame;
            frame.funcName = funcName;
            frame.ip = ip;
            for (int i = 0; i < argCount; i++) {
                frame.vars[func.params[i]] = args[argCount - 1 - i];
            }
            frames.push_back(frame);
            size_t funcIp = 0;
            bool called = executeFunction(func, funcIp);
            frames.pop_back();
            if (called) {
                // Function executed and returned a value on stack
            } else {
                stack.push_back(Value());
            }
            break;
        }
        case OpCode::OP_RETURN: {
            // This should only happen inside executeFunction
            return true;
        }
        case OpCode::OP_FUNC_DEF:
            break;
        case OpCode::OP_PRINT: {
            int count = inst.argInt;
            vector<Value> items;
            for (int i = 0; i < count; i++) {
                items.insert(items.begin(), pop());
            }
            for (auto& item : items) {
                cout << item.toString();
            }
            break;
        }
        case OpCode::OP_SCAN: {
            string input;
            getline(cin, input);
            setVar(inst.argStr, Value(input));
            break;
        }
        case OpCode::OP_SYS_COMMAND: {
            system(inst.argStr.c_str());
            break;
        }
        case OpCode::OP_IMPORT:
            break;
        case OpCode::OP_POP:
            pop();
            break;
        case OpCode::OP_DUP:
            push(stack.back());
            break;
        case OpCode::OP_HALT:
            return false; // Signal to stop
        }
        return true;
    }

    // Execute function bytecode with proper frame management
    // Returns true if a return value was pushed onto the stack
    bool executeFunction(const FunctionBytecode& func, size_t& funcIp) {
        while (funcIp < func.code.size()) {
            const Instruction& inst = func.code[funcIp];
            if (inst.op == OpCode::OP_RETURN) {
                // Return value is already on stack (pushed before RETURN)
                funcIp++;
                return true;
            }
            if (inst.op == OpCode::OP_HALT) {
                return false;
            }
            executeInstruction(func.code, funcIp);
            funcIp++;
        }
        return false;
    }

    void run() {
        running = true;
        size_t ip = 0;

        while (running && ip < bytecode.size()) {
            if (debugMode) {
                cout << "[VM] IP=" << ip << " " << opCodeToString(bytecode[ip].op);
                if (!bytecode[ip].argStr.empty()) cout << " '" << bytecode[ip].argStr << "'";
                else if (bytecode[ip].argInt != 0) cout << " " << bytecode[ip].argInt;
                else if (bytecode[ip].argNum != 0) cout << " " << bytecode[ip].argNum;
                cout << " | stack=[";
                for (size_t i = 0; i < stack.size(); i++) {
                    if (i > 0) cout << ", ";
                    cout << stack[i].toString();
                }
                cout << "]" << endl;
            }

            if (!executeInstruction(bytecode, ip)) {
                running = false;
                return;
            }
            ip++;
        }
    }
};

// ============================================================================
// Compiler (AST → Bytecode)
// ============================================================================

class Compiler {
private:
    vector<Instruction> bytecode;
    unordered_map<string, FunctionBytecode> functions;
    unordered_map<string, Value> globals;
    vector<string> importedFiles;
    
    struct LoopContext {
        int start;            // Loop start position (for continue)
        int endPatchPos;      // Position of exit jump placeholder (for break)
        vector<int> breaks;   // List of break jump positions to patch
        vector<int> continues;// List of continue jump positions to patch
    };
    vector<LoopContext> loopStack;

    void emit(Instruction inst) { bytecode.push_back(inst); }
    void emit(OpCode op) { bytecode.emplace_back(op); }
    void emit(OpCode op, double n) { bytecode.emplace_back(op, n); }
    void emit(OpCode op, const string& s) { bytecode.emplace_back(op, s); }
    void emit(OpCode op, int i) { bytecode.emplace_back(op, i); }
    int here() { return (int)bytecode.size(); }
    void patch(int pos, int target) { if (pos >= 0 && pos < (int)bytecode.size()) bytecode[pos].argInt = target; }

    void patchList(const vector<int>& list, int target) {
        for (int pos : list) patch(pos, target);
    }

public:
    Compiler() {}

    const vector<Instruction>& getBytecode() const { return bytecode; }
    const unordered_map<string, FunctionBytecode>& getFunctions() const { return functions; }

    void compileProgram(const vector<unique_ptr<Stmt>>& stmts) {
        for (auto& stmt : stmts) {
            compileStmt(stmt.get());
        }
        emit(OpCode::OP_HALT);
    }

    void compileExpr(Expr* e) {
        if (auto n = dynamic_cast<NumberExpr*>(e)) {
            emit(OpCode::OP_CONST_NUM, n->value);
        }
        else if (auto s = dynamic_cast<StringExpr*>(e)) {
            emit(OpCode::OP_CONST_STR, s->value);
        }
        else if (auto b = dynamic_cast<BoolExpr*>(e)) {
            emit(OpCode::OP_CONST_BOOL, b->value ? 1.0 : 0.0);
        }
        else if (auto v = dynamic_cast<VariableExpr*>(e)) {
            emit(OpCode::OP_GET_VAR, v->name);
        }
        else if (auto call = dynamic_cast<CallExpr*>(e)) {
            for (auto& arg : call->args) {
                compileExpr(arg.get());
            }
            emit(OpCode::OP_CALL, call->name);
            bytecode.back().argInt = (int)call->args.size();
        }
        else if (auto a = dynamic_cast<ArrayExpr*>(e)) {
            for (auto& elem : a->elements) {
                compileExpr(elem.get());
            }
            emit(OpCode::OP_CONST_ARR, (double)a->elements.size());
        }
        else if (auto ai = dynamic_cast<ArrayIndexExpr*>(e)) {
            compileExpr(ai->index.get());
            emit(OpCode::OP_GET_INDEX, ai->name);
        }
        else if (auto b = dynamic_cast<BinaryExpr*>(e)) {
            compileExpr(b->left.get());
            compileExpr(b->right.get());
            switch (b->op) {
            case '+': emit(OpCode::OP_ADD); break;
            case '-': emit(OpCode::OP_SUB); break;
            case '*': emit(OpCode::OP_MUL); break;
            case '/': emit(OpCode::OP_DIV); break;
            case '%': emit(OpCode::OP_MOD); break;
            }
        }
        else if (auto c = dynamic_cast<CompareExpr*>(e)) {
            compileExpr(c->left.get());
            compileExpr(c->right.get());
            if (c->op == ">") emit(OpCode::OP_GT);
            else if (c->op == "<") emit(OpCode::OP_LT);
            else if (c->op == ">=") emit(OpCode::OP_GE);
            else if (c->op == "<=") emit(OpCode::OP_LE);
            else if (c->op == "==") emit(OpCode::OP_EQ);
            else if (c->op == "!=") emit(OpCode::OP_NE);
        }
        else if (auto log = dynamic_cast<LogicalExpr*>(e)) {
            compileExpr(log->left.get());
            compileExpr(log->right.get());
            if (log->op == "and") emit(OpCode::OP_AND);
            else if (log->op == "or") emit(OpCode::OP_OR);
        }
    }

    void compileStmt(Stmt* s) {
        if (auto vs = dynamic_cast<VarStmt*>(s)) {
            compileExpr(vs->value.get());
            emit(OpCode::OP_SET_VAR, vs->name);
        }
        else if (auto as = dynamic_cast<AssignStmt*>(s)) {
            compileExpr(as->value.get());
            emit(OpCode::OP_SET_VAR, as->name);
        }
        else if (auto aa = dynamic_cast<ArrayAssignStmt*>(s)) {
            compileExpr(aa->value.get());
            compileExpr(aa->index.get());
            emit(OpCode::OP_SET_INDEX, aa->name);
        }
        else if (auto ps = dynamic_cast<PrintStmt*>(s)) {
            for (auto& item : ps->items) {
                compileExpr(item.get());
            }
            emit(OpCode::OP_PRINT, (int)ps->items.size());
        }
        else if (auto ifs = dynamic_cast<IfStmt*>(s)) {
            compileExpr(ifs->condition.get());
            int falseJump = here();
            emit(OpCode::OP_JUMP_IF_FALSE, 0); // placeholder
            
            for (auto& stmt : ifs->thenBody) {
                compileStmt(stmt.get());
            }
            
            int endJump = here();
            emit(OpCode::OP_JUMP, 0); // placeholder
            
            patch(falseJump, here());
            
            for (auto& stmt : ifs->elseBody) {
                compileStmt(stmt.get());
            }
            
            patch(endJump, here());
        }
        else if (auto ws = dynamic_cast<WhileStmt*>(s)) {
            LoopContext ctx;
            ctx.start = here();
            
            compileExpr(ws->condition.get());
            int exitJump = here();
            emit(OpCode::OP_JUMP_IF_FALSE, 0); // placeholder for exit
            
            loopStack.push_back(ctx);
            
            emit(OpCode::OP_LOOP_START);
            for (auto& stmt : ws->body) {
                compileStmt(stmt.get());
            }
            emit(OpCode::OP_LOOP_END);
            
            // Jump back to condition check
            emit(OpCode::OP_JUMP, loopStack.back().start);
            
            int loopEnd = here();
            
            // Patch the condition's false jump to exit point
            patch(exitJump, loopEnd);
            
            // Patch break jumps to exit point
            for (int bp : loopStack.back().breaks) {
                patch(bp, loopEnd);
            }
            // Patch continue jumps to condition check
            for (int cp : loopStack.back().continues) {
                patch(cp, loopStack.back().start);
            }
            
            loopStack.pop_back();
        }
        else if (auto fs = dynamic_cast<ForStmt*>(s)) {
            // Initialize loop variable
            compileExpr(fs->start.get());
            emit(OpCode::OP_SET_VAR, fs->varName);
            
            LoopContext ctx;
            ctx.start = here();
            
            // Check loop condition
            emit(OpCode::OP_GET_VAR, fs->varName);
            compileExpr(fs->end.get());
            
            if (!fs->isDownTo) {
                // for i = start to end: exit when i > end
                emit(OpCode::OP_GT);
            } else {
                // for i = start downto end: exit when i < end
                emit(OpCode::OP_LT);
            }
            
            int exitJump = here();
            emit(OpCode::OP_JUMP_IF_TRUE, 0); // exit loop when condition is true
            ctx.endPatchPos = exitJump;
            
            loopStack.push_back(ctx);
            
            emit(OpCode::OP_LOOP_START);
            for (auto& stmt : fs->body) {
                compileStmt(stmt.get());
            }
            emit(OpCode::OP_LOOP_END);
            
            // Increment/decrement position (for continue jumps)
            int incPos = here();
            emit(OpCode::OP_GET_VAR, fs->varName);
            emit(OpCode::OP_CONST_NUM, 1.0);
            if (!fs->isDownTo) {
                emit(OpCode::OP_ADD);
            } else {
                emit(OpCode::OP_SUB);
            }
            emit(OpCode::OP_SET_VAR, fs->varName);
            
            // Jump back to condition check
            emit(OpCode::OP_JUMP, loopStack.back().start);
            
            int loopEnd = here();
            
            // Patch exit jump
            patch(exitJump, loopEnd);
            
            // Patch break jumps to exit point
            for (int bp : loopStack.back().breaks) {
                patch(bp, loopEnd);
            }
            // Patch continue jumps to increment
            for (int cp : loopStack.back().continues) {
                patch(cp, incPos);
            }
            
            loopStack.pop_back();
        }
        else if (auto ps = dynamic_cast<PushStmt*>(s)) {
            compileExpr(ps->value.get());
            emit(OpCode::OP_ARRAY_PUSH, ps->arrName);
        }
        else if (auto ps = dynamic_cast<PopStmt*>(s)) {
            emit(OpCode::OP_ARRAY_POP, ps->arrName);
            emit(OpCode::OP_SET_VAR, ps->resultVar);
        }
        else if (auto ls = dynamic_cast<LenStmt*>(s)) {
            emit(OpCode::OP_ARRAY_LEN, ls->arrName);
            emit(OpCode::OP_SET_VAR, ls->resultVar);
        }
        else if (auto fd = dynamic_cast<FuncDefStmt*>(s)) {
            FunctionBytecode funcCode;
            funcCode.params = fd->params;
            
            Compiler funcCompiler;
            for (auto& stmt : fd->body) {
                funcCompiler.compileStmt(stmt.get());
            }
            funcCompiler.emit(OpCode::OP_HALT);
            
            funcCode.code = funcCompiler.getBytecode();
            functions[fd->name] = funcCode;
            
            emit(OpCode::OP_FUNC_DEF, fd->name);
        }
        else if (auto rs = dynamic_cast<ReturnStmt*>(s)) {
            if (rs->value) {
                compileExpr(rs->value.get());
            } else {
                // Bare return with no value
                emit(OpCode::OP_CONST_NUM, 0.0);
            }
            emit(OpCode::OP_RETURN);
        }
        else if (auto sc = dynamic_cast<ScanStmt*>(s)) {
            emit(OpCode::OP_SCAN, sc->varName);
        }
        else if (auto scmd = dynamic_cast<SysCommandStmt*>(s)) {
            emit(OpCode::OP_SYS_COMMAND, scmd->command);
        }
        else if (auto imp = dynamic_cast<ImportStmt*>(s)) {
            emit(OpCode::OP_IMPORT, imp->filename);
        }
        else if (dynamic_cast<BreakStmt*>(s)) {
            if (!loopStack.empty()) {
                emit(OpCode::OP_JUMP, 0);
                loopStack.back().breaks.push_back(here() - 1);
            }
        }
        else if (dynamic_cast<ContinueStmt*>(s)) {
            if (!loopStack.empty()) {
                emit(OpCode::OP_JUMP, 0);
                loopStack.back().continues.push_back(here() - 1);
            }
        }
    }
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

    [[noreturn]] void error(const SourceLocation& loc, const string& msg, const string& hint = "") {
        hasError = true;
        reportDiagnostic(loc, DiagSeverity::Error, msg, hint);
        throw runtime_error("parse error");
    }

    void expect(TokenType type, const string& msg, const string& hint = "") {
        if (cur().type != type) {
            hasError = true;
            string got = (cur().type == TokenType::END) ? "end of file" : tokenTypeToString(cur().type) + " '" + cur().value + "'";
            SourceLocation loc = cur().loc;
            reportDiagnostic(loc, DiagSeverity::Error, msg + " (got " + got + ")", hint);
            throw runtime_error("parse error");
        }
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
        SourceLocation loc = cur().loc;
        hasError = true;
        reportDiagnostic(loc, DiagSeverity::Error, "syntax error: unexpected '" + cur().value + "'");
        throw runtime_error("parse error");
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
                SourceLocation loc = cur().loc;
                reportDiagnostic(loc, DiagSeverity::Error, "sys_command requires a string command");
                throw runtime_error("parse error");
            }
            string command = cur().value;
            adv();
            expect(TokenType::RPAREN, "Expected ')'");
            return make_unique<SysCommandStmt>(command);
        }

        if (cur().type == TokenType::IMPORT) {
            adv();
            if (cur().type != TokenType::STRING) {
                SourceLocation loc = cur().loc;
                reportDiagnostic(loc, DiagSeverity::Error, "import requires a filename");
                throw runtime_error("parse error");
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
                SourceLocation loc = cur().loc;
                reportDiagnostic(loc, DiagSeverity::Error, "expected 'to' or 'downto' in for loop", "use 'for i = 1 to 10' or 'for i = 10 downto 1'");
                throw runtime_error("parse error");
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

        SourceLocation loc = cur().loc;
        reportDiagnostic(loc, DiagSeverity::Error, "unknown statement '" + cur().value + "'", "valid statements include: vrb, print, if, while, for, func, return, push, pop, len, import, scan, sys_command");
        throw runtime_error("parse error");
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
    // Load source lines for context display
    loadSourceLines(filename);
    hasError = false;

    try {
        if (debugMode) cout << "[DEBUG] Reading file: " << filename << endl;

        string code = readFile(filename);
        Lexer lexer(code, filename);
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

        if (vmMode) {
            // VM mode: compile to bytecode and execute
            // First, resolve imports by parsing and prepending imported file statements
            vector<unique_ptr<Stmt>> allStmts;
            vector<string> importedFiles;
            
            for (auto& stmt : stmts) {
                if (auto imp = dynamic_cast<ImportStmt*>(stmt.get())) {
                    string impFile = imp->filename;
                    if (find(importedFiles.begin(), importedFiles.end(), impFile) == importedFiles.end()) {
                        importedFiles.push_back(impFile);
                        
                        string fullPath;
                        if (filesystem::exists(impFile)) {
                            fullPath = impFile;
                        }
                        else if (filesystem::exists(impFile + ".mind")) {
                            fullPath = impFile + ".mind";
                        }
                        else {
                            SourceLocation loc(filename, 0, 0);
                            reportDiagnostic(loc, DiagSeverity::Error, "File not found: " + impFile);
                            throw runtime_error("import error");
                        }
                        
                        // Load and parse imported file
                        loadSourceLines(fullPath);
                        string impCode = readFile(fullPath);
                        Lexer impLexer(impCode, fullPath);
                        auto impTokens = impLexer.tokenize();
                        Parser impParser(impTokens, fullPath);
                        auto impStmts = impParser.parse();
                        
                        for (auto& s : impStmts) {
                            allStmts.push_back(move(s));
                        }
                    }
                } else {
                    allStmts.push_back(move(stmt));
                }
            }

            if (debugMode) cout << "[DEBUG] Compiling to bytecode..." << endl;
            Compiler compiler;
            compiler.compileProgram(allStmts);
            
            if (debugMode) {
                cout << "[DEBUG] Bytecode instructions: " << compiler.getBytecode().size() << endl;
            }
            
            VM vm;
            vm.load(compiler.getBytecode());
            vm.run();
        } else {
            // Interpreter mode: execute AST directly
            Interpreter().execute(stmts);
        }
    }
    catch (const exception& e) {
        // Only print if error wasn't already reported via reportDiagnostic
        if (!hasError || string(e.what()) != "parse error") {
            SourceLocation loc(filename, 0, 0);
            reportDiagnostic(loc, DiagSeverity::Error, e.what());
        }
        // Print summary
        cerr << COLOR_BOLD << filename << ": " << COLOR_RED << "fatal error: compilation failed" << COLOR_RESET << endl;
    }
}

static void interactiveMode() {
    cout << "Mindulle v2.0.5 - Dandelion Programming Language" << endl;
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
            if (!hasError) {
                SourceLocation loc("<stdin>", 0, 0);
                reportDiagnostic(loc, DiagSeverity::Error, e.what());
            }
        }
        hasError = false;
        fullLine.clear();
    }
}

static void printUsage() {
    cout << "Mindulle v2.0.5 - Dandelion Programming Language" << endl;
    cout << "Copyright (c) 2026 VortexTech. All rights reserved." << endl;
    cout << endl;
    cout << "Usage:" << endl;
    cout << "  mindulle <file.mind>              - Run script file (interpreter mode)" << endl;
    cout << "  mindulle <file.mind> -vm          - Run script file (VM mode)" << endl;
    cout << "  mindulle <file.mind> -d           - Run with debug output" << endl;
    cout << "  mindulle <file.mind> -wall        - Run with warnings" << endl;
    cout << "  mindulle <file.mind> -vm -d       - Run VM with debug output" << endl;
    cout << "  mindulle                          - Interactive mode" << endl;
    cout << endl;
    cout << "Modes:" << endl;
    cout << "  Interpreter  - Direct AST execution (default)" << endl;
    cout << "  VM           - Bytecode compilation + virtual machine" << endl;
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
            else if (arg == "-vm") {
                vmMode = true;
                cout << "[VM] Bytecode VM mode enabled" << endl;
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
