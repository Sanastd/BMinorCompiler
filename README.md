# B-Minor Compiler Front-End, Semantic Analyzer & IntelliSense Engine (Phase 1 + Phase 2)

A modular, production-grade Compiler Front-End, AST-based Syntax Highlighter, Two-Pass Semantic Analyzer, Strict Type Checker, and IntelliSense Engine for the **B-Minor** programming language, implemented strictly in **Modern C++ (C++17)** using **only the C++ Standard Library** (no external lexer/parser generators).

---

## 1. Directory Structure

```text
b/
├── CMakeLists.txt                   # CMake build (bminor_frontend static lib + bminor_cc)
├── Makefile                         # Direct build via make / clang++ (-Wall -Wextra -Wpedantic)
├── README.md                        # Project overview, build guide, and CLI manual
├── include/
│   ├── common/
│   │   ├── SourceLocation.hpp       # 1-indexed SourceLocation & SourceSpan::contains()
│   │   └── Diagnostics.hpp          # Structured multi-phase Diagnostics (ANSI ^~~~ & JSON)
│   ├── lexer/
│   │   ├── Token.hpp                # Token categories, trivia predicates, tokenIndex
│   │   └── Lexer.hpp                # Maximal-Munch scanner with trivia & error recovery
│   ├── ast/
│   │   ├── AST.hpp                  # AST hierarchy, spans, TypeInfo/Symbol hooks, ASTVisitor
│   │   └── ASTPrinter.hpp           # Indented AST printer (with optional type/symbol info)
│   ├── parser/
│   │   └── Parser.hpp               # LL(1)/LL(2) Recursive-Descent Parser + Panic-Mode recovery
│   ├── semantic/
│   │   ├── TypeInfo.hpp             # Strict B-Minor type system & ERROR cascade suppressor
│   │   ├── SymbolTable.hpp          # Persistent hierarchical Scope tree & Symbol metadata
│   │   └── SemanticAnalyzer.hpp     # Two-pass resolver, strict type checker, init/usage tracker
│   ├── intellisense/
│   │   └── IntelliSenseEngine.hpp   # Context-aware auto-completion & scope-exact hover engine
│   └── highlighter/
│       ├── SyntaxHighlighter.hpp    # AST + SymbolTable context-sensitive classifier
│       ├── ANSIRenderer.hpp         # ANSI terminal color renderer
│       └── HTMLRenderer.hpp         # Standalone HTML5/CSS3 renderer (zero JavaScript)
├── src/                             # Corresponding .cpp implementations & main.cpp CLI driver
├── docs/
│   ├── lexical_rules.md             # Formal token regexes, Maximal Munch & keyword priority
│   ├── grammar.ebnf                 # Left-recursion-free EBNF grammar & LL(1)/LL(2) proofs
│   ├── semantic_rules.md            # Scoping, two-pass analysis, strict type rules & diagnostics
│   ├── intellisense.md              # Completion contexts, ranking, resilience & hover design
│   └── architecture.md              # End-to-end architecture & Phase 3 readiness
└── tests/
    ├── valid/                       # Phase 1 valid B-Minor programs
    ├── invalid/                     # Phase 1 lexical & panic-mode syntax recovery tests
    ├── semantic_valid/              # Phase 2 forward refs, shadowing, arrays & auto tests
    ├── semantic_invalid/            # Phase 2 resolution, duplicate, strict type & warning tests
    ├── intellisense/                # Phase 2 incomplete-code completion & shadowed hover tests
    └── run_tests.sh                 # Automated regression suite covering Phase 1 + Phase 2
```

---

## 2. Building the Project

### Using `make`:
```bash
make
```

### Using `cmake`:
```bash
cmake -B build
cmake --build build
```

Both build with `-std=c++17 -Wall -Wextra -Wpedantic` and produce the `bminor_cc` executable.

---

## 3. Command-Line Interface (CLI) Usage

```bash
./bminor_cc <input.bminor> [options]
```

### Phase 1 Options
| Flag | Description |
| :--- | :--- |
| `--ansi` | Print ANSI syntax-highlighted source to stdout (default when no mode is given) |
| `--html <output.html>` | Export standalone HTML5 file with embedded CSS syntax highlighting |
| `--tokens` | Print full token stream with line/column coordinates |
| `--ast` | Print formatted Abstract Syntax Tree (includes resolved types/symbols when combined with `--check`) |

