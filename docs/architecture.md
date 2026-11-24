# B-Minor Compiler Architecture

## 1. System Overview

The B-Minor compiler front-end is designed as a modular, extensible compiler pipeline built strictly in Modern C++ (C++17) using only the C++ Standard Library. It decouples lexical analysis, parsing, AST representation, diagnostic emission, and output rendering.

```
Source Code (.bminor)
       │
       ▼
┌──────────────┐     All Tokens (with Trivia)
│    Lexer     │──────────────────────────────────┐
└──────────────┘                                  │
       │ Filtered Tokens                          │
       ▼                                          │
┌──────────────┐                                  │
│    Parser    │                                  │
└──────────────┘                                  │
       │ AST (Program)                            │
       ▼                                          ▼
┌────────────────────────────────────────────────────────┐
│               Syntax Highlighter Core                  │
│   (AST Visitor maps Function names vs Variables)       │
└────────────────────────────────────────────────────────┘
                    │ Classified Spans
       ┌────────────┴────────────┐
       ▼                         ▼
┌──────────────┐          ┌──────────────┐
│ ANSI Terminal│          │ Standalone   │
│   Renderer   │          │ HTML Renderer│
└──────────────┘          └──────────────┘
```

---

## 2. Core Architectural Patterns

### 2.1 The Visitor Pattern (`ASTVisitor`)
All AST nodes inherit from `ASTNode` and implement `virtual void accept(ASTVisitor& visitor) = 0;`.
This completely decouples AST representation from operations performed on the tree:
- **`ASTPrinter`**: Traverses the AST to print a human-readable structural tree representation.
- **`ASTHighlightClassifier`**: Traverses the AST to perform context-sensitive semantic classification (e.g. tagging identifiers as function declarations/calls versus variable names).
- **Future Phase 2 / Phase 3 Visitors**: Semantic analysis, symbol table population, type checking, and CFG generation will be implemented as discrete visitor passes without modifying the core AST node classes.

### 2.2 Trivia Preservation for Character-Exact Highlighting
Compilers often discard whitespace and comments during tokenization. To support a high-fidelity syntax highlighter that preserves the user's exact source formatting (indentation, newlines, comments):
1. The `Lexer` scans every byte of input, producing a complete stream of `Token` instances (including `WHITESPACE`, `COMMENT_SINGLE`, `COMMENT_BLOCK`, and `INVALID`).
2. Each non-trivia token retains its 0-based `tokenIndex` in the full stream.
3. The `Parser` receives a filtered view of the tokens, while the AST retains `tokenIndex` references.
4. The `SyntaxHighlighter` merges the full token stream with AST context, guaranteeing that concatenating all spans reproduces the original input byte-for-byte.

### 2.3 Panic-Mode Error Recovery
Both lexical and syntactic analyzers are designed with error resilience:
- The **Lexer** logs invalid characters or unterminated constructs, emits `TOKEN_INVALID`, advances, and continues scanning.
- The **Parser** implements Panic-Mode Synchronization: upon encountering a syntax error, it reports a diagnostic and advances tokens until a synchronization point (`;`, `}`, or statement-starting keywords like `if`, `for`, `while`, `return`, `print`, or declarations). This allows reporting multiple independent syntax errors without cascading cascades or aborting.

### 2.4 Diagnostic Engine with Visual Caret
The `DiagnosticEngine` captures structured diagnostic objects (`DiagnosticLevel`, `SourceLocation`, message). When rendered, it prints Clang-style formatted messages with line context and a visual caret `^` pointing directly to the offending column.

---

## 3. Integration Plan for Future Phases

### 3.1 Phase 2: Semantic Analysis, Symbol Table, and Type Checking
The AST node hierarchy already includes explicit hooks reserved for Phase 2:
```cpp
class ASTNode {
public:
    SourceLocation loc;
    size_t tokenIndex{0};
    std::shared_ptr<TypeInfo> typeAnnotation{nullptr}; // Reserved for Phase 2
    void* customAnnotation{nullptr};                  // Reserved for Phase 2/3
    ...
};
```

1. **Scoped Symbol Table (`SymbolTable`)**:
   - Represents nested lexical scopes (`GlobalScope`, `FunctionScope`, `BlockScope`).
   - Supports `enterScope()`, `exitScope()`, `insert(Symbol)`, and `lookup(name)`.
   - Distinguishes variable symbols from function signatures.
2. **Type Checking Pass (`TypeChecker : public ASTVisitor`)**:
   - Computes expression types and populates `node.typeAnnotation`.
   - Verifies assignment type compatibility (e.g. integer to integer, array element matching).
   - Validates function call arguments against parameter signatures.
   - Performs type inference for variables declared with `auto`.

### 3.2 Phase 3: Control-Flow Graph (CFG) & Refactoring
1. **Control-Flow Graph (`CFG`)**:
   - A graph of basic blocks containing linear sequences of three-address code or statement pointers.
   - Edges represent conditional and unconditional branches generated directly from `IfStmt`, `ForStmt`, `WhileStmt`, and `ReturnStmt`.
2. **Call Graph**:
   - Interprocedural call graph mapping `FuncDecl` callers to `CallExpr` callees.
3. **Data-Flow Analysis**:
   - Generic iterative data-flow analysis framework (reaching definitions, liveness analysis, dead code elimination).
4. **AST-Driven Refactoring**:
   - Because tokens and trivia are preserved, AST transformations (such as renaming variables or reformatting code) can write back changes to source code while maintaining untouched comments and formatting.
