# 🌼 Mindulle - Dandelion Programming Language

A lightweight, dynamic, interpreted scripting language written in C++.

## Features

- **Dynamic typing** - No need to declare variable types
- **Arrays** - Built-in array support with push/pop/len operations
- **Functions** - Define and call functions with parameters and return values
- **Control flow** - if/else, while, for, loop, break, continue
- **Import system** - Modular code with file imports
- **Interactive mode** - REPL for quick testing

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

### Run

```bash
# Run a script
./mindulle example.mind

# Debug mode
./mindulle example.mind -d

# Interactive mode
./mindulle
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

## License

MIT License - See [LICENSE](LICENSE) for details.

## Copyright

Copyright (c) 2026 VortexTech. All rights reserved.
