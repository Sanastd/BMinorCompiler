# B-Minor IntelliSense Engine Design (Phase 2)

This document describes the architecture and algorithms behind the Phase 2 `IntelliSenseEngine` (`include/intellisense/IntelliSenseEngine.hpp`, `src/IntelliSenseEngine.cpp`), providing **Context-Aware Code Completion** and **Scope-Exact Hover Information** for B-Minor.

---

## 1. Inputs & Data Sources

`IntelliSenseEngine` combines four front-end artifacts produced by Phases 1 and 2:
1. **Raw Source Code**: Used to extract the exact text of the cursor's line and the partially typed identifier prefix immediately preceding `(line, column)`.
2. **Full Token Stream (`allTokens`)**: Preserves comments, strings, punctuation, and incomplete tokens so cursor context detection works even when the parser encountered syntax errors.
3. **Annotated AST (`Program*`)**: Provides exact `Identifier` spans and direct `Symbol* resolvedSymbol` bindings for hover lookups.
4. **Persistent Hierarchical `SymbolTable`**: Retains every `Global`, `Function`, and `Block` scope with its `SourceSpan`, enabling instant `findScopeAt(line, column)` queries after semantic analysis completes.

---

## 2. Context-Aware Auto-Completion (`complete(line, col)`)

### Step 1: Suppression & Prefix Extraction
- If `(line, column)` lies inside a single-line comment, multi-line block comment, or string literal, completion returns an empty list.
- Otherwise, `extractPrefix()` walks backward from `column - 1` across identifier characters `[a-zA-Z0-9_]` to isolate `prefix` and `prefixStartCol`.
- All non-trivia tokens strictly preceding `(line, prefixStartCol)` are gathered as `prevTokens`.

### Step 2: Context Classification (Priority Order)
1. **Type Context (`isTypeContext`)**:
   - Triggered when the preceding token is `:` (declaration or parameter type), `function` (return type), or `]` whose matching `[` is immediately preceded by `array` (array element type).
   - Suggests valid B-Minor types: `integer`, `boolean`, `char`, `string`, `void`, `auto`, `array`, `function`.
2. **Function Argument Context (`detectCallContext`)**:
   - Scans backward over `prevTokens` tracking balanced `(...)`, `[...]`, and `{...}` depths while counting top-level commas `,`.
   - Stops upon crossing a statement boundary (`;` or enclosing `{`).
   - When an unmatched `(` is reached and immediately preceded by an `IDENTIFIER`, looks up the callee in `activeScope` (or `GlobalScope`).
   - If the callee resolves to a `Function`, sets `argIndex = commaCount` and retrieves `expectedType = callee->paramTypes[argIndex]`.
   - Collects all visible symbols from `activeScope->collectVisibleSymbolsWithDepth(cursorLoc)` and marks symbols whose type strictly matches `expectedType` (or functions whose return type matches `expectedType`) with `expectedTypeMatch = true`.
3. **General Expression / Statement Context**:
   - Collects all visible symbols along the lexical scope chain from `activeScope` outward to `Global`:
     - Out-of-scope sibling functions and nested blocks are strictly excluded.
     - Shadowed outer declarations are hidden by their inner bindings.
     - Local variables declared *after* `(line, prefixStartCol)` are excluded (enforcing declaration-before-use).
   - Adds statement/expression keywords (`if`, `else`, `for`, `while`, `return`, `print`, `true`, `false`) ranked below visible symbols.

### Step 3: Prefix, Fuzzy Matching & Ranking
Every candidate is scored via `computeMatchScore(candidate, prefix)`:
- **Exact full match**: `550`
- **Case-sensitive prefix match**: `500`
- **Case-insensitive prefix match**: `350`
- **Subsequence fuzzy match**: `50`–`250` (with bonuses for consecutive characters and `_` word boundaries)
- **No match**: filtered out (`-1`)

Final sorting order:
1. `expectedTypeMatch` (`true` first — boosted by `+1000` for matching variables/parameters, `+950` for matching return-type functions, `+900` for `true`/`false` when `boolean` is expected)
2. Total `score` (prefix/fuzzy quality + lexical proximity bonus `max(0, 60 - depth * 15)` + symbol kind bonus)
3. Alphabetical by `label`

---

## 3. Incomplete-Code Resilience

IDE queries almost always run while the user is mid-typing (missing `;`, missing `)`, or missing `}`):
1. **Unclosed Blocks (`Parser::parseBlockStmt`)**: When EOF is reached before `}`, the parser still returns a `BlockStmt` whose `endLoc` extends past EOF (`eof.line + 1, 1`). Thus `FuncDecl` and its `FunctionScope` / `BlockScope` spans cover the cursor position cleanly.
2. **Incomplete Calls (`Parser::parsePostfix`)**: A trailing comma or missing `)` such as `format_entry(count_int, ` terminates argument parsing cleanly without consuming `}` or stalling, and `detectCallContext()` inspects `prevTokens` directly so type-aware ranking works even when no valid `CallExpr` could be finalized.
3. **Pure IDE Exit Mode (`src/main.cpp`)**: Running `--complete` or `--hover` runs semantic analysis into an isolated diagnostic engine so partial parse/semantic errors never crash or corrupt JSON/text completion output.

---

## 4. Scope-Exact Hover Resolution (`hover(line, col)`)

1. **Primary AST Path (`IdentifierFinder`)**: Traverses the AST (`VarDecl::id`, `FuncDecl::id`, `Param::id`, `CallExpr::callee`, and expression `Identifier` nodes) to find the exact `Identifier` whose `SourceSpan` contains `(line, column)`.
   - Uses `idNode->resolvedSymbol` directly — guaranteeing that shadowed variables always report the exact inner or outer `Symbol` bound at that occurrence (never an unrelated symbol with the same name).
2. **Token/Scope Fallback Path**: If syntax recovery skipped constructing an AST node around `(line, column)`, locates the `IDENTIFIER` token covering `(line, column)` and resolves it via `symbolTable.findScopeAt(line, column)->lookup(lexeme)`.
3. **Returned Metadata (`HoverInfo`)**: `name`, `kind` (`Variable`/`Function`/`Parameter`), `typeString`, optional `signature` (for functions), `definitionLoc` (`file:line:col`), `referenceCount`, and enclosing `scopeName`.
