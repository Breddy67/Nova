#  Nova Programming Language

<div align="center">

**A Python-inspired programming language with bytecode VM, 6 data structures, and full control flow - built in C++**

</div>

---

## About Nova

**Nova** is a small programming language with optional type annotations, built from scratch in C++17. It features a custom lexer, parser, AST, bytecode compiler, and stack-based virtual machine.

**Key Features:**
- Python-inspired syntax
- 6 built-in data structures (List, Map, Stack, Queue, Heap, LinkedList)
- Functions with recursion; function-level scope like Python (functions see globals, never their caller's locals)
- Try/Catch/Throw error handling (runtime errors such as division by zero are catchable too)
- Python-style slicing `[start:end:step]`, including negative indices and steps
- Optional type annotations, checked at runtime on every declaration and assignment
- REPL environment that remembers variables and functions between lines
- Bytecode debugging (`--debug` traces every instruction and the stack)

---

##  Quick Start

```bash
git clone https://github.com/Breddy67/Nova.git
cd Nova
g++ -std=c++17 -O2 -Isrc -o nova src/*.cpp src/Bytecode/*.cpp
./nova Tests/EX23.nv          # run a file
./nova                        # start the REPL
./nova --debug Tests/EX23.nv  # run with a bytecode trace on stderr
```

Or with CMake, which also runs the test suite:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
ctest --test-dir build -C Release
```

On Windows with MinGW, add `-G "MinGW Makefiles"` to the first cmake command, and keep MinGW's `bin` folder on PATH so `nova.exe` finds `libstdc++-6.dll`.

### REPL Commands

| Command | Purpose |
|---------|---------|
| `exit` / `quit` | Exit the REPL |
| `debug` | Toggle the bytecode trace |

---

##  Language Syntax

### Variables

```nova
# Dynamic typing
var x = 10
var name = "Nova"

# Type annotations: checked when the code runs, on declaration and on every assignment
number x = 10
string name = "Nova"
bool flag = true
x = "ten"        # error: Type mismatch: 'x' is number, got string
```

An annotation sticks to the variable: a later `var x = ...`, loop init or `catch (x)` must still match it; only a new annotated declaration changes it. A typed declaration without a value gets a default: `number n` is `0`, `stack s` is an empty stack.

### Print

```nova
print("Hello, World!")
print("Numbers:", 10, 20, 30, sep=", ", end="!\n")
debug("Variable x =", x)   # same as print, but to stderr with a [debug] prefix
```

### Control Flow

```nova
if (x > 10) {
    print("big")
} else if (x > 5) {
    print("medium")
} else {
    print("small")
}

loop (i = 0; i < 10; i = i + 1) {
    if (i == 3) continue
    if (i == 8) break
    print(i)
}

while (x > 0) {
    x = x - 1
}

loop (;;) { break }   # every part of loop() is optional
```

`and` / `or` short-circuit, so `x != null and x > 0` is safe.

### Functions (with Recursion)

```nova
fun add(a, b) {
    return a + b
}

fun factorial(n) {
    if (n <= 1) return 1
    return n * factorial(n - 1)
}

print(factorial(5))  # 120
```

Functions are declared at the top level and may be called before their declaration. A function sees global variables and its own parameters and locals, never its caller's locals.

### Error Handling

```nova
try {
    throw("Something went wrong!")
} catch (err) {
    print("Error:", err)
}

try {
    print(10 / 0)
} catch (err) {
    print(err)   # Division by zero
}
```

A `throw` unwinds through function calls to the nearest `catch`. An error with no `catch` stops the program with its line number.

---

##  Data Structures

### Bunch (List)

```nova
var list = {1, 2, 3, 4}
bunch_push(list, 5)
bunch_set(list, 0, 99)   # list[0] is now 99
print(list[0])        # 1
print(list[0:3])      # [1, 2, 3]
print(list[-1])       # 5
print(list[::-1])     # [5, 4, 3, 2, 1]
```

### Map (Dictionary)

```nova
var user = map()
map_set(user, "name", "Alice")
print(map_get(user, "name"))
```

### Stack (LIFO)

```nova
var s = stack()
stack_push(s, 10)
stack_push(s, 20)
print(stack_pop(s))   # 20
```

### Queue (FIFO)

```nova
var q = queue()
queue_enqueue(q, "first")
queue_enqueue(q, "second")
print(queue_dequeue(q))  # first
```

### Heap (Min-Heap)

```nova
var h = heap()
heap_push(h, 5)
heap_push(h, 3)
print(heap_pop(h))    # 3
```

### LinkedList

```nova
var ll = linkedlist()
ll_push_back(ll, 10)
ll_push_front(ll, 20)
print(ll_get(ll, 0))  # 20
```

---

##  Architecture

```
Source -> Lexer -> Tokens -> Parser -> AST -> Compiler -> Bytecode -> VM -> Output
```

| Component | File | Description |
|-----------|------|-------------|
| Lexer | `Lexer.cpp/h` | Tokenizes source code |
| Parser | `Parser.cpp/h` | Recursive descent, builds the AST |
| AST | `AST.h` | AST nodes and the Visitor interface |
| Values | `Value.cpp/h` | Runtime values and the six data structures |
| Environment | `Environment.h` | Variable scopes and type checks |
| Compiler | `Bytecode/BytecodeCompiler.cpp/h` | AST → Bytecode |
| Program | `Bytecode/BytecodeProgram.h` | Code, constants, line table, functions |
| OpCodes | `Bytecode/OpCodes.h` | Instruction set |
| Builtins | `Bytecode/Builtins.cpp/h` | Data structure functions (`bunch_push`, `map_get`, ...) |
| VM | `Bytecode/NovaVM.cpp/h` | Executes bytecode |

---

##  Testing

Each `Tests/<name>.nv` has its expected stdout in `Tests/expected/<name>.expected` (and its expected stderr in `<name>.stderr`, where one exists); `Tests/REPL.in` is a scripted REPL session. `ctest` runs all 36. CI runs them on Linux, macOS and Windows, and once more under AddressSanitizer and UndefinedBehaviorSanitizer.

---

##  Builtins

| Structure | Functions |
|-----------|-----------|
| bunch | `bunch` `bunch_push` `bunch_pop` `bunch_get` `bunch_set` `bunch_size` `bunch_empty` |
| map | `map` `map_set` `map_get` `map_has` `map_size` `map_keys` |
| stack | `stack` `stack_push` `stack_pop` `stack_top` `stack_size` `stack_empty` |
| queue | `queue` `queue_enqueue` `queue_dequeue` `queue_front` `queue_size` `queue_empty` |
| heap | `heap` `heap_push` `heap_pop` `heap_top` `heap_size` `heap_empty` |
| linkedlist | `linkedlist` `ll_push_front` `ll_push_back` `ll_pop_front` `ll_pop_back` `ll_get` `ll_size` `ll_empty` |
| string | `string_size` `string_get` `string_set` |

`string_set` stores the new string back into the variable you passed, because strings are values.

---

##  Limitations

- Numbers are doubles.
- Containers are reference-counted, so a container that contains itself is never freed (it prints as `[...]`).
- No closures and no nested functions.
- No time or memory limits: run untrusted scripts in an OS sandbox.

---

##  Keywords

```
var  number  string  bool  null  bunch  map  stack  queue  heap  linkedlist
fun  return  if  else  loop  while  break  continue  print  debug
try  catch  throw  and  or  not
```

---

##  License

MIT License
