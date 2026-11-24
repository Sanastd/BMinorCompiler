# B-Minor Compiler Front-End & Syntax Highlighter (Phase 1)

A modular, production-grade Compiler Front-End and AST-based Syntax Highlighter for the **B-Minor** programming language, implemented in **Modern C++ (C++17)** using strictly the **C++ Standard Library** without external lexer/parser generators.

---

## 1. Directory Structure

```
b/
├── CMakeLists.txt              # Standard CMake build definition (-Wall -Wextra -Wpedantic)
├── Makefile                    # Makefile for direct compilation with make / clang++
├── README.md                   # Project documentation and user guide
├── include/
│   ├── common/
│   │   ├── SourceLocation.hpp  # Line/column tracking and source spans
│   │   └── Diagnostics.hpp     # DiagnosticEngine with visual caret reporting
│   ├── lexer/
│   │   ├── Token.hpp           # Token definitions and trivia classifications
│   │   └── Lexer.hpp           # Maximal Munch scanner with error recovery
│   ├── ast/
│   │   ├── AST.hpp             # AST node hierarchy + ASTVisitor interface
│   │   └── ASTPrinter.hpp      # Indented AST tree visualization
│   ├── parser/
│   │   └── Parser.hpp          # LL(1)/LL(2) Recursive-Descent Parser with Panic-Mode recovery
│   └── highlighter/
│       ├── SyntaxHighlighter.hpp # AST context-sensitive classification engine
│       ├── ANSIRenderer.hpp    # ANSI terminal escape code renderer
│       └── HTMLRenderer.hpp    # Standalone HTML5/CSS3 renderer
├── src/                        # Implementations (.cpp) and main.cpp CLI driver
├── docs/
│   ├── lexical_rules.md        # Formal regexes, Maximal Munch, and token disambiguation
│   ├── grammar.md            # Left-recursion-free EBNF grammar + LL(1) proof
│   └── architecture.md         # Architecture overview & Phase 2/3 roadmap
└── tests/
    ├── valid/                  # Valid B-Minor test cases (factorial, arrays, etc.)
    ├── invalid/                # Invalid test cases (lexical and syntax panic recovery)
    └── run_tests.sh            # Automated regression test suite runner
```

---

## 2. Building the Project

### Using `make` (Direct Build):
```bash
make
```

### Using `cmake` (CMake Build):
```bash
cmake -B build
cmake --build build
```

The resulting executable is `bminor_cc`.

---

## 3. Command-Line Interface (CLI) Usage

```bash
./bminor_cc <input.bminor> [options]
```

### Available Options:
| Flag | Description |
| :--- | :--- |
| `--ansi` | Print ANSI syntax-highlighted source to stdout (default) |
| `--html <output.html>` | Export self-contained HTML5 file with syntax highlighting |
| `--tokens` | Print all tokens with source coordinates and types |
| `--ast` | Print formatted Abstract Syntax Tree representation |
| `--help`, `-h` | Display help and usage information |

### Example Invocations:

1. **Terminal Syntax Highlighting**:
   ```bash
   ./bminor_cc tests/valid/factorial.bminor --ansi
   ```

2. **Generate Standalone HTML Report**:
   ```bash
   ./bminor_cc tests/valid/factorial.bminor --html factorial_highlight.html
   ```

3. **Inspect AST Hierarchy**:
   ```bash
   ./bminor_cc tests/valid/control_flow.bminor --ast
   ```

4. **Debug Token Stream**:
   ```bash
   ./bminor_cc tests/valid/strings_and_escapes.bminor --tokens
   ```

---

## 4. Syntax Highlighter Color Specification

The highlighter performs **context-sensitive AST classification**, accurately distinguishing function declarations and calls from ordinary variable identifiers:

| Token Category | Color / Style | ANSI Escape | HTML Class |
| :--- | :--- | :--- | :--- |
| **Keywords** (`if`, `return`, `function`, `for`, `else`, `print`, `array`, `while`) | **Bold Blue** | `\033[1;34m` | `.kw` |
| **Type names** (`integer`, `boolean`, `char`, `string`, `void`, `auto`) | **Teal / Cyan** | `\033[36m` | `.type` |
| **Variable identifiers** | **White / Default** | `\033[37m` | `.var` |
| **Function names** (declarations & calls) | **Yellow / Gold** | `\033[1;33m` | `.fn` |
| **Integer literals** | **Orange** | `\033[38;5;208m` | `.num` |
| **Boolean literals** (`true`, `false`) | **Orange** | `\033[38;5;208m` | `.bool` |
| **String & Char literals** | **Warm Green** | `\033[32m` | `.str` |
| **Operators** (`+`, `-`, `*`, `<=`, `==`, `&&`, `=`, etc.) | **Light Gray** | `\033[37m` | `.op` |
| **Comments** (`//...`, `/*...*/`) | **Dim Gray, Italic** | `\033[3;90m` | `.comment` |
| **Errors / Invalid tokens** | **Red Underline** | `\033[4;31m` | `.err` |

---

## 5. Running the Test Suite

Run the automated test runner:
```bash
make test
# OR
./tests/run_tests.sh
```

The test runner validates:
- **Valid test cases** (`arrays.bminor`, `control_flow.bminor`, `factorial.bminor`, `strings_and_escapes.bminor`, `types_and_functions.bminor`): Verified exit code 0, correct AST construction, and HTML export.
- **Invalid test cases** (`lexical_errors.bminor`, `syntax_errors.bminor`): Verified detection of illegal characters (`@`, `$`), unterminated strings and block comments, and panic-mode parser synchronization with multiple error reports.
