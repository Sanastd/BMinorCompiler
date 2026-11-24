# B-Minor Formal Grammar Specification (EBNF) & LL(1) Compatibility

This document provides the formal grammar for the B-Minor programming language in Extended Backus-Naur Form (EBNF), designed to be strictly left-recursion-free and LL(k) compatible (with k <= 2).

---

## 1. Complete EBNF Grammar

```ebnf
(* ========================================================================= *)
(* Program & Declarations                                                    *)
(* ========================================================================= *)

program
    = { declaration } EOF ;

declaration
    = IDENTIFIER ":" type [ "=" ( expression | block_stmt ) ] [ ";" ] ;

param_list
    = param { "," param } ;

param
    = IDENTIFIER ":" type ;

(* ========================================================================= *)
(* Types                                                                     *)
(* ========================================================================= *)

type
    = primitive_type
    | array_type
    | function_type ;

primitive_type
    = "integer"
    | "boolean"
    | "char"
    | "string"
    | "void"
    | "auto" ;

array_type
    = "array" "[" [ expression ] "]" type ;

function_type
    = "function" type "(" [ param_list ] ")" ;

(* ========================================================================= *)
(* Statements                                                                *)
(* ========================================================================= *)

statement
    = block_stmt
    | if_stmt
    | for_stmt
    | while_stmt
    | return_stmt
    | print_stmt
    | declaration
    | expr_stmt ;

block_stmt
    = "{" { statement } "}" ;

if_stmt
    = "if" "(" expression ")" statement [ "else" statement ] ;

for_stmt
    = "for" "(" [ expression ] ";" [ expression ] ";" [ expression ] ")" statement ;

while_stmt
    = "while" "(" expression ")" statement ;

return_stmt
    = "return" [ expression ] ";" ;

print_stmt
    = "print" [ expression_list ] ";" ;

expr_stmt
    = [ expression ] ";" ;

expression_list
    = expression { "," expression } ;

(* ========================================================================= *)
(* Expressions (Precedence hierarchy, left-recursion eliminated)             *)
(* ========================================================================= *)

expression
    = assignment ;

assignment
    = logical_or [ "=" assignment ] ;

logical_or
    = logical_and { "||" logical_and } ;

logical_and
    = equality { "&&" equality } ;

equality
    = relational { ( "==" | "!=" ) relational } ;

relational
    = additive { ( "<" | "<=" | ">" | ">=" ) additive } ;

additive
    = multiplicative { ( "+" | "-" ) multiplicative } ;

multiplicative
    = exponentiation { ( "*" | "/" | "%" ) exponentiation } ;

exponentiation
    = unary [ "^" exponentiation ] ;

unary
    = ( "-" | "!" ) unary
    | postfix ;

postfix
    = primary { postfix_suffix } ;

postfix_suffix
    = "++"
    | "--"
    | "[" expression "]"
    | "(" [ argument_list ] ")" ;

argument_list
    = expression { "," expression } ;

primary
    = IDENTIFIER
    | INT_LITERAL
    | BOOL_LITERAL
    | CHAR_LITERAL
    | STRING_LITERAL
    | "(" expression ")"
    | array_init ;

array_init
    = "{" [ expression { "," expression } ] "}" ;
```

---

## 2. LL(1) Compatibility & Disambiguation Proofs

### 2.1 Elimination of Left Recursion
Classic expression grammars specify rules such as:
$$E \to E + T \mid T$$
This rule is direct left-recursive and cannot be parsed top-down using LL techniques.
In our grammar:
1. Every binary left-associative operator rule is transformed into an iterative sequence:
   $$A \to B \{ \text{op } B \}^*$$
2. Every right-associative operator (`=` and `^`) uses right-recursive tail rules:
   $$A \to B [ \text{op } A ]$$
   This eliminates all direct and indirect left recursion throughout the entire grammar.

### 2.2 FIRST and FOLLOW Sets

| Non-Terminal | FIRST Set |
| :--- | :--- |
| `type` | `{"integer", "boolean", "char", "string", "void", "auto", "array", "function"}` |
| `primitive_type` | `{"integer", "boolean", "char", "string", "void", "auto"}` |
| `array_type` | `{"array"}` |
| `function_type` | `{"function"}` |
| `statement` | `{"{", "if", "for", "while", "return", "print", ";", IDENTIFIER, INT_LITERAL, BOOL_LITERAL, CHAR_LITERAL, STRING_LITERAL, "(", "-", "!"}` |
| `primary` | `{IDENTIFIER, INT_LITERAL, BOOL_LITERAL, CHAR_LITERAL, STRING_LITERAL, "(", "{"}` |
| `unary` | `{"-", "!", IDENTIFIER, INT_LITERAL, BOOL_LITERAL, CHAR_LITERAL, STRING_LITERAL, "(", "{"}` |

Because all alternatives within `type`, `primary`, and statement starters have pairwise disjoint FIRST sets, LL(1) decision tables are deterministic.

### 2.3 LL(2) Lookahead: Declarations vs Statements
Within a statement block `{ statement* }`, an `IDENTIFIER` can begin:
1. A **local variable declaration**: `x: integer = 5;`
2. An **expression statement**: `x = 5;` or `x++;` or `x();`

To disambiguate deterministically:
- `Token 1` is `IDENTIFIER`
- `Token 2` (Lookahead 1 token beyond current):
  - If `Token 2 == COLON (":")`, it is definitively a **declaration**.
  - If `Token 2 != COLON`, it is an **expression statement**.
Hence, an LL(2) lookahead completely resolves this construct with no backtracking.

### 2.4 Dangling Else Resolution
The classical ambiguity in `if (expr) stmt else stmt` is resolved by the standard greedy binding rule:
An `else` clause is bound to the closest preceding unmatched `if`. In recursive-descent implementation:
```cpp
if (match(TokenType::KW_ELSE)) {
    elseBranch = parseStatement();
}
```
This guarantees unique, unambiguous derivation trees.