### Phase 2 Options
| Flag | Description |
| :--- | :--- |
| `--check`, `--semantic` | Run two-pass semantic analysis and strict type checking |
| `--symbols` | Run semantic analysis and print the persistent hierarchical Symbol Table |
| `--diagnostics-json` | Emit all diagnostics (Lexer + Parser + Semantic) as machine-readable JSON |
| `--complete <line>:<col>` | Run context-aware auto-completion at 1-indexed `line:col` |
| `--hover <line>:<col>` | Display scope-exact hover info for the symbol at 1-indexed `line:col` |
| `--json` | Format `--complete` or `--hover` output as JSON |
| `--help`, `-h` | Display usage help |

### Example Invocations

```bash
# Phase 1: ANSI highlighting, HTML export, tokens, AST
./bminor_cc tests/valid/factorial.bminor --ansi
./bminor_cc tests/valid/factorial.bminor --html factorial.html
./bminor_cc tests/valid/factorial.bminor --ast

# Phase 2: Semantic checking, annotated AST, hierarchical symbol table
./bminor_cc tests/semantic_valid/forward_refs.bminor --check --symbols
./bminor_cc tests/semantic_valid/arrays_and_types.bminor --check --ast

# Phase 2: Structured JSON diagnostics (error, warning, info)
./bminor_cc tests/semantic_invalid/type_errors.bminor --diagnostics-json
./bminor_cc tests/semantic_invalid/warnings_and_info.bminor --diagnostics-json

# Phase 2: IntelliSense auto-completion (incomplete code) & shadowed hover
./bminor_cc tests/intellisense/prefix_complete.bminor --complete 11:8
./bminor_cc tests/intellisense/type_complete.bminor --complete 4:8
./bminor_cc tests/intellisense/call_arg_complete.bminor --complete 11:29 --json
./bminor_cc tests/intellisense/shadow_hover.bminor --hover 11:15 --json
```

---

## 4. Syntax Highlighter Color Specification

| Token / Semantic Category | Color / Style | ANSI Escape | HTML Class |
| :--- | :--- | :--- | :--- |
| **Keywords** (`if`, `return`, `function`, `for`, `else`, `print`, `array`, `while`) | **Bold Blue** | `\033[1;34m` | `.kw` |
| **Type names** (`integer`, `boolean`, `char`, `string`, `void`, `auto`) | **Teal / Cyan** | `\033[36m` | `.type` |
| **Variable identifiers** | **White / Default** | `\033[37m` | `.var` |
| **Function names** (declarations & calls, scope-resolved) | **Yellow / Gold** | `\033[1;33m` | `.fn` |
| **Integer & Boolean literals** | **Orange** | `\033[38;5;208m` | `.num` / `.bool` |
| **String & Char literals** | **Warm Green** | `\033[32m` | `.str` |
| **Operators** (`+`, `-`, `*`, `<=`, `==`, `&&`, `=`, etc.) | **Light Gray** | `\033[37m` | `.op` |
| **Comments** (`//...`, `/*...*/`) | **Dim Gray, Italic** | `\033[3;90m` | `.comment` |
| **Errors / Invalid tokens** | **Red Underline** | `\033[4;31m` | `.err` |

---

## 5. Running the Full Test Suite

```bash
make test
# OR
./tests/run_tests.sh
```

The test runner verifies:
- All **Phase 1** valid programs (`--ast`, `--html`) and invalid recovery programs (`lexical_errors.bminor`, `syntax_errors.bminor`).
- All **Phase 2** semantically valid programs (`forward_refs.bminor`, `scoping_shadowing.bminor`, `arrays_and_types.bminor`).
- All **Phase 2** error, warning, and info diagnostics (`undefined_and_duplicate.bminor`, `type_errors.bminor`, `warnings_and_info.bminor`) and strict JSON schema validation.
- All **Phase 2** IntelliSense scenarios: incomplete-code prefix completion & scope isolation, type-position completion, function-argument type-aware ranking, and scope-exact hover on shadowed variables & functions.
