# B-Minor Semantic Rules, Scoping & Strict Type System Specification (Phase 2)

This document specifies the formal scoping rules, two-pass semantic resolution algorithm, strict type system, and structured diagnostic catalog implemented in Phase 2 of the B-Minor compiler front-end.

---

## 1. Hierarchical Lexical Scoping

B-Minor uses static (lexical) scoping organized as a persistent tree of `Scope` objects retained after analysis so both the `--symbols` printer and the `IntelliSenseEngine` can query scopes by `(line, column)`:

| Scope Kind | Created By | Visibility & Lifetime |
| :--- | :--- | :--- |
| `Global` | Translation unit (`Program`) | Top-level global variables, function prototypes, and function definitions. |
| `Function` | Function definition (`FuncDecl` with body) | Encloses parameters (`SymbolKind::Parameter`) and top-level local variables of the function body. |
| `Block` | Nested compound statement (`BlockStmt`) | Encloses local variables declared inside nested `{ ... }` blocks (e.g., `if`, `else`, `for`, `while`, or standalone blocks). |

### Lookup & Shadowing Rules
1. **Lexical Resolution**: Looking up an identifier starts in the innermost active `Scope` and walks outward through `parent` pointers to `Global`.
2. **Same-Scope Uniqueness**: Declaring two symbols with the same name in the same `Scope` is a **Semantic Error** (`Duplicate declaration`), including:
   - Duplicate global variables or global variable colliding with a function name.
   - Duplicate parameters in the same function signature.
   - A top-level local variable in a function body sharing a name with a parameter of that function.
   - Two local variables with the same name in the same block.
3. **Shadowing**: Declaring a local variable whose name already exists in any enclosing scope (`lookupOuter`) is **permitted** by B-Minor lexical scoping, creates a distinct `Symbol` entry with separate `references`, and emits a **Warning** diagnostic citing the shadowed outer declaration's location.
4. **Declaration-Before-Use**:
   - Local variables are evaluated in initializer-first order (`x: integer = expr;` resolves `expr` before binding `x` in the current scope) and are only visible to subsequent statements in their scope.
   - Global variable initializers cannot reference global variables declared later in the file (`declOrder >= currentGlobalVarOrder`).
   - Function declarations are registered in Pass 1, enabling mutual recursion and forward function calls.

---

## 2. Two-Pass Semantic Analysis Algorithm

`SemanticAnalyzer` executes in two explicit passes over the `Program` AST:

### Pass 1: Global Declaration Scan (`collectGlobalDeclarations`)
Traverses all top-level `Program::declarations` prior to inspecting any function body:
1. Registers every global `VarDecl` in `GlobalScope` (rejecting `void` variables and duplicate names).
2. Registers every `FuncDecl` (prototype or definition) in `GlobalScope`:
   - Rejects `void` or `auto` parameter types.
   - Rejects duplicate function definitions or collisions with global variables.
   - When a prototype and a definition (or multiple prototypes) share a name, enforces **exact signature equality** (return type, parameter count, and each parameter type). On a valid match, merges definition metadata (`isDefined = true`, definition location, named parameter signature).

### Pass 2: Scope Resolution, Usage Tracking & Strict Type Checking
Traverses every global initializer, function body, nested block, statement, and expression:
- Annotates every evaluated `ASTNode` with `std::shared_ptr<TypeInfo> typeAnnotation`.
- Binds every declaration and reference node to its exact `Symbol* resolvedSymbol`.
- Tracks `references`, `isInitialized`, and `isUsed` on every `Symbol`:
  - Parameters and global variables start initialized (`isInitialized = true`).
  - Local scalar variables start uninitialized unless declared with `= expr`; reading them before assignment emits a **Warning** (`Variable '<name>' used before initialization`).
  - Plain assignment (`x = expr;`) evaluates the RHS *before* marking `x` initialized, catching self-reads like `x = x + 1;` accurately.
  - Exiting any `Function` or `Block` scope checks all local variables where `!isUsed` and emits an **Info** diagnostic (`Unused variable '<name>'`).

---

## 3. Strict Type System Rules (Zero Implicit Conversions)

B-Minor forbids implicit conversions (e.g., `boolean` is never coerced to `integer`, `char` is never coerced to `integer` or `string`).

