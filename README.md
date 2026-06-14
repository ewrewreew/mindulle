# 🌼 Mindulle - Programming Language

A lightweight, dynamic, interpreted scripting language with a bytecode VM, written in C++17.

**Current Version: v2.0.5-pre**

## Features

- **Dynamic typing** - No need to declare variable types
- **Bytecode VM** - Compile to bytecode for ~30% faster execution
- **Dual execution modes** - Interpreter (default) or VM (`-vm` flag)
- **GCC-style errors** - Detailed error messages with source context, colored output, and helpful hints
- **Arrays** - Built-in array support with push/pop/len operations
- **Functions** - Define and call functions with parameters and return values
- **Control flow** - if/else, while, for, loop, break, continue
- **Import system** - Modular code with file imports
- **Interactive mode** - REPL for quick testing
- **Cross-platform** - Works on Windows, Linux, and macOS

## Execution Modes

| Mode | Flag | Description |
|------|------|-------------|
| Interpreter | *(default)* | Direct AST execution |
| VM | `-vm` | Bytecode compilation + virtual machine (~30% faster) |
| Debug | `-d` | Show debug output during execution |
| Warnings | `-wall` | Show compiler warnings |

### Usage

```bash
# Run a script (interpreter mode)
./mindulle script.mind

# Run with VM mode (faster)
./mindulle script.mind -vm

# Debug mode (shows bytecode execution)
./mindulle script.mind -vm -d

# Interactive REPL
./mindulle
```

## Error Reporting

Mindulle provides GCC-style error messages with source context:

```
test.mind:11:9: error: syntax error: unexpected '@'
  vrb y = @invalid
            ^
  help: valid statements include: vrb, print, if, while, for, func, return...
test.mind: fatal error: compilation failed
```

Features:
- **File:line:column** precision
- **Colored output** (error/warning/note)
- **Source code context** with caret pointing to the issue
- **Helpful hints** for common mistakes

## Keywords

| Keyword | Description |
|---------|-------------|
| `vrb` | Variable declaration |
| `print` | Output to console |
| `endl` | Newline |
| `if/then/else` | Conditional branching |
| `while` | While loop |
| `for/to/downto` | For loop |
| `loop` | Repeat N times |
| `def` | Macro definition |
| `func` | Function definition |
| `return` | Return from function |
| `push/pop/len` | Array operations |
| `import` | Import external modules |
| `scan` | Read user input |
| `sys_command` | Execute system commands |
| `and/or` | Logical operators |
| `true/false` | Boolean values |
| `break/continue` | Loop control |

## Quick Start

### Build

```bash
clang++ -std=c++17 -o mindulle mindulle.cpp
# or
g++ -std=c++17 -o mindulle mindulle.cpp
```

### Cross-platform

```bash
# Windows (MSVC)
cl /std:c++17 mindulle.cpp

# Linux / macOS
g++ -std=c++17 -o mindulle mindulle.cpp
clang++ -std=c++17 -o mindulle mindulle.cpp
```

## Language Examples

### Variables and Print
```
vrb x = 42
vrb name = "Mindulle"
print: "Hello " + name + "!" + endl
print: "x = " + x + endl
```

### Arrays
```
vrb arr = [1, 2, 3]
push(arr, 4)
len(arr, length)
print: "Length: " + length + endl
```

### Functions
```
func add(a, b) then: {
    return a + b
}
vrb result = add(3, 5)
```

### Loops
```
// For loop
for i = 1 to 10 then: {
    print: i + endl
}

// While loop
vrb x = 0
while (x < 5) then: {
    x = x + 1
}

// Repeat N times
loop(3) then: {
    print: "Hello!" + endl
}
```

### Import
```
import "math_utils.mind"
vrb result = square(5)
```

## Performance Benchmark

Benchmark: Sum from 1 to 1,000,000

| Mode | Average Time |
|------|-------------|
| Interpreter | ~996 ms |
| VM | ~701 ms |

**VM mode is ~30% faster** due to bytecode compilation and optimized stack-based execution.

## Package Manager (mpm)

Mindulle has a package manager `mpm` with multi-mirror support:

```bash
# Initialize a package
mpm init

# Install a package
mpm install <package-name>

# Search for packages
mpm search <keyword>
```

Package registry: [mindulle-packages](https://github.com/ewrewreew/mindulle-packages)

## License

MIT License - See [LICENSE](LICENSE) for details.

## Copyright

Copyright (c) 2026 VortexTech. All rights reserved.
