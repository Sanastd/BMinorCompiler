# B-Minor Lexical Specification & Rules

This document specifies the formal lexical structure of the B-Minor programming language as implemented in Phase 1 of the compiler front-end.

---

## 1. Character Set & Source Encoding

- **Source Files**: UTF-8 encoded text or standard 7-bit ASCII.
- **Line Terminators**: Standard Unix newline (`\n`, `0x0A`), Windows carriage return + line feed (`\r\n`, `0x0D 0x0A`), or legacy Mac carriage return (`\r`, `0x0D`).
- **Source Coordinates**: 1-indexed line and column numbers. Each newline resets column count to 1 and increments line count.

---

## 2. Formal Token Categories & Regular Expressions

### 2.1 Whitespace and Comments (Trivia)
Whitespace and comments are fully preserved by the Lexer as trivia tokens to allow character-for-character reconstruction in syntax highlighting and refactoring:

| Token Category | Regular Expression | Description |
| :--- | :--- | :--- |
| `WHITESPACE` | `[ \t\r\n]+` | Horizontal tabs, spaces, carriage returns, newlines |
| `COMMENT_SINGLE` | `//[^\r\n]*` | Single-line comment extending to end of line |
| `COMMENT_BLOCK` | `/\*([^*]\|\*+[^*/])*\*+/` | Multi-line block comment (non-nesting) |

### 2.2 Keywords
Keywords are reserved words that cannot be used as identifiers:

```
array       auto        boolean     char
else        false       for         function
if          integer     print       return
string      true        void        while
```

### 2.3 Identifiers
Identifiers name variables, functions, and parameters:

$$\text{IDENTIFIER} = [a-zA-Z\_][a-zA-Z0-9\_]^*$$

- Must begin with an ASCII letter (`a-z`, `A-Z`) or underscore (`_`).
- Subsequent characters may include decimal digits (`0-9`).

### 2.4 Literals

| Literal Category | Regular Expression | Examples | Description |
| :--- | :--- | :--- | :--- |
| `INT_LITERAL` | `[0-9]+` | `0`, `42`, `1000` | Sequence of decimal digits |
| `BOOL_LITERAL` | `true \| false` | `true`, `false` | Boolean truth values |
| `CHAR_LITERAL` | `'([^'\\\n\r] \| \\.)'` | `'a'`, `'\n'`, `'\\'` | Single character or escape in single quotes |
| `STRING_LITERAL` | `"([^"\\\n\r] \| \\.)*"` | `"hello\n"`, `""` | Double-quoted character sequence |

#### Supported Escape Sequences
Both character and string literals support standard C-style escape sequences:
- `\a` — Bell (`0x07`)
- `\b` — Backspace (`0x08`)
- `\f` — Form feed (`0x0C`)
- `\n` — Line feed / Newline (`0x0A`)
- `\r` — Carriage return (`0x0D`)
- `\t` — Horizontal tab (`0x09`)
- `\v` — Vertical tab (`0x0B`)
- `\\` — Literal backslash
- `\'` — Literal single quote
- `\"` — Literal double quote
- `\0` — Null character (`0x00`)

### 2.5 Operators

| Category | Operators | Description |
| :--- | :--- | :--- |
| Arithmetic | `+`, `-`, `*`, `/`, `%`, `^` | Addition, Subtraction, Multiplication, Division, Modulo, Exponentiation |
| Increment / Decrement | `++`, `--` | Postfix increment and decrement |
| Assignment | `=` | Variable assignment |
| Equality | `==`, `!=` | Equal to, Not equal to |
| Relational | `<`, `<=`, `>`, `>=` | Less than, Less or equal, Greater than, Greater or equal |
| Logical | `&&`, `\|\|`, `!` | Logical AND, Logical OR, Logical NOT |

### 2.6 Delimiters / Punctuation
- Braces: `{`, `}`
- Parentheses: `(`, `)`
- Brackets: `[`, `]`
- Semicolon: `;`
- Comma: `,`
- Colon: `:`

---

## 3. Disambiguation Rules

### 3.1 Longest Match (Maximal Munch)
When scanning tokens, the lexer always consumes the longest prefix of remaining input that matches a valid token pattern:
- `++` is parsed as `INCREMENT`, not two `PLUS` tokens.
- `--` is parsed as `DECREMENT`, not two `MINUS` tokens.
- `<=` is parsed as `LESS_EQUAL`, not `LESS` followed by `ASSIGN`.
- `>=` is parsed as `GREATER_EQUAL`, not `GREATER` followed by `ASSIGN`.
- `==` is parsed as `EQUAL`, not two `ASSIGN` tokens.
- `!=` is parsed as `NOT_EQUAL`, not `LOGICAL_NOT` followed by `ASSIGN`.
- `&&` is parsed as `LOGICAL_AND`. (A solitary `&` triggers an error diagnostics).
- `||` is parsed as `LOGICAL_OR`. (A solitary `|` triggers an error diagnostics).
- `//` begins a single-line comment; `/*` begins a block comment; `/` alone is division.

### 3.2 Keyword-Before-Identifier Priority
When an input matches the identifier regular expression:
1. The lexer consults a hash table of reserved keywords.
2. If the string is a reserved keyword (e.g. `function`, `integer`, `return`, `while`), the dedicated keyword token type is returned.
3. If the string is `true` or `false`, a `BOOL_LITERAL` token is returned.
4. Otherwise, a `TOKEN_IDENTIFIER` token is returned.

---

## 4. Lexical Error Handling & Recovery

The Lexer adheres to strict resilience invariants:
1. **Never Crash or Abort**: Scanning continues until end-of-file, regardless of lexical errors.
2. **Unrecognized Characters**:
   - Any character outside the language grammar (such as `@`, `$`, `#`) generates a `TOKEN_INVALID` token.
   - The diagnostic engine records an error with the exact `SourceLocation`.
   - The lexer advances by 1 character and continues scanning.
3. **Unterminated String Literals**:
   - If a newline or EOF is encountered before the closing `"`, scanning terminates for that token.
   - A `TOKEN_INVALID` token containing the unterminated string is emitted.
   - An error diagnostic is logged, and scanning resumes from the newline.
4. **Unterminated Block Comments**:
   - If EOF is reached while inside a `/*` comment without seeing `*/`, a `TOKEN_INVALID` token is generated.
   - An error diagnostic is logged with the opening comment location.