| Construct | Operand / Input Rules | Resulting Type |
| :--- | :--- | :--- |
| Literals | `IntLiteral`, `BoolLiteral`, `CharLiteral`, `StringLiteral` | `integer`, `boolean`, `char`, `string` |
| Unary `-` | Operand must be `integer` | `integer` |
| Unary `!` | Operand must be `boolean` | `boolean` |
| Postfix `++`, `--` | Operand must be an assignable `integer` lvalue | `integer` |
| Arithmetic `+`, `-`, `*`, `/`, `%`, `^` | Both operands strictly `integer` | `integer` |
| Logical `&&`, `\|\|` | Both operands strictly `boolean` | `boolean` |
| Relational `<`, `<=`, `>`, `>=` | Both operands strictly `integer` | `boolean` |
| Equality `==`, `!=` | Same exact type; disallowed on `void`, `array`, `function` | `boolean` |
| Assignment `lhs = rhs` | `lhs` must be assignable lvalue (variable, parameter, or array element; not function or whole array); `rhs` type must strictly equal `lhs` type | Type of `lhs` |
| Array Type `array [expr?] T` | Optional size `expr` must be `integer` (positive if constant literal); `array [N] T` matches unsized parameter `array [] T` | `array [N?] T` |
| Array Indexing `arr[idx]` | `arr` must be `ARRAY`; `idx` must be `integer` | `arr.elementType` |
| Array Initializer `{ e1, ... }` | Recursively matches element types and fixed array size (including multi-dimensional arrays) | Declared array type |
| `auto` Declaration | Requires initializer; deduces non-`void` type from initializer (and function `auto` return types from `return` statements, defaulting to `void` if none) | Deduced `TypeInfo` |
| Function Call `f(a1, ...)` | `f` must have `FUNCTION` type; argument count and each argument type must strictly match parameters | `f.returnType` |
| `return expr?;` | Must match enclosing function's return type (`void` cannot return a value; non-`void` must return matching value) | Checked against function |
| `if`, `while`, `for` Conditions | Condition expression must strictly be `boolean` | Statement |
| `print e1, ...;` | Each expression must be printable (`integer`, `boolean`, `char`, `string`; rejects `void`, `array`, `function`) | Statement |

### Cascading Error Suppression (`TypeInfo::Error()`)
When an expression fails resolution or type checking, it produces the sentinel type `TypeInfo::Error()`. Downstream operators and statements treat `ERROR` as a silent wildcard (`equals` returns `true` and operators propagate `ERROR` without emitting new errors), preventing a single undefined variable like `(unknown_x + 5) * 2` from triggering secondary arithmetic or assignment errors.

---

## 4. Structured Diagnostic Catalog

Every diagnostic across Lexer, Parser, and Semantic phases records:
- `severity`: `"error"` | `"warning"` | `"info"` | `"note"`
- `phase`: `"lexer"` | `"parser"` | `"semantic"`
- `message`: descriptive human-readable message
- `file`, `line` (1-indexed), `column` (1-indexed), `length` (character span >= 1)

| Diagnostic | Severity | Phase |
| :--- | :--- | :--- |
| Unrecognized character / unterminated string, char, or block comment | `error` | `lexer` |
| Unexpected token / missing delimiter or type | `error` | `parser` |
| Undefined symbol / global var used before declaration | `error` | `semantic` |
| Duplicate declaration / duplicate parameter / prototype-definition signature mismatch | `error` | `semantic` |
| Arithmetic, logical, relational, equality, unary, or postfix type mismatch | `error` | `semantic` |
| Assignment type mismatch or non-lvalue LHS | `error` | `semantic` |
| Wrong argument count or argument type mismatch in function call | `error` | `semantic` |
| Return type mismatch (void returning value or missing/wrong non-void return) | `error` | `semantic` |
| Non-boolean condition in `if`, `while`, or `for` | `error` | `semantic` |
| Non-integer array index/size, indexing non-array, or invalid array initializer | `error` | `semantic` |
| Non-printable type in `print` / `void` variable / uninitialized `auto` | `error` | `semantic` |
| Local variable shadows outer declaration | `warning` | `semantic` |
| Local variable used before initialization | `warning` | `semantic` |
| Unused local variable | `info` | `semantic` |
