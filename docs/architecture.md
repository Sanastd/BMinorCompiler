# B-Minor Compiler Architecture (Phase 1 + Phase 2)

## 1. System Overview

The B-Minor compiler front-end is a modular, extensible compiler and IDE analysis pipeline built strictly in **Modern C++ (C++17)** using **only the C++ Standard Library**. Phase 1 implements lexical analysis, recursive-descent parsing, AST construction, and syntax highlighting; Phase 2 extends the pipeline with hierarchical scoping, two-pass semantic analysis, strict type checking, structured JSON diagnostics, and an IntelliSense engine.

```text
Source Code (.bminor)
       │
       ▼
┌──────────────┐     All Tokens (with Trivia + tokenIndex)
│    Lexer     │────────────────────────────────────────────────────────┐
└──────────────┘                                                        │
       │ Filtered Tokens                                                │
       ▼                                                                │
┌──────────────┐                                                        │
│    Parser    │  (LL(1)/LL(2) Recursive Descent + Panic-Mode Recovery) │
└──────────────┘                                                        │
       │ AST (with SourceSpan + endLoc)                                 │
       ▼                                                                │
┌────────────────────┐     Persistent Scope Tree                        │
│ Semantic Analyzer  │──────────────────────────► ┌──────────────────┐  │
│ (Two-Pass Visitor) │  Annotates ASTNode with:   │   SymbolTable    │  │
│                    │  • typeAnnotation          │ (Global/Fn/Block)│  │
│                    │  • resolvedSymbol          └────────┬─────────┘  │
└─────────┬──────────┘                                     │            │
          │ Annotated AST                                  ▼            ▼
          ├─────────────────────────────────────► ┌───────────────────────┐
          │                                       │  IntelliSense Engine  │
          │                                       │ • Auto-Completion     │
          │                                       │ • Scope-Exact Hover   │
          │                                       └───────────────────────┘
          ▼
┌────────────────────────────────────────────────────────┐
│               Syntax Highlighter Core                  │
│   (Uses resolvedSymbol + AST + Trivia + INVALID)       │
└────────────────────────────────────────────────────────┘
                    │ Classified Spans
       ┌────────────┴────────────┐
       ▼                         ▼
┌──────────────┐          ┌──────────────┐
│ ANSI Terminal│          │ Standalone   │
│   Renderer   │          │ HTML Renderer│
└──────────────┘          └──────────────┘

* Shared across Lexer, Parser & SemanticAnalyzer: DiagnosticEngine (ANSI ^~~~ & JSON)
```

---

## 2. Core Architectural Patterns

### 2.1 The Visitor Pattern (`ASTVisitor`)
All AST nodes inherit from `ASTNode` and implement `virtual void accept(ASTVisitor& visitor) = 0;`.
This decouples the AST data model from every compiler pass:
- **`ASTPrinter`**: Renders indented tree output, optionally displaying Phase 2 `[type: ...]` and `[sym: ...]` annotations.
- **`SemanticAnalyzer`**: Executes Pass 2 lexical scoping, initialization/usage tracking, and strict type checking.
- **`ASTHighlightClassifier`**: Classifies identifiers using Phase 2 `resolvedSymbol` bindings when present (falling back cleanly to Phase 1 AST structure).
- **`IdentifierFinder`**: Locates exact AST identifier nodes under a cursor `(line, column)` for IntelliSense Hover.
- **Future Phase 3 Visitors**: CFG construction, Call Graph extraction, Data-Flow Analysis, and Refactoring plug in directly as additional visitors.

### 2.2 Trivia Preservation & Exact Source Spans
- The `Lexer` preserves `WHITESPACE`, `COMMENT_SINGLE`, `COMMENT_BLOCK`, and `INVALID` tokens with 0-based `tokenIndex` values so the syntax highlighter reproduces the source byte-for-byte.
- Every `ASTNode` records both `loc` (start) and `endLoc` (end), forming a `SourceSpan` with `contains(line, column)`.
- `Parser::parseBlockStmt()` extends unclosed blocks past EOF so incomplete-code IntelliSense queries still resolve active lexical scopes.

### 2.3 Two-Pass Semantic Resolution & Persistent Symbol Table
- **Pass 1 (`collectGlobalDeclarations`)** scans all top-level globals and functions before any function body is analyzed, supporting forward function calls, mutual recursion, and prototype-definition signature verification.
- **Pass 2 (`SemanticAnalyzer::visit`)** constructs a **persistent tree** of `Scope` nodes (`Global`, `Function`, `Block`), retaining all child scopes after exit so `--symbols` and `IntelliSenseEngine::findScopeAt(line, column)` can inspect any scope post-analysis.
- **`TypeInfo::Error()`** suppresses cascading type diagnostics whenever a subexpression fails resolution or type checking.

### 2.4 Structured Multi-Phase Diagnostics (`DiagnosticEngine`)
Every `Diagnostic` stores `severity` (`error`, `warning`, `info`, `note`), `phase` (`lexer`, `parser`, `semantic`), `location` (`file`, `line`, `column`), `length`, and `message`.
- Human-readable terminal output displays source line context with `^~~~` matching `length`.
- Machine-readable JSON export (`--diagnostics-json`) emits a valid JSON array suitable for IDE/LSP integration.

---

## 3. Readiness for Phase 3 (Program Analysis & Refactoring)

Phase 2 leaves the front-end fully prepared for Phase 3:
1. **Control-Flow Graph (CFG)**: Every statement (`IfStmt`, `ForStmt`, `WhileStmt`, `ReturnStmt`, `BlockStmt`) is type-checked and span-annotated for direct basic-block construction.
2. **Call Graph**: Every `CallExpr` carries `resolvedSymbol` pointing directly to the target `Function` symbol in `GlobalScope`, and every `Symbol` maintains its exact `references` vector.
3. **Data-Flow Analysis**: `ASTNode::customAnnotation` remains reserved for per-node CFG/DFA facts (liveness, reaching definitions, constant propagation).
4. **AST-Driven Refactoring**: Because every symbol tracks `definitionLoc`, `definitionLength`, and all `references` (strictly separated across shadowed scopes), rename-symbol refactoring can rewrite exact token spans while preserving all comments and whitespace trivia.
