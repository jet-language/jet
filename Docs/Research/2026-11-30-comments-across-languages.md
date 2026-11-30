# Comments across programming languages

Date: 2026-11-30. Kind: research survey. This document describes how
programming, markup and configuration languages have treated comments,
from punched cards to current systems languages. It makes no
recommendation for Jet and proposes no ballot; section 7 only places Jet's
current registered syntax in the landscape.

## How to read this document

- Citations are reference-style links; the full list is at the end. Where a
  claim rests on a language specification or reference manual, the link goes
  there. Wikipedia is used as an index and is cited only where no primary
  source was reached.
- A dagger (†) marks a claim that this research did not check against a
  primary source. Such claims come from general knowledge or secondary
  sources and are collected in [Appendix A](#appendix-a-claims-not-verified).
- "Analysis" marks a conclusion drawn by this report from cited material
  rather than stated by the source.

## Contents

1. [History and eras](#1-history-and-eras)
2. [Feature dimensions](#2-feature-dimensions)
3. [Doc comments](#3-doc-comments)
4. [Semantic and machine-read comments](#4-semantic-and-machine-read-comments)
5. [Cultural conventions and empirical research](#5-cultural-conventions-and-empirical-research)
6. [Synthesis: table, lineages, trade-offs](#6-synthesis-table-lineages-trade-offs)
7. [Jet today](#7-jet-today)
- [Appendix A: claims not verified](#appendix-a-claims-not-verified)
- [References](#references)

---

## 1. History and eras

### 1.1 Machine code and assemblers

Machine code has no comments: every word is an instruction or data. The
first place for human remarks was the coding sheet and, once assemblers
existed, the assembler's own source format. Two conventions became common
and survive today:

- **A comment character.** Many assemblers treat `;` as "ignore to end of
  line" (MASM, NASM and most microprocessor assemblers)†. This is the root of
  the `;` comment that INI files and the Lisp family also use, though no
  source found here documents a direct line of descent between them.
- **A column rule.** IBM System/360 assembler treats a line with `*` in
  column 1 as a comment line, and anything after the operand field (separated
  by a blank) as a remark†. The "remark after the operands" rule means that
  the end-of-line comment needs no marker at all: the fixed field layout
  already says where code stops.

### 1.2 Punched cards and column-based comments

When source was a deck of 80-column cards, position carried meaning, and
comments were marked by a character in a fixed column.

**FORTRAN.** The Fortran 77 standard (ANSI X3.9-1978) defines a comment line
as "any line that contains a C or an asterisk in column 1, or contains only
blank characters in columns 1 through 72", and allows comment lines anywhere
in a program unit, even between an initial line and its continuation lines
([Fortran 77 §3.2.1][f77]). The standard's lines are 72 characters long;
card columns 73-80 were conventionally used for sequence numbers and ignored
by compilers†. Fortran 90 added the `!` comment, which runs to end of line
and can follow code; free-form source supports only `!`
([Wikipedia, Comment][wiki-comment]).

```fortran
C     FIXED-FORM COMMENT: C IN COLUMN 1
      X = 1.0
      Y = 2.0   ! FORTRAN 90 END-OF-LINE COMMENT
```

**COBOL.** In fixed-form COBOL the indicator area is column 7. IBM's
Enterprise COBOL reference says an asterisk there marks a comment line, and
a slash (`/`) "causes the compiler to start a new page for the source
listing, and the corresponding source record to be treated as a comment"
([IBM, Indicator area][ibm-cobol-ind]). The slash is an early example of a
comment that also instructs a tool (the listing printer). COBOL 2002 added a
floating `*>` comment that can follow code on a line†.

**RPG.** IBM RPG's fixed form also used an asterisk in column 7 for comment
lines ([Wikipedia, IBM RPG][wiki-rpg]); free-form RPG IV uses `//`†.

The column-based designs have two properties that later designs lost: the
lexer decides whether a line is a comment by inspecting one fixed position,
and a comment can never swallow code by accident, because it can never
extend past its own line.

### 1.3 ALGOL 60: comments as a keyword

The Revised Report on ALGOL 60 has no comment character. It defines
equivalences between symbol sequences ([ALGOL 60 report][algol60]):

```
; comment <any sequence not containing ;>;        is equivalent to  ;
begin comment <any sequence not containing ;>;    is equivalent to  begin
end <any sequence not containing end or ; or else> is equivalent to end
```

Two details are notable. A comment is a statement-level construct (it may
follow only `;` or `begin`), so it cannot appear in the middle of an
expression. And the third rule makes any text after `end`, up to the next
`end`, `;` or `else`, a comment with no keyword at all, so a misplaced word
after `end` was silently ignored. ALGOL 60's `comment` was itself listed as a
*separator* among the basic symbols ([ALGOL 60 report][algol60]).

### 1.4 PL/I, BCPL, B and C: where `/* */` and `//` came from

Dennis Ritchie's history of C records both lineages in one sentence: "B uses
`/* */` to enclose comments, where BCPL uses `//`, to ignore text up to the
end of the line. The legacy of PL/I is evident here. (C++ has resurrected
the BCPL comment convention.)" ([Ritchie, The Development of the C
Language][ritchie-chist]). So `/* */` came from PL/I through B into C, and
`//` came from BCPL through C++ and, in 1999, back into C.

C did not have `//` until C99. cppreference documents a rare case where
adding it changed the meaning of valid C89 code ([cppreference, Comments
(C)][cppref-c-comment]):

```c
a = b //*divisor:*/ c
+ d; /* C89 compiles a = b / c + d;  C99 compiles a = b + d; */
```

### 1.5 Pascal, Modula-2 and Oberon

ISO 7185 Pascal uses `{ … }` as the reference representation and `(* … *)`
as an alternative for character sets without braces. The two forms are
fully interchangeable, to the point that the standard notes "a comment may
thus commence with `{` and end with `*)`, or commence with `(*` and end with
`}`" ([ISO 7185 §6.1.8][iso7185]). ISO Pascal comments do not nest: the
commentary may contain neither `}` nor `*)`.

Wirth's later languages kept only `(* … *)` and made it nest. The Oberon-07
report says comments "are arbitrary character sequences opened by the
bracket `(*` and closed by `*)`... They may be nested" ([Oberon-07
report][oberon07]). Modula-2 comments also nest ([Wikipedia,
Comment][wiki-comment]). Borland's Turbo Pascal and Delphi added `//` and
reused the brace comment for compiler directives such as `{$R+}`†.

### 1.6 The Lisp family

Lisp comments are defined by the reader, not by a separate lexer, which
gives the family its distinctive features.

- **`;` line comments with a counting convention.** The Common Lisp
  HyperSpec documents a style convention in which the number of semicolons
  signals scope: `;` comments align in a right-hand comment column and refer
  to one line; `;;` comments are indented like code and describe the code
  that follows; `;;;` comments start at the left margin and precede a
  definition; `;;;;` comments are titles ([CLHS 2.4.4.2][clhs-semi]). Emacs
  Lisp keeps the convention and Emacs's Outline minor mode treats comments
  of three or more semicolons as headings ([Emacs Lisp manual, Comment
  Tips][elisp-tips]).
- **`#| … |#` block comments, which nest.** The HyperSpec says the text "must
  be balanced with respect to other occurrences of `#|` and `|#`"
  ([CLHS 2.4.8.19][clhs-hashbar]). R7RS Scheme and Racket have the same form
  ([R7RS §2.2][r7rs]; [Racket reader][racket-reader]).
- **Datum comments.** SRFI 62 (2005) introduced `#;`, which makes the reader
  skip the next whole S-expression: `(+ 1 #;(* 2 3) 4)` reads as `(+ 1 4)`.
  Its rationale is that line and block comments "comment out slices of text,
  not S-expressions" ([SRFI 62][srfi62]). R7RS adopted it ([R7RS
  §2.2][r7rs]). Clojure's equivalent is `#_` ("The form following `#_` is
  completely skipped by the reader") ([Clojure reader][clojure-reader]).
- **`(comment …)` in Clojure** is a macro, not a comment: it "ignores body,
  yields nil" ([ClojureDocs][clojuredocs-comment]). The Clojure reader page
  notes that `#_` is "a more complete removal than the comment macro which
  yields nil" ([Clojure reader][clojure-reader]). Because the body of
  `(comment …)` must still read as valid forms, it is used for REPL scratch
  code rather than prose.

### 1.7 APL, BASIC, Forth and Smalltalk

- **APL** uses the lamp symbol `⍝` (U+235D); everything to its right is a
  comment ([Wikipedia, APL syntax and symbols][apl-wiki]).
- **BASIC.** Dartmouth BASIC used the `REM` statement; like ALGOL's
  `comment`, it is a statement, with a line number, not a lexical
  construct ([Wikipedia, Comment][wiki-comment]). Later Microsoft BASICs added
  the apostrophe `'`, which can follow code on a line; Microsoft's Visual
  Basic documentation still accepts `REM` but recommends `'` ([Microsoft,
  Comments in code (Visual Basic)][vb-comments]).
- **Forth** comments are ordinary words. `(` is an immediate word that
  parses up to `)` ([Forth 2012, `(`][forth-paren]) and `\` discards the
  rest of the line ([Forth 2012, `\`][forth-bs]). Because they are words,
  they must be separated by a space from what follows: `(comment)` is not a
  comment, `( comment)` is (analysis from the word-parsing rules).
- **Smalltalk** writes comments in double quotes, `"like this"`, because
  single quotes delimit strings†.

### 1.8 Ada, SQL, Haskell and ML

- **Ada:** "A comment starts with two adjacent hyphens and extends up to the
  end of the line" ([Ada 2022 RM §2.7][ada-rm]). Ada has no block comment.
  The design rationale for omitting one is not documented in the sources
  reached here†.
- **SQL:** `--` to end of line is the standard form. PostgreSQL's manual says
  its C-style block comments "nest, as specified in the SQL standard but
  unlike C" ([PostgreSQL §4.1.5][pg-lex]). The ISO SQL text itself was not
  checked (it is not freely available)†. Implementations differ: SQLite's
  block comments do not nest ([SQLite, Comment][sqlite-comment]); MySQL adds
  `#` comments and requires whitespace or a control character after `--`,
  so that `1--1` stays arithmetic ([MySQL, Comments][mysql-comment]).
- **Haskell:** "An ordinary comment begins with a sequence of two or more
  consecutive dashes (e.g. `--`) and extends to the following newline. The
  sequence of dashes must not form part of a legal lexeme. For example,
  `-->` or `|--` do not begin a comment, because both of these are legal
  lexemes" ([Haskell 2010 §2.3][haskell2010-lex]). Nested comments use
  `{- … -}` and nest to any depth; the same brackets carry compiler pragmas
  as `{-# … #-}` ([Haskell 2010 §2.3][haskell2010-lex]).
- **ML family:** OCaml has only `(* … *)`, which nests ([OCaml manual,
  Lexical conventions][ocaml-lex]); Standard ML likewise has only nesting
  `(* … *)`†. F# keeps `(* … *)` and adds `//` and `///` ([Microsoft, F#
  symbol reference][fsharp-symbols]).

### 1.9 Scripting languages and the `#` family

- **Shell.** POSIX token recognition says that if the current character is
  `#` (and not part of a word), "it and all subsequent characters up to, but
  excluding, the next newline shall be discarded as a comment"; if the
  previous character was part of a word, the `#` is appended to the word
  ([POSIX Shell Command Language §2.3][posix-sh]). So `echo a#b` prints
  `a#b`.
- **Tcl** goes further: `#` starts a comment only "at a point where Tcl is
  expecting the first character of the first word of a command"
  ([Tcl(n), rule 10][tcl]). A `#` after a command on the same line needs a
  preceding `;`.
- **Perl 5** has `#` line comments and no block comment; POD
  (`=pod` … `=cut`) is used for long text and for commenting out code
  ([Wikipedia, Comment][wiki-comment]).
- **Python** has only `#`. "A comment starts with a hash character (`#`) that
  is not part of a string literal, and ends at the end of the physical line"
  ([Python reference §2.1.3][python-lex]). Triple-quoted strings are often
  used as block comments, but they are expression statements, not comments
  ([Wikipedia, Comment][wiki-comment]); see 2.8 for why that matters.
- **Ruby** has `#` and a block form: "Block comments start with `=begin` and
  end with `=end`. Each should start on a separate line", and "`=begin` and
  `=end` can not be indented" ([Ruby, Comments][ruby-comments]). The form is
  inherited from Perl's POD-style line markers†.
- **Lua** uses `--`. If the text after `--` is an opening long bracket, the
  comment is a long comment that runs to the matching closing bracket. A long
  bracket of level *n* is `[`, *n* equals signs, `[`, and a long form "ends
  at the first closing long bracket of the same level" and ignores "long
  brackets of any other level" ([Lua 5.4 manual §3.1][lua-manual]). Lua
  comments therefore do not nest, but a writer can always choose a level that
  does not occur inside the text:

  ```lua
  --[==[
    this region contains ]] and --[[ ]] safely
  ]==]
  ```

- **MATLAB** uses `%` and a `%{ … %}` block form whose markers must stand
  alone on their lines; blocks can nest ([Wikipedia, Comment][wiki-comment];
  MathWorks's own page could not be fetched†).
- **TeX and LaTeX** use `%`. When LaTeX meets `%` "it ignores the rest of the
  current line, the line break, and all whitespace at the beginning of the
  next line" ([LaTeX Wikibook, Basics][latex-wikibook]). The swallowed line
  break is semantic: TeX authors end lines with `%` to prevent an unwanted
  space. LaTeX has no core block comment ([LaTeX Wikibook][latex-wikibook]).
- **Erlang** uses `%` (with `%%` by convention for whole-line comments), and,
  like Python, reads a coding comment such as `%% -*- coding: latin-1 -*-`
  ([Erlang, Character set and source file encoding][erlang-charset]).
  Erlang has no block comment†.
- **Prolog** (ISO) uses `%` and `/* … */`. ISO block comments do not nest;
  SWI-Prolog deliberately departs: "Where the ISO standard accepts
  `/* ... /* ... */` as a comment, SWI-Prolog will search for a terminating
  `*/`" ([SWI-Prolog manual §2.15.1.2][swi-nested]).
- **Visual Basic** uses `'` and `REM` ([Microsoft][vb-comments]).
- **Windows batch** uses `REM`; `::` is widely used instead, but it is a
  label that is never jumped to, not a comment, and it misbehaves inside
  parenthesised blocks†.
- **PowerShell** uses `#` and `<# … #>` block comments ([Microsoft,
  about_Comments][powershell]).
- **PHP** accepts `//`, `#` and `/* */`. Since PHP 8.0, "`#[` is no longer
  interpreted as the start of a comment, as this syntax is now used for
  attributes" ([PHP 8.0 incompatible changes][php80]), a case of a language
  reclaiming part of its comment space for syntax.
- **Raku** keeps `#` and adds embedded comments: `#` followed by a backtick
  and an opening bracket character, ending at the matching closing bracket,
  usable inline: ``if #`( why would I ever write an inline comment here? )
  True { … }`` ([Raku, Syntax][raku-syntax]).

### 1.10 Markup and data formats

- **HTML and XML** use `<!-- … -->`. XML 1.0 forbids the string `--` inside
  a comment "for compatibility" (with SGML), so `<!-- B+, B, or B--->` is not
  well-formed ([XML 1.0 §2.5][xml]). HTML 4.01, also SGML-based, told
  authors to "avoid putting two or more adjacent hyphens inside comments"
  ([HTML 4.01 §3.2.4][html401]). The current WHATWG HTML standard relaxed
  this: comment text must not start with `>` or `->` and must not contain
  `<!--`, `-->` or `--!>`, but a plain `--` is now allowed ([WHATWG HTML
  §13.1.6][whatwg-comments]). Neither has a line comment.
- **CSS** has only `/* … */`, with no line comment†.
- **JSON** has no comments ([RFC 8259][rfc8259]). Douglas Crockford's stated
  reason (2012): "I removed comments from JSON because I saw people were
  using them to hold parsing directives, a practice which would have
  destroyed interoperability." He suggested writing annotated configuration
  and piping it "through JSMin before handing it to your JSON parser"
  ([Crockford, archived post][crockford]).
- **JSON5** adds JavaScript-style comments ([JSON5 spec §7][json5]). VS Code
  defines "JSON with Comments" (`jsonc`) for its settings files, accepting
  `//` and `/* */` ([VS Code, JSON][vscode-json]).
- **YAML** uses `#`. "Comments must be separated from other tokens by white
  space characters", and "must not be used to convey content information"
  ([YAML 1.2.2 §6.6][yaml]).
- **TOML:** "A hash symbol marks the rest of the line as a comment, except
  when inside a string" ([TOML 1.0][toml]).
- **INI** has no single standard; `;` is the traditional comment character
  and many parsers also accept `#`†.
- **Make:** `#` starts a comment, and "a trailing backslash not escaped by
  another backslash will continue the comment across multiple lines"
  ([GNU make manual, What makefiles contain][gnu-make]).
- **Dockerfile:** `#` lines are comments, except that leading lines of the form
  `# directive=value` are parser directives such as `# syntax=` ([Dockerfile
  reference][dockerfile]).

### 1.11 Current systems and general-purpose languages

- **Go:** `//` line comments and `/* */` general comments, which stop "with
  the first subsequent character sequence `*/`" (no nesting). "A general
  comment containing no newlines acts like a space. Any other comment acts
  like a newline", which matters for Go's automatic semicolon insertion
  ([Go spec, Comments][go-spec]). Go has no doc-comment syntax; see 3.4.
- **Rust:** C++-style comments, and "Nested block comments are supported".
  "Non-doc comments are interpreted as a form of whitespace." Doc comments
  are sugar for attributes ([Rust Reference, Comments][rust-ref]).
- **Swift:** "Comments are treated as whitespace by the compiler...
  Nesting multiline comments is allowed, but the comment markers must be
  balanced" ([Swift, Lexical Structure][swift-lex]).
- **Kotlin:** "Block comments in Kotlin can be nested" ([Kotlin, Basic
  syntax][kotlin-syntax]).
- **Scala:** "Multi-line comments may be nested, but are required to be
  properly nested. Therefore, a comment like `/* /* */` will be rejected as
  having an unterminated comment" ([Scala 2.13 spec §1][scala-lex]).
- **Dart:** "Multi-line comments can nest" ([Dart, Comments][dart-comments]).
- **D** has two block forms: `/* */`, which does not nest, and `/+ +/`, which
  does. The D spec also states that string and comment contents are not
  tokenized, so string delimiters in a comment do not affect comment
  recognition ([D spec, Lexical][d-lex]).
- **Zig:** `//` only. "There are no multiline comments. Zig has the property
  that each line of code can be tokenized independently" ([Zig language
  reference, Comments][zig-doc]).
- **Nim:** `#` line comments, and since version 0.13.0 `#[ … ]#` block
  comments, which nest. Consecutive `#` pieces on following lines are merged
  into one comment by the lexer ([Nim manual, Comments][nim-manual]).
- **Julia:** `#` and nestable `#= … =#` ([Julia, Punctuation][julia-punct]).
- **Elixir:** `#` only†; documentation lives in module attributes (3.4).
- **Racket:** `;`, `#| |#`, `#;`, and `#!` as a line comment ([Racket
  reader][racket-reader]).

### 1.12 Esoteric languages

Esoteric languages make the comment rule the whole design.

- **Brainfuck:** "All characters other than `><+-.,[]` should be considered
  comments and ignored" ([Esolang, Brainfuck][esolang-bf]). Every comment
  must avoid those eight characters, including `.` and `,`.
- **Whitespace** inverts this: only space, tab and line feed are syntax and
  "All other characters are ignored" ([Esolang, Whitespace][esolang-ws]), so
  any visible text is a comment.
- **INTERCAL** has no comment syntax. A statement that does not parse is an
  error only if executed, and `NOT` prevents execution, so `PLEASE NOTE …`
  (read as `PLEASE NOT E…`) is the conventional comment ([Esolang,
  INTERCAL][esolang-intercal]).

### 1.13 Literate programming

Knuth's WEB (1984) inverted the usual ratio: a program is a document in which
code sections are embedded in prose, and tools produce either compilable code
or a typeset document from the same source ([Knuth, Literate
Programming][knuth-lp]).

Haskell standardized two literate formats. In "bird track" style, "a line in
which `>` is the first character is treated as part of the program; all other
lines are comments"; the convention was "first developed by Richard Bird and
Philip Wadler for Orwell" ([Haskell 2010 §10.4][haskell2010-lit]). The
alternative LaTeX style treats only text between `\begin{code}` and
`\end{code}` as program text ([Haskell 2010 §10.4][haskell2010-lit]).

```haskell
This line is commentary.

> main :: IO ()
> main = putStrLn "only the > lines are code"
```

Org mode's Babel runs and tangles source blocks inside prose documents ([Org
manual, Working with source code][org-src]). Jupyter notebooks separate
Markdown cells from code cells at the file-format level ([nbformat][nbformat]),
so prose is not a comment inside code but a sibling of it.

---

## 2. Feature dimensions

### 2.1 Line versus block

| Model | Examples | Ends at |
|---|---|---|
| Column-marked line | FORTRAN `C`, COBOL col 7, RPG col 7 | end of card/line |
| Statement comment | ALGOL 60 `comment`, BASIC `REM`, INTERCAL `PLEASE NOTE` | statement terminator |
| Marker to end of line | `//`, `#`, `--`, `;`, `%`, `!`, `'`, `⍝`, `\` | newline |
| Bracketed block | `/* */`, `(* *)`, `{ }`, `{- -}`, `#\| \|#`, `<!-- -->`, `"…"` | closing delimiter |
| Line-anchored block | Ruby `=begin`/`=end`, Perl POD, MATLAB `%{ %}` | a closing marker line |
| Leveled block | Lua `--[==[ ]==]` | closing bracket of the same level |
| Structural | Scheme `#;`, Clojure `#_` | end of the next datum |
| Inverted | Literate Haskell, Whitespace, Brainfuck | code is marked; the rest is comment |

Languages with only line comments include Ada, Python, Zig, Elixir†,
Erlang†, YAML, TOML and Tcl. Languages with only block comments include
classic C, ISO Pascal, OCaml, Standard ML†, Smalltalk†, CSS† and XML.

### 2.2 Nesting

**Who nests.** Nesting block comments: Rust, Swift, Kotlin, Scala, Dart, D
(`/+ +/` only), Haskell, OCaml, Oberon, Modula-2, Common Lisp, Scheme
(R7RS), Racket, Julia, Nim, MATLAB, SQL per the standard as PostgreSQL reads
it, PostgreSQL itself and SWI-Prolog. Non-nesting: C, C++, Java, C#,
JavaScript, Go, PHP, ISO Pascal, ISO Prolog, SQLite, HTML, XML, CSS. Lua
avoids the question with levels. (Sources per language in section 6.1.)

**Why nest.** The stated reason is commenting out code that already contains
comments. PostgreSQL: block comments nest "so that one can comment out larger
blocks of code that might contain existing block comments" ([PostgreSQL
§4.1.5][pg-lex]). SWI-Prolog adds that nesting "avoids unintended commenting"
when a closing `*/` was forgotten, because the error surfaces rather than
silently swallowing code up to the next comment's end ([SWI-Prolog
§2.15.1.2][swi-nested]). PHP's manual warns about the non-nesting failure
directly: "Make sure you don't nest 'C' style comments. It is easy to make this
mistake if you are trying to comment out a large block of code" ([PHP,
Comments][php-comments]).

**Lexer cost.** Analysis: a non-nesting `/* … */` comment is a regular
language and fits a single regular expression; a nesting comment is not
regular, because balanced brackets require counting. In practice the cost is
one integer depth counter or recursion in the lexer. OCaml's own lexer does
this with a stack of comment start positions ([OCaml
`lexer.mll`][ocaml-lexer-mll]). The cost is higher in tools built on pure
regular expressions, such as some syntax highlighters, which often
mis-highlight nested comments (analysis; not measured here).

**What nesting does not solve.** Nesting is only as robust as the lexer's view
of the commented text. The Haskell report warns that "if some code is
commented out using a nested comment, then any occurrence of `{-` or `-}`
within a string or within an end-of-line comment in that code will interfere
with the nested comments" ([Haskell 2010 §2.3][haskell2010-lex]). OCaml goes
further and lexes string literals inside comments, so `(* "*)" *)` is a
single comment; its lexer has a dedicated "unterminated string in comment"
error ([OCaml `lexer.mll`][ocaml-lexer-mll]). D chooses the opposite: comment
contents are not tokenized at all, so string delimiters in a comment are
ignored ([D spec, Lexical][d-lex]). These are three different answers to the
same problem: a comment that contains code may contain the closing delimiter
inside a string.

**Alternatives to nesting.** Lua's levels let the writer pick an unused
delimiter. Scheme's `#;` and Clojure's `#_` comment out exactly one datum,
whatever it contains, because the reader parses it. C programmers use
`#if 0 … #endif`, which cppreference lists as having "no conflict with
C-style comments" ([cppreference, Comments (C)][cppref-c-comment]). Zig
removes the block form entirely, so commenting out is always line-by-line
([Zig reference][zig-doc]).

### 2.3 Comments, strings and tokens

Almost every language specifies that a comment opener inside a string
literal does not start a comment, and that a string delimiter inside a
comment does not start a string. C states that `/*` introduces a comment
"except within a character constant, a string literal, or a comment"
([cppreference, Comments (C)][cppref-c-comment]); Go says "a comment cannot
start inside a rune or string literal, or inside a comment" ([Go
spec][go-spec]); Python's `#` must not be "part of a string literal"
([Python §2.1.3][python-lex]); TOML's `#` counts "except when inside a string"
([TOML][toml]). OCaml (strings recognized inside comments) and Haskell
(warning that they are not) are the exceptions discussed in 2.2.

Comment openers can also collide with operators. Haskell resolves `--` by
maximal munch: `-->` is an operator, `--foo` a comment ([Haskell 2010
§2.3][haskell2010-lex]). In C, `x = y/*p` begins a comment, not a division by
`*p` (analysis from the phase 3 rules in [cppreference, Translation
phases][cppref-phases]). Lua's `--` is not an operator because Lua has no
decrement operator (analysis). MySQL requires a space after `--` so that
`5--5` remains arithmetic ([MySQL, Comments][mysql-comment]).

### 2.4 End-of-line handling

Line comments differ in whether the newline belongs to the comment.

- **The newline survives.** Python: a comment "signifies the end of the
  logical line unless the implicit line joining rules are invoked" ([Python
  §2.1.3][python-lex]). POSIX shell: "The newline that ends the line is not
  considered part of the comment" ([POSIX §2.3][posix-sh]). Go: a `//`
  comment "acts like a newline", which can trigger semicolon insertion ([Go
  spec][go-spec]).
- **The newline is consumed.** TeX's `%` also eats the following line's
  leading whitespace ([LaTeX Wikibook][latex-wikibook]). Nim merges a run of
  comment lines into one comment token, and "the end of line characters
  belong to the piece" ([Nim manual][nim-manual]).
- **Which newline.** Swift ends a line comment at LF or CR ([Swift,
  Lexical Structure][swift-lex]); Zig at "the next LF byte" ([Zig
  reference][zig-doc]); Rust forbids a bare CR in doc comments ([Rust
  Reference][rust-ref]); Python normalizes CR, LF and CRLF before lexing
  ([Python §2.1.2][python-lex]).
- **End of file.** Rust's grammar allows a line comment to end at EOF ([Rust
  Reference][rust-ref]). YAML processors "must allow for the omission of the
  final comment line break" ([YAML §6.6][yaml]).

### 2.5 Line splicing, trigraphs and early escapes

Several languages apply a transformation before comments are recognized,
which lets a comment reach into the next line.

- **C and C++ backslash-newline.** Translation phase 2 deletes every
  backslash immediately followed by a newline; comments are recognized only
  in phase 3 ([cppreference, Translation phases][cppref-phases]). A `//`
  comment ending in `\` therefore swallows the next line. GCC's `-Wcomment`
  (in `-Wall`) warns "whenever a backslash-newline appears in a `//`
  comment" ([GCC warning options][gcc-warn]).
- **Trigraphs.** Before C23, `??/` was replaced by `\` in phase 1, so
  cppreference's example `// Will the next line be executed?????/` ends in a
  line splice and comments out the following line ([cppreference,
  Alternative operators][cppref-alt]). Trigraphs were removed in C23 (same
  source) and in C++17 ([cppreference, C++ alternative
  operators][cppref-cpp-alt]).
- **Java Unicode escapes.** The JLS translates `\uXXXX` escapes in step 1,
  before line terminators (step 2) and comments are recognized; it warns that
  `'\u000a'` is not a valid character literal because the escape becomes a real
  line feed ([JLS §3.3, §3.10.4][jls3]). Analysis: by the same rule, a
  `\u000a` inside a `//` comment ends the comment, and the text after it is
  compiled as code.
- **Make** continues a `#` comment across a trailing backslash ([GNU
  make][gnu-make]); Python explicitly does not: "A backslash does not
  continue a comment" ([Python §2.1.5][python-lex]).

### 2.6 Unicode, bidirectional text and Trojan Source

Comments are where most languages accept arbitrary Unicode, which made them
the vehicle for the Trojan Source attack (CVE-2021-42574, Boucher and
Anderson). It uses Unicode bidirectional control characters "embedded in
comments and strings to reorder source code characters in a way that changes
its logic": text the compiler sees inside a comment is displayed as if it
were code, or code is displayed as if it were inside a comment. The authors
recommend that compilers warn on unterminated bidirectional controls in
comments and strings and that "language specifications should formally
disallow" them ([Trojan Source][trojan]; [paper][trojan-paper]). A companion
variant using homoglyph identifiers is CVE-2021-42694 ([Trojan
Source][trojan]).

```c
/* displayed: */  /* begin admins only */ if (isAdmin) {
/* compiled:  */  /* if (isAdmin) { begin admins only */
```

Responses varied. Rust 1.56.1 (2021-11-01) added "two new deny-by-default
lints detecting the affected codepoints, respectively in string literals and
in comments" ([Rust blog][rust-cve]). GCC added `-Wbidi-chars`, which warns
about bidirectional control characters "in comments, string literals,
character constants, and identifiers" ([GCC warning options][gcc-warn]).

### 2.7 Comments as whitespace versus comments as tokens

Most language definitions erase comments early:

- C replaces "each comment ... by one space character" in phase 3, so
  `0xE/*Comment expands to a space*/+foo` is `0xE + foo`
  ([cppreference, Translation phases][cppref-phases]); a consequence is that
  "a macro cannot be used to form a comment" ([cppreference,
  Comments (C)][cppref-c-comment]).
- Haskell: "Comments are valid whitespace" ([Haskell 2010
  §2.3][haskell2010-lex]); R7RS: "Comments are treated exactly like
  whitespace" ([R7RS §2.2][r7rs]); Swift, Rust and Lua say the same
  ([Swift][swift-lex]; [Rust Reference][rust-ref]; [Lua §3.1][lua-manual]).

Some languages keep certain comments as tokens:

- Nim: "Documentation comments are tokens; they are only allowed at certain
  places in the input file as they belong to the syntax tree" ([Nim
  manual][nim-manual]).
- Zig makes a doc comment in an unexpected place a compile error,
  including "unattached documentation comment" at end of file ([Zig
  reference][zig-doc]).
- Rust's outer doc comments "must ... appear before something that accepts an
  outer attribute" ([Rust Reference][rust-ref]).
- In XML, a processor "MAY, but need not" expose comment text to the
  application ([XML §2.5][xml]).

Whether a comment is a token decides whether misplaced documentation is an
error (Nim, Zig, Rust) or silently ignored (C, Java).

### 2.8 Where comments are permitted

- **Anywhere whitespace is allowed** is the norm (Oberon: "between any two
  symbols" ([Oberon-07][oberon07]); SQLite: "anywhere whitespace can occur,
  including inside expressions" ([SQLite][sqlite-comment])).
- **Statement position only:** ALGOL 60 (after `;` or `begin`), BASIC `REM`,
  Tcl (at command start), and in effect Python's string-statement "block
  comments".
- **Python and indentation.** A line containing only whitespace and a comment
  "is ignored (i.e., no NEWLINE token is generated)", so a comment line does
  not take part in indentation ([Python §2.1.7][python-lex]); the reference
  shows a comment indented differently from the code around it in a valid
  program ([Python §2.1.8][python-lex]). A triple-quoted string used as a block
  comment, by contrast, is a statement and must be correctly indented
  (analysis). Comments are allowed inside bracketed continuation lines but "a
  line ending in a backslash cannot carry a comment" ([Python
  §2.1.5-2.1.6][python-lex]). Since Python 3.12 (PEP 701), comments are
  allowed inside a multi-line f-string replacement field, which earlier
  versions rejected ([PEP 701][pep701]).
- **Haskell layout.** Layout is computed from the column of the first lexeme,
  and the whitespace before it "may include comments" ([Haskell 2010
  §2.7][haskell2010-lex]).
- **YAML** requires whitespace before `#` ([YAML §6.6][yaml]); `key: a#b` is a
  plain scalar containing `#` (analysis).
- **Doc comments** are restricted to positions where an item follows (Rust,
  Zig, Nim; see 3). Jet attaches them to the following declaration (see 7).

### 2.9 Commenting-out idioms

| Idiom | Languages | Notes |
|---|---|---|
| Prefix each line (`//`, `#`, `--`, `;`) | nearly all | Robust; needs editor support for large regions. The only option in Zig and Python. |
| Wrap in `/* … */` | C family | Breaks at the first `*/` inside the region ([PHP manual][php-comments]). |
| Wrap in a nesting block | Rust, Swift, Haskell, OCaml, D `/+ +/` | Robust to inner comments; Haskell still breaks on `{-`/`-}` inside strings. |
| `#if 0 … #endif` | C, C++ | Preprocessor conditional; text must still lex as preprocessing tokens (analysis). |
| `if (0) { … }` | C and many others | Still compiled and type-checked ([cppreference][cppref-c-comment]). |
| Datum comment `#;`, `#_` | Scheme, Racket, Clojure | Removes exactly one form ([SRFI 62][srfi62]; [Clojure][clojure-reader]). |
| Feature expression `#+(or)` | Common Lisp | Reader conditional that is always false (convention†). |
| `(comment …)` | Clojure | Body must read; evaluates to nil ([ClojureDocs][clojuredocs-comment]). |
| Level brackets `--[==[ ]==]` | Lua | Choose a level not present inside ([Lua][lua-manual]). |
| Unused string literal | Python | Is a statement and a possible docstring. |
| `=begin`/`=end`, POD | Ruby, Perl | Markers must start in column 0 ([Ruby][ruby-comments]). |

A PHP manual user note shows a toggle idiom that exploits non-nesting:
`//*` … `/*/` … `// */` switches between two blocks by deleting one slash
([PHP, Comments][php-comments]).

---

## 3. Doc comments

### 3.1 Attachment models

| Model | How documentation reaches the item | Examples |
|---|---|---|
| Positional comment, tool-only | A comment immediately before a declaration; the compiler ignores it | Javadoc `/** */`, JSDoc, Doxygen, Go, Haddock, YARD, OCamldoc, KDoc |
| Positional comment, compiler-checked | Special comment prefix; misplacement is an error | Zig `///` `//!`, Nim `##`, Rust (via attributes) |
| Desugared to an attribute | Comment is sugar for metadata syntax | Rust `///` = `#[doc = "…"]` |
| Compiled into metadata files | Compiler emits an XML file read by IDEs | C# and F# `///`, VB.NET `'''` |
| String value positioned in code | A string literal in a set position becomes a runtime value | Python docstrings, Lisp/Clojure docstrings, Julia |
| Explicit attribute | A named attribute holds the text | Elixir `@moduledoc`/`@doc` |
| Separate document blocks | Text blocks interleaved with code, linked by tools | Perl POD, Raku declarator blocks, literate programming |

### 3.2 The C-family block-comment tradition

**Javadoc** uses `/** … */` before a declaration. The specification says the
first sentence of the main description "should be a summary sentence that
contains a concise but complete description", followed by block tags of the
form `@identifier content` ([Javadoc doc comment spec][javadoc-spec]). JDK 23
(JEP 467) added Markdown doc comments written as `///` lines ([JEP
467][jep467]).

**Doxygen** accepts several forms for C and C++: the Javadoc style
`/** … */`, the Qt style `/*! … */`, and `///` or `//!` line forms ([Doxygen,
Documenting the code][doxygen]).

**JSDoc and TypeScript.** JSDoc is a convention, not part of ECMAScript.
TypeScript reads it as type information in `.js` files: "When types can't be
inferred, they can be specified using JSDoc syntax" ([TypeScript, JS
projects][ts-js]), and it supports tags including `@type`, `@param`,
`@returns`, `@typedef` and `@template` ([TypeScript, JSDoc
reference][ts-jsdoc]). Here a comment carries the program's static types, a
semantic role that ECMAScript itself does not give comments.

**KDoc** (Kotlin) and **Scaladoc** use `/** */` with Javadoc-like tags
([KDoc][kdoc]). **Dart** recommends `///` over block doc comments
([Effective Dart][effective-dart]). **PHPDoc** uses `/** */`†.

### 3.3 Line-prefix doc comments and attributes

**C# XML documentation** uses `///` lines containing XML such as
`<summary>`; the compiler can emit these into an XML file that IDEs read
([Microsoft, XML documentation comments][csharp-xmldoc]). F# uses `///` as
well ([F# symbol reference][fsharp-symbols]).

**Rust** has four doc forms. `///` and `/** */` are outer doc comments,
"equivalent to writing `#[doc="..."]`", and `//!` and `/*! */` are inner doc
comments that document the enclosing item, "usually used to document modules
that occupy a source file". Exactly three slashes matter: `////` is an
ordinary comment, and `/***` is too ([Rust Reference][rust-ref]). Because doc
comments are attributes, `#[doc = include_str!("README.md")]` and macro-
generated docs use the same channel (analysis from the attribute
equivalence).

**Zig** has `///` (exactly three slashes, documents what follows) and `//!`
(top-level, documents the containing namespace). Both are checked: a doc
comment "in an unexpected place, such as in the middle of an expression, or
just before a non-doc comment" is a compile error ([Zig reference][zig-doc]).

**Nim** uses `##` and `##[ … ]##`; doc comments are syntax-tree tokens and
can be read by macros ([Nim manual][nim-manual]; [Wikipedia,
Comment][wiki-comment]).

**D** (Ddoc) recognizes `/** … */`, `/++ … +/` and `///` ([D spec,
Ddoc][d-ddoc]).

**Swift** documentation uses `///` or `/** */` with Markdown-based Markup
([Swift, Lexical Structure][swift-lex] points to Apple's Markup Formatting
Reference†).

**Haddock** (Haskell) uses ordinary comments with a marker: "a comment that
begins with `-- |` or `-- ^`. Seen as ordinary comments, these are ignored by
the Haskell compiler." `-- |` documents what follows, `-- ^` what precedes
([Haddock, Markup][haddock]). The `-- ^` form is unusual: it attaches
documentation backwards, to a preceding field or argument.

**OCamldoc/odoc** treat `(** … *)` as documentation†. **YARD** (Ruby) reads
`#` comments with tags such as `@param format [Symbol]` and `@return
[String]` ([YARD, Getting started][yard]). **EDoc** (Erlang) reads `%%`
comments with tags; "Tags are associated with the nearest following program
construct 'of significance'" ([EDoc][edoc]).

### 3.4 Go: convention instead of syntax

Go has no doc-comment syntax. "'Doc comments' are comments that appear
immediately before top-level package, const, func, type, and var declarations
with no intervening newlines." Conventions carry the rest: paragraphs starting
with `Deprecated:` are deprecation notices, and directive comments such as
`//go:generate` "are not considered part of a doc comment and are omitted from
rendered documentation" ([Go Doc Comments][go-doc]).

### 3.5 Docstrings: documentation as a value

**Python:** a string literal as the first statement of a module, class or
function "becomes the `__doc__` special attribute of that object" ([PEP
257][pep257]). It is a runtime value: `help()` reads it, and `python -OO`
"discard[s] docstrings" ([Python command line][python-cmdline]).

**Common Lisp** stores documentation strings retrievable through the
`documentation` generic function ([CLHS, `documentation`][clhs-doc]).
**Clojure** and **Emacs Lisp** follow the same model†.

**Julia:** "any string appearing just before an object (function, macro, type
or instance) will be interpreted as documenting it", and "no blank lines or
comments may intervene between a docstring and the documented object"
([Julia, Documentation][julia-doc]).

**Elixir** uses module attributes: "Documentation in Elixir is usually attached
to module attributes", written in Markdown ([Elixir, Writing
documentation][elixir-docs]). `@moduledoc` and `@doc` are compiled into the
module and are retrievable at run time through `Code.fetch_docs/1`†.

### 3.6 Documentation as separate blocks

**Perl POD** blocks start with a `=` directive at the start of a line and end
with `=cut`; the Perl parser skips them†. **Raku** declarator blocks attach to
code: "Declarator blocks are introduced by a special comment: either `#|` or
`#=`", which document the following or preceding declaration respectively
([Raku, Pod][raku-pod]). **Literate programming** (1.13) is the extreme case.

### 3.7 Executable documentation: doctests

| System | Form | Source |
|---|---|---|
| Python `doctest` | Searches docstrings for text that looks like interactive sessions (`>>>`) and runs them | [Python doctest][python-doctest] |
| Rust rustdoc | Fenced code blocks in doc comments are compiled and run; they pass if they compile and run without panicking | [rustdoc, Documentation tests][rustdoc-doctest] |
| Elixir ExUnit.DocTest | `iex>` examples in `@doc` are run as tests | [ExUnit.DocTest][exunit-doctest]; [Elixir docs][elixir-docs] |
| Go | `Example` functions in test files, not comments; output is checked against an `// Output:` comment† | — |
| Jet | Fenced ```` ```jet ```` blocks in `///` comments; see section 7 | spec.md:6868-6876 |

Doctests turn documentation comments from inert text into code that can fail,
which addresses the "comments drift from code" problem (5.3) for examples
only.

---

## 4. Semantic and machine-read comments

### 4.1 Interpreter and encoding lines

- **Shebang `#!`.** Dennis Ritchie introduced kernel support for interpreter
  directives in January 1980 for Version 8 Unix ([Wikipedia,
  Shebang][shebang-wiki]). It works because, in shell, Perl, Python and
  Ruby, a line beginning with `#` is already a comment (analysis). Languages
  where `#` is not a comment had to add a rule; ECMAScript's grammar now has
  a `HashbangComment` element ([ECMAScript][ecma-annexb]).
- **Encoding declarations.** Python processes a comment in the first or second
  line matching `coding[=:]\s*([-\w.]+)` as the encoding declaration and
  recommends the Emacs form `# -*- coding: <name> -*-` or the Vim form
  `# vim:fileencoding=<name>` ([Python §2.1.4][python-lex]; [PEP
  263][pep263]). Erlang reads the same Emacs-style comment ([Erlang][erlang-charset]).
  The editors' modeline convention became a language rule.
- **Ruby magic comments** such as `# frozen_string_literal: true` "must appear
  in the first comment section of a file" and change how the file is
  interpreted ([Ruby, Comments][ruby-comments]).

### 4.2 Build and compiler directives

- **Go.** Build constraints were `// +build` lines; Go 1.17 made the go
  command understand `//go:build` lines and prefer them, using Go boolean
  syntax, with gofmt synchronizing the two forms during migration ([Go 1.17
  release notes][go-117]). "It is an error for a file to have more than one
  `//go:build` line" ([cmd/go][go-cmd]). Compiler directives such as
  `//go:noinline` must be on their own line with "no space between the
  comment opening and the name of the directive, to distinguish it from a
  regular comment" ([cmd/compile][go-compile]). Go documents a general
  grammar for tool directives: `//toolname:directive arguments`, matching
  `//([a-z0-9]+):([a-z0-9]\PZ*)($|\pZ+)(.*)` ([Go Doc Comments][go-doc]).
- **TypeScript triple-slash directives** are "single-line comments containing
  a single XML tag", valid only at the top of a file, such as
  `/// <reference path="…" />` ([TypeScript, Triple-slash
  directives][ts-triple]). The same `///` prefix is a doc comment in C#, Rust,
  Zig, Dart and Jet.
- **Haskell pragmas** use the block-comment brackets: `{-# … #-}` ([Haskell
  2010 §2.3][haskell2010-lex]). A compiler that does not know a pragma can
  treat it as a comment.
- **MySQL executable comments.** In `/*! MySQL-specific code */`, "MySQL
  Server parses and executes the code within the comment ... but other SQL
  servers should ignore the extensions" ([MySQL, Comments][mysql-comment]).
- **`#pragma`** in C and C# is a preprocessor directive, not a comment
  ([Microsoft, C# preprocessor directives][csharp-pp]); it is listed here
  because it fills the role that Go and Haskell give to comments.
- **Dockerfile parser directives** (`# syntax=…`, `# escape=…`) are
  comment-shaped lines at the top of the file ([Dockerfile
  reference][dockerfile]).
- **GCC fallthrough comments.** GCC (since 2017) accepts a fallthrough
  comment in a `switch` as suppressing its warning; C++17 and C23 provide the
  `[[fallthrough]]` attribute instead ([Wikipedia, Comment][wiki-comment];
  GCC's documentation of the accepted comment forms was not checked†).

### 4.3 Types in comments

PEP 484 defined `# type:` comments for variables: "No first-class syntax
support for explicitly marking variables as being of a specific type is added
by this PEP. To help with type inference in complex cases, a comment of the
following format may be used" ([PEP 484][pep484]). Python 3.6 later added
variable annotation syntax (PEP 526)†. TypeScript's JSDoc support (3.2) is the
same idea in JavaScript.

### 4.4 Linter, formatter and coverage controls

| Tool | Comment form | Source |
|---|---|---|
| TypeScript | `// @ts-ignore`, `// @ts-expect-error` (3.9), `// @ts-check`/`// @ts-nocheck` | [TS 3.9 notes][ts39] |
| ESLint | `// eslint-disable-next-line`, `/* eslint-disable */` | [ESLint][eslint] |
| flake8 | `# noqa`, `# noqa: E731` | [flake8][flake8] |
| coverage.py | `# pragma: no cover` | [coverage.py][coverage] |
| clang-tidy | `// NOLINT`, `// NOLINTNEXTLINE` | [clang-tidy][clang-tidy] |
| HLint | `{- HLINT ignore "Eta reduce" -}` or `{-# HLINT … #-}` or `{-# ANN … #-}` | [HLint README][hlint] |
| Prettier | `// prettier-ignore`† | — |
| rustfmt | `#[rustfmt::skip]` (an attribute, not a comment)† | — |

HLint's README notes a cost of comment-based controls: `{- HLINT -}` comments
"are likely to be treated as comments in syntax highlighting, which can lead to
them being overlooked" ([HLint README][hlint]). Prettier's rationale advises
"Prefer `// eslint-disable-next-line` over `// eslint-disable-line`" because
own-line comments survive reformatting better ([Prettier
rationale][prettier-rationale]). Crockford's JSON decision (1.10) is the same
concern from the other side: once tools read comments, comments become
syntax that other implementations do not share.

### 4.5 License headers and SPDX

The Linux kernel requires an SPDX license identifier "at the first possible
line in a file which can contain a comment ... except for scripts which
require the `#!PATH_TO_INTERPRETER` in the first line", in which case it goes
on the second line ([Linux kernel, License rules][kernel-spdx]). The kernel
rules then prescribe which comment syntax to use per file type, so the comment
form is part of a machine-checked convention ([same source][kernel-spdx]).

### 4.6 Preserving comments: CST, AST and the attachment problem

Compilers discard comments; formatters, refactoring tools and IDEs must
keep them. There are two broad designs.

**Comments as trivia on tokens (concrete syntax trees).** Roslyn's syntax
trees consist of nodes, tokens and trivia; trivia are "white space, comments,
and preprocessor directives", which "are not included in the syntax tree as a
child of a node" but are kept attached to tokens "to maintain full fidelity
with the source text" ([Microsoft, Work with syntax][roslyn-syntax]). This
gives exact round-tripping; the cost is that every token carries leading and
trailing trivia lists.

**Comments beside an abstract syntax tree.** Go's `go/ast` keeps comments in
a separate list and associates them with nodes by position. A long-open Go
issue is titled "go/ast: free-floating comments are single-biggest issue when
manipulating the AST" ([golang/go#20744][go-issue-20744]): when a tool moves
or deletes nodes, comments that are not attached to them stay at their old
byte offsets.

**Formatters.** Prettier: "Prettier tries its best to keep your comments
roughly where they were, but it's no easy task because comments can be placed
almost anywhere", and it does not reflow comment content except JSDoc-style
blocks ([Prettier rationale][prettier-rationale]). rustfmt has open issues in
which comments in unusual positions are removed, for example "Block comment
removed from function signature when using unit" ([rustfmt#6667][rustfmt-6667])
and "Comments removed/eaten after generic trait header before body"
([rustfmt#5922][rustfmt-5922]). gofmt moves directive comments to the end of
a doc comment, preceded by a blank line ([Go Doc Comments][go-doc]), a case of
a formatter normalizing comment placement by rule.

Analysis: the attachment problem exists because a comment's referent is not
recorded in the source. A comment between two statements may describe the
one above, the one below, or both. Tools resolve it heuristically (own line
attaches to the next node, end-of-line attaches to the previous one) or keep
raw trivia and avoid moving code across comments. Languages that make doc
comments tokens or attributes (Rust, Zig, Nim) remove the ambiguity for
documentation, but not for ordinary comments.

---

## 5. Cultural conventions and empirical research

### 5.1 Task tags

`TODO`, `FIXME`, `XXX`, `HACK` and `BUG` are informal tags that IDEs and
linters search for. PEP 350 (2005) proposed standardizing such "codetags"
with fields for owner and date, for example `# FIXME: Seems like this loop
should be finite. <>`; it was rejected ([PEP 350][pep350]).

Storey et al. (ICSE 2008) studied task annotations through a survey, code
analysis and interviews, and report that "annotations have different meanings
and are dependent on individual, team and community use" and that managing
them raises issues "which may have negative implications for maintenance"
([Storey et al. 2008][storey2008]).

Potdar and Shihab (ICSME 2014) used comments to identify *self-admitted
technical debt* in Eclipse, Chromium OS, Apache HTTP Server and ArgoUML. They
found it in 2.4% to 31% of files, found that more experienced developers
introduce most of it, and found that only 26.3% to 63.5% of it is later
removed ([Potdar and Shihab 2014][potdar2014]).

### 5.2 Commented-out code

Commenting out is a standard debugging technique ([Wikipedia,
Comment][wiki-comment]). Whether to commit commented-out code is a style
question; with version control the usual argument is that history already
keeps old code†. Language design affects the practice: Zig and Python make
large commented-out regions line-by-line edits, while nesting block comments
and `#;`/`#_` make them one edit (2.9).

### 5.3 "Comments lie" and self-documenting code

Two positions recur. One holds that code should explain itself and comments
are a fallback that drifts out of date; Robert C. Martin's *Clean Code* (2008),
chapter 4, is commonly cited for it†. The other holds that comments carry
information code cannot, especially intent, rationale and abstractions; John
Ousterhout's *A Philosophy of Software Design* (2018) is commonly cited for
it†. Wikipedia summarizes the middle view that "what matters is that they are
correct and kept in sync with the source code" ([Wikipedia,
Comment][wiki-comment]). Neither book was checked for exact wording in this
research.

The empirical record on drift:

- Fluri, Würsch and Gall (WCRE 2007), on ArgoUML, Azureus and Eclipse JDT
  Core: "newly added code ... barely gets commented", and "97% of comment
  changes are done in the same revision as the associated source code change"
  ([Fluri et al. 2007][fluri2007]).
- Tan, Yuan, Krishna and Zhou (SOSP 2007), *iComment*: extracting rules from
  comments in Linux, Mozilla, Wine and Apache, they found 60 comment-code
  inconsistencies, 33 of them new bugs and 27 bad comments ([Tan et al.
  2007][tan2007]).
- Wen, Nagy, Bavota and Lanza (ICPC 2019) mined 1.3 billion AST-level changes
  across 1,500 systems and built a taxonomy of fixed code-comment
  inconsistencies ([Wen et al. 2019][wen2019]).

### 5.4 Density and comprehension

- **Density.** Arafat and Riehle analyzed more than 5,000 open-source projects
  and found "that the comment density is independent of team and project
  size, but not of project age" ([Arafat and Riehle, ICSE 2009][arafat2009a];
  [OOPSLA 2009 companion][arafat2009b]). A specific average density figure
  is often quoted from this work; it was not verified here†.
- **Comprehension experiments.** Tenny (IEEE TSE 1988) ran a 3×2 experiment
  on a PL/I program: "without comments the procedureless program was the
  least readable and with comments it was the most readable" ([Tenny
  1988][tenny1988]). Börstler and Paech (IEEE TSE 2016), with 104 students,
  found significant differences between comment variants in *perceived*
  readability but "no significant differences between ... comment variants"
  in comprehension ([Börstler and Paech 2016][borstler2016]). Abdelsalam,
  Peitek, Bergum and Apel (Empirical Software Engineering, 2026), an
  eye-tracking study with 20 students, found the effect of comments "varies
  significantly across code snippets, ranging from a 30% decrease to a 34%
  increase in performance", and that comments attract up to 23% of fixations
  ([Abdelsalam et al.][abdelsalam2026]).
- **What comments contain.** Pascarella and Bacchelli built a taxonomy from
  2,000+ comments in six Java projects (MSR 2017), extended to 40,000+ lines
  of comments in 14 projects (EMSE 2019) ([Pascarella and Bacchelli
  2017][pascarella2017]; [2019][pascarella2019]). Steidl, Hummel and Juergens
  (ICPC 2013) proposed a comment-quality model using machine-learned comment
  categories for Java and C/C++ ([Steidl et al. 2013][steidl2013]).

Analysis: the evidence supports two modest claims. Comments are widespread
and stable in density across project sizes; their effect on comprehension
depends strongly on content and context, and student-based experiments
disagree on its size. No study found here measured the effect of comment
*syntax* (nesting, delimiters) on errors.

---

## 6. Synthesis: table, lineages, trade-offs

### 6.1 Comparison table

"—" means the language has no such form. "Nests" refers to the block form.
A † in a row means at least one cell in that row was not checked against a
primary source; the source column names what was checked.

| # | Language | Line | Block | Nests | Doc form | Notable quirk | Source |
|---|---|---|---|---|---|---|---|
| 1 | IBM S/360 assembler | `*` in col 1 | — | — | — | Text after operands is a remark† | † |
| 2 | x86 assemblers (MASM, NASM) | `;` | — | — | — | Root of the `;` family† | † |
| 3 | FORTRAN (fixed form, to 77) | `C` or `*` in col 1 | — | — | — | All-blank line is a comment line | [f77] |
| 4 | Fortran 90+ | `!` | — | — | tool conventions† | Free form accepts only `!` | [wiki-comment] |
| 5 | COBOL (fixed form) | `*` in col 7 | — | — | — | `/` in col 7 = comment + page eject | [ibm-cobol-ind] |
| 6 | COBOL 2002+ | `*>` floating† | — | — | — | Can follow code† | † |
| 7 | RPG (fixed form) | `*` in col 7 | — | — | — | Column-typed spec lines | [wiki-rpg] |
| 8 | ALGOL 60 | `comment …;` | same | No | — | Text after `end` up to `;`/`end`/`else` is commentary | [algol60] |
| 9 | PL/I | — | `/* */` | No | — | Source of C's block comment | [ritchie-chist] |
| 10 | BCPL | `//` | † | — | — | Source of C++'s `//` | [ritchie-chist] |
| 11 | B | — | `/* */` | No | — | Took `/* */` from PL/I | [ritchie-chist] |
| 12 | C (C89) | — | `/* */` | No | Doxygen (tool) | Comment becomes one space in phase 3 | [cppref-c-comment] |
| 13 | C (C99-C23) | `//` | `/* */` | No | Doxygen (tool) | `\`-newline extends `//`; `??/` until C23 | [cppref-c-comment]; [cppref-alt] |
| 14 | C++ | `//` | `/* */` | No | Doxygen `///`, `/** */` | Trigraphs removed in C++17 | [cppref-cpp-alt]; [doxygen] |
| 15 | C# | `//` | `/* */` | No | `///` XML | XML emitted for IDEs | [csharp-xmldoc] |
| 16 | Java | `//` | `/* */` | No | `/** */`; `///` Markdown (JDK 23) | `\u000a` is translated before comments | [jls3]; [jep467] |
| 17 | JavaScript | `//` | `/* */` | No | JSDoc (tool) | Annex B `<!--`/`-->` in scripts; `#!` hashbang | [ecma-annexb] |
| 18 | TypeScript | `//` | `/* */` | No | JSDoc/TSDoc | `///` is a compiler directive | [ts-triple] |
| 19 | Go | `//` | `/* */` | No | Plain comment before decl | `//go:` directives; multi-line `/* */` acts as newline | [go-spec]; [go-doc] |
| 20 | Rust | `//` | `/* */` | Yes | `///` `//!` `/** */` `/*! */` | Doc comments = `#[doc]` attributes | [rust-ref] |
| 21 | Swift | `//` | `/* */` | Yes | `///`, `/** */`† | Markers must balance | [swift-lex] |
| 22 | Kotlin | `//` | `/* */` | Yes | KDoc `/** */` | — | [kotlin-syntax]; [kdoc] |
| 23 | Scala | `//` | `/* */` | Yes | Scaladoc `/** */`† | `/* /* */` is an error | [scala-lex] |
| 24 | D | `//` | `/* */`, `/+ +/` | `/+ +/` only | `///`, `/** */`, `/++ +/` | Two block forms | [d-lex]; [d-ddoc] |
| 25 | Zig | `//` | — | — | `///`, `//!` | Every line tokenizes independently | [zig-doc] |
| 26 | Dart | `//` | `/* */` | Yes | `///` preferred | — | [dart-comments]; [effective-dart] |
| 27 | PHP | `//`, `#` | `/* */` | No | PHPDoc `/** */`† | `#[` became attribute syntax in 8.0 | [php-comments]; [php80] |
| 28 | Perl 5 | `#` | — (POD) | — | POD | POD markers at line start† | [wiki-comment] |
| 29 | Raku | `#` | `` #`( ) `` | † | `#\|`, `#=` | Any bracket pair after `` #` `` | [raku-syntax]; [raku-pod] |
| 30 | Python | `#` | — | — | Docstring (`__doc__`) | Coding line; `-OO` drops docstrings | [python-lex]; [pep257] |
| 31 | Ruby | `#` | `=begin`/`=end` | No† | RDoc/YARD comments | Markers cannot be indented; magic comments | [ruby-comments]; [yard] |
| 32 | Lua | `--` | `--[[ ]]`, `--[==[ ]==]` | No (levels) | LDoc `---`† | Choose a level to avoid collisions | [lua-manual] |
| 33 | POSIX shell | `#` | — | — | — | `#` inside a word is literal | [posix-sh] |
| 34 | PowerShell | `#` | `<# #>` | No† | Comment-based help† | — | [powershell] |
| 35 | Tcl | `#` | — | — | — | Comment only where a command may start | [tcl] |
| 36 | R | `#` | — | — | roxygen2 `#'`† | No block form† | † |
| 37 | Julia | `#` | `#= =#` | Yes | String before definition | No blank line between doc and object | [julia-punct]; [julia-doc] |
| 38 | Nim | `#` | `#[ ]#` | Yes | `##`, `##[ ]##` | Doc comments are AST tokens | [nim-manual] |
| 39 | Elixir | `#` | —† | — | `@moduledoc`, `@doc` | Doctests from `iex>` | [elixir-docs]; [exunit-doctest] |
| 40 | Erlang | `%` | —† | — | EDoc `%% @doc` | Emacs-style coding comment | [erlang-charset]; [edoc] |
| 41 | Prolog (ISO) | `%` | `/* */` | No (SWI: yes) | PlDoc† | SWI deviates from ISO on nesting | [swi-nested] |
| 42 | Common Lisp | `;` | `#\| \|#` | Yes | Docstring | `;` to `;;;;` scope convention | [clhs-semi]; [clhs-hashbar] |
| 43 | Emacs Lisp | `;` | —† | — | Docstring† | `;;;` comments are outline headings | [elisp-tips] |
| 44 | Scheme (R7RS) | `;` | `#\| \|#` | Yes | — | `#;` datum comment | [r7rs]; [srfi62] |
| 45 | Racket | `;`, `#!` | `#\| \|#` | Yes | Scribble (separate)† | `#;` datum comment | [racket-reader] |
| 46 | Clojure | `;` | — | — | Docstring† | `#_` discard; `(comment …)` yields nil | [clojure-reader]; [clojuredocs-comment] |
| 47 | Haskell | `--` | `{- -}` | Yes | Haddock `-- \|`, `-- ^` | `-->` is an operator; `{-# #-}` pragmas | [haskell2010-lex]; [haddock] |
| 48 | Literate Haskell | non-`>` lines | `\begin{code}` style | — | — | Code is marked, prose is default | [haskell2010-lit] |
| 49 | Standard ML | — | `(* *)` | Yes† | — | No line comment† | † |
| 50 | OCaml | — | `(* *)` | Yes | `(** *)`† | Strings are lexed inside comments | [ocaml-lex]; [ocaml-lexer-mll] |
| 51 | F# | `//` | `(* *)` | † | `///` XML | — | [fsharp-symbols] |
| 52 | Pascal (ISO 7185) | — | `{ }`, `(* *)` | No | — | `{ … *)` is a legal comment | [iso7185] |
| 53 | Turbo Pascal / Delphi | `//` | `{ }`, `(* *)` | No† | `///` XML† | `{$…}` compiler directives† | † |
| 54 | Modula-2 | — | `(* *)` | Yes | — | — | [wiki-comment] |
| 55 | Oberon-07 | — | `(* *)` | Yes | — | Between any two symbols | [oberon07] |
| 56 | Ada | `--` | — | — | GNATdoc† | No block form | [ada-rm] |
| 57 | SQL (ISO) | `--` | `/* */` | Yes (per PostgreSQL) | — | ISO text not checked† | [pg-lex] |
| 58 | PostgreSQL | `--` | `/* */` | Yes | `COMMENT ON` (catalog)† | — | [pg-lex] |
| 59 | MySQL | `-- ` (space), `#` | `/* */` | † | — | `/*! … */` is executed | [mysql-comment] |
| 60 | SQLite | `--` | `/* */` | No | — | Comments allowed inside expressions | [sqlite-comment] |
| 61 | APL | `⍝` | — | — | — | Lamp symbol U+235D | [apl-wiki] |
| 62 | Dartmouth BASIC | `REM` | — | — | — | Comment is a numbered statement | [wiki-comment] |
| 63 | Visual Basic / VB.NET | `'`, `REM` | — | — | `'''` XML (VB.NET)† | — | [vb-comments] |
| 64 | Windows batch | `REM`, `::`† | — | — | — | `::` is an unused label† | † |
| 65 | Forth | `\` | `( )` | No | — | `(` is a word; needs a following space | [forth-paren]; [forth-bs] |
| 66 | Smalltalk | — | `"…"`† | No† | Class comments† | Strings use single quotes | † |
| 67 | MATLAB | `%` | `%{ %}` | Yes | Leading comment block = help† | Block markers alone on their lines | [wiki-comment] |
| 68 | TeX / LaTeX | `%` | — | — | `.dtx`/docstrip† | `%` also eats the newline and next-line indent | [latex-wikibook] |
| 69 | GNU Make | `#` | — | — | — | Trailing `\` continues a comment | [gnu-make] |
| 70 | Dockerfile | `#` | — | — | — | `# syntax=` parser directives | [dockerfile] |
| 71 | HTML (WHATWG) | — | `<!-- -->` | No | — | May not contain `<!--`, `-->`, `--!>` | [whatwg-comments] |
| 72 | XML 1.0 | — | `<!-- -->` | No | — | `--` forbidden inside | [xml] |
| 73 | CSS | — | `/* */` | No | — | No line comment† | † |
| 74 | JSON | — | — | — | — | Removed to stop parsing directives | [rfc8259]; [crockford] |
| 75 | JSON5 | `//` | `/* */` | † | — | — | [json5] |
| 76 | JSONC (VS Code) | `//` | `/* */` | † | — | Also allows trailing commas (discouraged) | [vscode-json] |
| 77 | YAML 1.2 | `#` | — | — | — | Needs whitespace before `#` | [yaml] |
| 78 | TOML 1.0 | `#` | — | — | — | — | [toml] |
| 79 | INI | `;` (often `#`)† | — | — | — | No single standard† | † |
| 80 | Brainfuck | any non-command character | — | — | — | Comments may not contain `.` or `,` | [esolang-bf] |
| 81 | Whitespace | any visible character | — | — | — | Only SP, TAB, LF are code | [esolang-ws] |
| 82 | INTERCAL | `PLEASE NOTE …` | — | — | — | An unexecuted, unparseable statement | [esolang-intercal] |
| 83 | Jet | `//` | `/* */` | Yes | `///` | `jet test` runs `///` examples | CoreSurface.jet:209-220 |

### 6.2 Lineages of comment delimiters

The lineages below group languages by delimiter. Historical links that are
documented are cited; the others are resemblances, not proven descent.

**The `//` family.** BCPL `//` → (skipped by B and C) → C++ → C99, Java, C#,
JavaScript, Go, Rust, Swift, Kotlin, Scala, Dart, D, Zig, PHP, F#, JSON5,
Jet ([Ritchie][ritchie-chist]). Its block companion is the **`/* */`
family**: PL/I → B → C and all of the above, plus CSS, SQL dialects and
Prolog. Within it, the nesting sub-branch (Rust, Swift, Kotlin, Scala, Dart,
D `/+ +/`, SQL as PostgreSQL reads it, SWI-Prolog, Jet) diverges from C on
one rule. The `///` doc sub-branch (C#, Rust, Zig, Dart, Java 23 Markdown,
Jet) and the `/** */` sub-branch (Javadoc, JSDoc, KDoc, PHPDoc, Doxygen) are
conventions layered on top.

**The `#` family.** Unix shell → awk, Perl, Tcl, Python, Ruby, R, PowerShell,
Make, YAML, TOML, Nim, Julia, Elixir, CoffeeScript, Dockerfile, and PHP and
MySQL as second forms. Analysis: the shebang (4.1) depends on `#` being a
comment, which helped keep `#` the comment character of Unix scripting
languages. Block extensions are all different: Ruby `=begin`, PowerShell
`<# #>`, Nim `#[ ]#`, Julia `#= =#`, Raku `` #`( ) ``.

**The `--` family.** Ada, SQL, Haskell (with `{- -}`), Lua (with long
brackets), Eiffel†, VHDL†, AppleScript ([Wikipedia, Comment][wiki-comment]).
No documented common ancestor was found; Ada and SQL both predate Haskell and
Lua.

**The `;` family.** Assemblers, the Lisp family (with `#| |#` and `#;`), INI
files, and Rebol†. Lisp's semicolon-count convention is unique to it
([CLHS][clhs-semi]).

**The `%` family.** TeX/LaTeX, MATLAB (with `%{ %}`), Erlang, Prolog (with
`/* */`), PostScript†. No common ancestor documented.

**The `(* *)` family.** Pascal's alternative representation → Modula-2,
Oberon, ML, OCaml, F#, Mathematica†, AppleScript†. The ML branch nests;
ISO Pascal does not ([ISO 7185][iso7185]; [Oberon-07][oberon07];
[OCaml][ocaml-lex]).

**Singletons.** APL `⍝`, BASIC `REM` and `'`, Fortran `!` and `C`, COBOL
column 7, Forth `\` and `( )`, Smalltalk `"…"`, HTML/XML `<!-- -->`, Lua's
leveled brackets, Haskell's `{- -}`, Clojure `#_`, and the inverted designs
(literate programming, Whitespace, Brainfuck).

### 6.3 Recurring trade-offs

| Trade-off | One end | Other end | Examples |
|---|---|---|---|
| Lexer simplicity vs commenting-out convenience | Line comments only; each line lexes alone | Nesting blocks | Zig ([reference][zig-doc]) vs Rust, Haskell |
| Nesting vs content freedom | Non-nesting: any text but `*/` | Nesting: unbalanced `/*` in prose or a string can break the comment | C vs Haskell's string warning ([Haskell 2010][haskell2010-lex]) |
| Text vs structure | Comment out characters | Comment out a parsed datum | `/* */` vs `#;`, `#_` ([SRFI 62][srfi62]) |
| Erase early vs keep | Comments become whitespace before parsing | Comments are tokens or trivia | C phase 3 vs Nim doc tokens, Roslyn trivia |
| Tool directives in comments | Cheap, backwards compatible, invisible to old compilers | Easy to overlook; can fragment a format | Go `//go:`, MySQL `/*!`; Crockford on JSON; HLint warning |
| Doc as comment vs doc as value | Zero runtime cost; tool-only | Introspectable at run time; costs memory | Javadoc vs Python `__doc__`, Elixir `@doc` |
| Doc placement checked vs free | Misplaced doc is an error | Misplaced doc is silently ignored | Zig, Nim, Rust vs C, Java |
| Unicode freedom vs review safety | Any code point in comments | Restricted bidirectional controls | C historically vs Rust 1.56.1 lints, GCC `-Wbidi-chars` |
| Early transformations | Splicing/escapes before comments | Comments recognized on raw text | C `\`-newline, Java `\u000a` vs Python "a backslash does not continue a comment" |

### 6.4 Similarities and differences in brief

Similarities: nearly every language has a line comment that runs to the end
of the line; nearly every language treats comments as whitespace for
parsing; nearly every language refuses to start a comment inside a string;
and nearly every ecosystem has, sooner or later, put tool instructions into
comments.

Differences: whether a block form exists and whether it nests; whether the
lexer knows about strings inside comments; what happens to the newline;
whether pre-lexing transformations (splices, trigraphs, Unicode escapes) apply
inside comments; whether documentation is a comment, an attribute or a value;
and whether misplaced documentation is an error.

---

## 7. Jet today

This section describes Jet's current registered comment syntax. It recommends
nothing.

### 7.1 What the registry says

`Compiler/JetFoundation/Data/Syntax/CoreSurface.jet`, lines 209-220, registers
four comment constants:

| Line | Constant | Value | Registry note |
|---|---|---|---|
| 210 | `COMMENT_PREFIX` | `"//"` | "S5 (ratified): line comments run from this prefix to end of line." (line 209) |
| 214 | `DOC_COMMENT_PREFIX` | `"///"` | "S49 (ratified): a doc comment is a line comment that opens with this prefix. Its text is plain prose, and `jet test` runs its examples." (lines 212-213) |
| 218 | `BLOCK_COMMENT_OPEN` | `"/*"` | "S5 (ratified 2026-06-15): block comments `/* … */`, nesting allowed so a region containing other comments can always be commented out." (lines 216-217) |
| 220 | `BLOCK_COMMENT_CLOSE` | `"*/"` | (same note) |

No other constant in `CoreSurface.jet` mentions comments. In particular the
registry names no inner-doc prefix (such as Rust's or Zig's `//!`) and no
block doc-comment form (such as `/** */`).

### 7.2 What the spec adds

From `Docs/Spec/spec.md`:

- **Lexical rules.** "A line comment starts with `//` and ends at the line
  ending. A block comment starts with `/*` and ends with the matching `*/`;
  block comments nest. An unbalanced block comment is E0002 (S5)."
  (spec.md:70-72)
- **Strings.** "The lexer finds comments, so a `//` inside a string or a
  marker argument is text." (spec.md:323-324) Text inside comments "is data,
  not identifier demand" for automatic source loading. (spec.md:761-762)
- **Unicode.** Identifiers are stored in NFC, "while string and comment bytes
  are never normalized; `jet fmt` normalizes identifiers to NFC without
  altering strings or comments." (spec.md:53-56)
- **Doc attachment.** A type, field, method or function's `documentation` is
  "the `///` lines written directly above it, read up past its markers, its
  `priv` and any other comment, until a blank line or other code."
  (spec.md:315-318) A module's `doc` is "the `///` comment at the top of
  `module.jet`, or above an inline module". (spec.md:4675-4676)
- **Comments in reflection.** A ModuleInfo lists every comment in its file as
  `comments`; each CommentInfo has its `text` (without the `//`, `///` or
  `/* */` and one following space), a `span`, and a `kind` of `Line`, `Block`
  or `Documentation`. (spec.md:318-322)
- **Formatter.** "Comments are retained and reattached by source span."
  (spec.md:6731) The `package.jet` formatter "fails closed" if it cannot place
  an authored comment safely. (spec.md:6737-6739)
- **Doctests.** "A fenced ```` ```jet ```` block in a `///` doc comment is a
  doctest", named `doctest <n> of <item> in <file>`; each `EXPR // => VALUE`
  line compares the Display rendering of `EXPR` with `VALUE`, and a mismatch is
  E2901. (spec.md:6868-6876)

A search of the spec for "bidi", "directional" and "control char" found no
rule about bidirectional control characters in comments. The lexer source was
not examined for this report.

### 7.3 Placement in the landscape

Description only:

- **Lineage.** Jet is in the `//` and `/* */` family (6.2).
- **Nesting.** Jet's block comments nest, like Rust, Swift, Kotlin, Scala,
  Dart, D's `/+ +/`, Haskell and OCaml, and unlike C, C++, Java, C#,
  JavaScript and Go. The registry's stated reason, commenting out regions that
  already contain comments, is the same reason PostgreSQL and SWI-Prolog give
  (2.2). An unbalanced block comment is an error (E0002), as in Scala and
  Swift.
- **Doc comments.** Jet's `///` is a line-prefix doc form, like C#, Rust,
  Zig and Dart. Its attachment is positional (the lines directly above an item)
  and it skips past markers and other comments, a rule closer to Go's
  positional convention than to Rust's attribute desugaring; unlike Zig, the
  sources read here do not state that a misplaced `///` is an error. Jet has
  one doc form, where Rust has four and D three.
- **Doc as data.** Jet exposes documentation and all comments through
  compile-time reflection (TypeInfo `documentation`, ModuleInfo `comments`).
  The closest analogues are Nim, whose doc comments are AST tokens readable by
  macros, and Elixir and Python, whose docs are retrievable values (3.5).
- **Doctests.** Jet's `///` fenced blocks with `EXPR // => VALUE` lines are in
  the doctest tradition of Python, Rust and Elixir (3.7).
- **Formatter.** Jet's formatter keeps comments and reattaches them by source
  span, the same problem discussed in 4.6.
- **Strings.** Jet follows the majority rule that comment markers inside
  strings are text (2.3).

---

## Appendix A: claims not verified

The following claims in this document were not checked against a primary
source. Each is marked † where it appears.

1. IBM S/360 assembler `*`-in-column-1 comments and remarks after operands.
2. `;` as the comment character of MASM, NASM and most assemblers.
3. Card columns 73-80 used for sequence numbers and ignored by FORTRAN compilers.
4. COBOL 2002 floating `*>` comment (IBM's page could not be fetched).
5. Free-form RPG IV `//` comments.
6. BCPL block comment form.
7. Turbo Pascal/Delphi `//`, `{$…}` directives, nesting behaviour and `///` XML docs.
8. Smalltalk `"…"` comments (no primary source fetched).
9. Rationale for Ada's lack of a block comment.
10. ISO SQL text on nesting (relied on PostgreSQL's statement).
11. Standard ML comment rules.
12. Ruby `=begin`/`=end` inheritance from Perl and non-nesting.
13. MATLAB `%{ %}` rules and help-text convention (MathWorks page blocked).
14. Elixir, Erlang and Emacs Lisp having no block comment.
15. Windows batch `::` as a label and its failure inside parenthesised blocks.
16. CSS having no line comment (believed correct; not fetched).
17. INI `;`/`#` and the absence of a standard.
18. Swift `///` and `/** */` doc forms (the Swift book points to Apple's Markup reference, which was not fetched).
19. Scaladoc, PHPDoc, OCamldoc `(** *)`, LDoc `---`, roxygen2 `#'`, PlDoc, GNATdoc, Scribble and docstrip forms.
20. Clojure and Emacs Lisp docstring details; Elixir `Code.fetch_docs/1` retrieving `@doc` (the function exists in the Elixir `Code` docs; its relation to `@doc` was not read).
21. Perl POD block syntax details.
22. Go `Example` functions with `// Output:` comments.
23. Python 3.6 variable annotations (PEP 526) superseding type comments.
24. Prettier `// prettier-ignore` and rustfmt `#[rustfmt::skip]`.
25. GCC's accepted fallthrough comment forms (only Wikipedia's summary was read).
26. Common Lisp `#+(or)` commenting-out idiom.
27. The quoted average comment-density figure from Arafat and Riehle.
28. The positions attributed to *Clean Code* and *A Philosophy of Software Design*.
29. Membership of Eiffel, VHDL, Rebol, PostScript, Mathematica and AppleScript in the delimiter families (AppleScript `--` appears in Wikipedia's article).
30. PowerShell block-comment nesting and comment-based help; Raku embedded-comment bracket matching beyond the documented example.
31. JSON5 and JSONC nesting; MySQL nesting; F# nesting.
32. The claim that version control is the usual argument against committed commented-out code.

---

## References

Every citation in the text links to one of the sources below.

Language specifications and manuals:

- `algol60`: Revised Report on the Algorithmic Language ALGOL 60. <https://www.masswerk.at/algol60/report.htm>
- `f77`: ANSI X3.9-1978 Fortran 77, section 3.2.1. <https://wg5-fortran.org/ARCHIVE/Fortran77.html>
- `ibm-cobol-ind`: IBM Enterprise COBOL: Indicator area. <https://www.ibm.com/docs/en/cobol-zos/6.4.0?topic=format-indicator-area>
- `ritchie-chist`: Dennis M. Ritchie, The Development of the C Language. <https://web.archive.org/web/2015/https://www.bell-labs.com/usr/dmr/www/chist.html>
- `cppref-c-comment`: cppreference: Comments (C). <https://en.cppreference.com/w/c/comment>
- `cppref-phases`: cppreference: Translation phases (C). <https://en.cppreference.com/w/c/language/translation_phases>
- `cppref-alt`: cppreference: Alternative operators and tokens (C). <https://en.cppreference.com/w/c/language/operator_alternative>
- `cppref-cpp-alt`: cppreference: Alternative operator representations (C++). <https://en.cppreference.com/w/cpp/language/operator_alternative>
- `gcc-warn`: GCC: Warning Options (-Wcomment, -Wbidi-chars). <https://gcc.gnu.org/onlinedocs/gcc/Warning-Options.html>
- `iso7185`: ISO 7185 Pascal, section 6.1.8. <https://www.standardpascal.org/iso7185.html>
- `oberon07`: N. Wirth, The Programming Language Oberon (Oberon-07), section 3. <https://people.inf.ethz.ch/wirth/Oberon/Oberon07.Report.pdf>
- `clhs-semi`: CLHS 2.4.4.2 Notes about Style for Semicolon. <http://www.lispworks.com/documentation/HyperSpec/Body/02_ddb.htm>
- `clhs-hashbar`: CLHS 2.4.8.19 Sharpsign Vertical-Bar. <http://www.lispworks.com/documentation/HyperSpec/Body/02_dhs.htm>
- `clhs-doc`: CLHS: documentation. <https://www.lispworks.com/documentation/HyperSpec/Body/f_docume.htm>
- `elisp-tips`: GNU Emacs Lisp Reference Manual: Comment Tips. <https://www.gnu.org/software/emacs/manual/html_node/elisp/Comment-Tips.html>
- `r7rs`: R7RS small, section 2.2. <https://small.r7rs.org/attachment/r7rs.pdf>
- `srfi62`: SRFI 62: S-expression comments. <https://srfi.schemers.org/srfi-62/srfi-62.html>
- `racket-reader`: Racket Reference: The Reader. <https://docs.racket-lang.org/reference/reader.html>
- `clojure-reader`: Clojure: The Reader. <https://clojure.org/reference/reader>
- `clojuredocs-comment`: ClojureDocs: clojure.core/comment. <https://clojuredocs.org/clojure.core/comment>
- `forth-paren`: Forth 2012: 6.1.0080 `(` (paren). <https://forth-standard.org/standard/core/p>
- `forth-bs`: Forth 2012: 7.6.2.2535 `\` (backslash). <https://forth-standard.org/standard/block/bs>
- `ada-rm`: Ada 2022 Reference Manual 2.7 Comments. <http://www.ada-auth.org/standards/22rm/html/RM-2-7.html>
- `pg-lex`: PostgreSQL: Lexical Structure, 4.1.5 Comments. <https://www.postgresql.org/docs/current/sql-syntax-lexical.html>
- `sqlite-comment`: SQLite: SQL Comment Syntax. <https://sqlite.org/lang_comment.html>
- `mysql-comment`: MySQL 8.4: Comments. <https://dev.mysql.com/doc/refman/8.4/en/comments.html>
- `haskell2010-lex`: Haskell 2010 Report, chapter 2 (2.3 Comments). <https://www.haskell.org/onlinereport/haskell2010/haskellch2.html>
- `haskell2010-lit`: Haskell 2010 Report, chapter 10 (10.4 Literate comments). <https://www.haskell.org/onlinereport/haskell2010/haskellch10.html>
- `ocaml-lex`: OCaml manual: Lexical conventions. <https://ocaml.org/manual/5.3/lex.html>
- `ocaml-lexer-mll`: OCaml compiler lexer (comment rule, Unterminated_string_in_comment). <https://github.com/ocaml/ocaml/blob/trunk/parsing/lexer.mll>
- `fsharp-symbols`: F# symbol and operator reference. <https://learn.microsoft.com/en-us/dotnet/fsharp/language-reference/symbol-and-operator-reference/>
- `posix-sh`: POSIX.1-2024 Shell Command Language, 2.3 Token Recognition. <https://pubs.opengroup.org/onlinepubs/9799919799/utilities/V3_chap02.html>
- `tcl`: Tcl(n), rule [10] Comments. <https://www.tcl-lang.org/man/tcl8.6/TclCmd/Tcl.htm>
- `python-lex`: Python Language Reference: Lexical analysis. <https://docs.python.org/3/reference/lexical_analysis.html>
- `python-cmdline`: Python: Command line (-OO). <https://docs.python.org/3/using/cmdline.html>
- `python-doctest`: Python: doctest. <https://docs.python.org/3/library/doctest.html>
- `pep257`: PEP 257: Docstring Conventions. <https://peps.python.org/pep-0257/>
- `pep263`: PEP 263: Defining Python Source Code Encodings. <https://peps.python.org/pep-0263/>
- `pep484`: PEP 484: Type Hints (Type comments). <https://peps.python.org/pep-0484/>
- `pep701`: PEP 701: Syntactic formalization of f-strings. <https://peps.python.org/pep-0701/>
- `pep350`: PEP 350: Codetags (rejected). <https://peps.python.org/pep-0350/>
- `ruby-comments`: Ruby: Code Comments. <https://docs.ruby-lang.org/en/master/syntax/comments_rdoc.html>
- `lua-manual`: Lua 5.4 Reference Manual, 3.1 Lexical Conventions. <https://www.lua.org/manual/5.4/manual.html>
- `latex-wikibook`: LaTeX Wikibook: Basics (Comments). <https://en.wikibooks.org/wiki/LaTeX/Basics>
- `erlang-charset`: Erlang: Character Set and Source File Encoding. <https://www.erlang.org/doc/system/character_set.html>
- `edoc`: EDoc User's Guide. <https://www.erlang.org/doc/apps/edoc/chapter.html>
- `swi-nested`: SWI-Prolog manual 2.15.1.2 Nested comments. <https://www.swi-prolog.org/pldoc/man?section=nestedcomments>
- `powershell`: PowerShell: about_Comments. <https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.core/about/about_comments>
- `vb-comments`: Visual Basic: Comments in Code. <https://learn.microsoft.com/en-us/dotnet/visual-basic/programming-guide/program-structure/comments-in-code>
- `php-comments`: PHP manual: Comments. <https://www.php.net/manual/en/language.basic-syntax.comments.php>
- `php80`: PHP 8.0: Backward Incompatible Changes. <https://www.php.net/manual/en/migration80.incompatible.php>
- `raku-syntax`: Raku: Syntax (Multi-line / embedded comments). <https://docs.raku.org/language/syntax>
- `raku-pod`: Raku: Pod (Declarator blocks). <https://docs.raku.org/language/pod>
- `xml`: XML 1.0, section 2.5 Comments. <https://www.w3.org/TR/xml/>
- `html401`: HTML 4.01, 3.2.4 Comments. <https://www.w3.org/TR/html401/intro/sgmltut.html>
- `whatwg-comments`: WHATWG HTML Living Standard: 13.1.6 Comments. <https://html.spec.whatwg.org/multipage/syntax.html#comments>
- `ecma-annexb`: ECMAScript Annex B.1.1 HTML-like Comments. <https://tc39.es/ecma262/multipage/additional-ecmascript-features-for-web-browsers.html>
- `rfc8259`: RFC 8259: The JSON Data Interchange Format. <https://www.rfc-editor.org/rfc/rfc8259>
- `json5`: JSON5 specification, section 7 Comments. <https://spec.json5.org/>
- `vscode-json`: VS Code: JSON with Comments. <https://code.visualstudio.com/docs/languages/json>
- `yaml`: YAML 1.2.2, 6.6 Comments. <https://yaml.org/spec/1.2.2/>
- `toml`: TOML v1.0.0: Comment. <https://toml.io/en/v1.0.0>
- `gnu-make`: GNU make: What Makefiles Contain. <https://www.gnu.org/software/make/manual/html_node/Makefile-Contents.html>
- `dockerfile`: Dockerfile reference: Parser directives. <https://docs.docker.com/reference/dockerfile/>
- `nim-manual`: Nim Manual: Comments, Multiline comments. <https://nim-lang.org/docs/manual.html>
- `zig-doc`: Zig Language Reference: Comments. <https://ziglang.org/documentation/master/#Comments>
- `go-spec`: The Go Programming Language Specification: Comments. <https://go.dev/ref/spec#Comments>
- `go-doc`: Go Doc Comments. <https://go.dev/doc/comment>
- `go-117`: Go 1.17 Release Notes. <https://go.dev/doc/go1.17>
- `go-cmd`: cmd/go: Build constraints. <https://pkg.go.dev/cmd/go>
- `go-compile`: cmd/compile: Compiler Directives. <https://pkg.go.dev/cmd/compile>
- `rust-ref`: The Rust Reference: Comments. <https://doc.rust-lang.org/reference/comments.html>
- `rustdoc-doctest`: rustdoc: Documentation tests. <https://doc.rust-lang.org/rustdoc/write-documentation/documentation-tests.html>
- `swift-lex`: The Swift Programming Language: Lexical Structure. <https://docs.swift.org/swift-book/documentation/the-swift-programming-language/lexicalstructure/>
- `kotlin-syntax`: Kotlin: Basic syntax (Comments). <https://kotlinlang.org/docs/basic-syntax.html>
- `kdoc`: Kotlin: Document Kotlin code: KDoc. <https://kotlinlang.org/docs/kotlin-doc.html>
- `scala-lex`: Scala 2.13 Specification: Lexical Syntax. <https://scala-lang.org/files/archive/spec/2.13/01-lexical-syntax.html>
- `d-lex`: D Language Specification: Lexical. <https://dlang.org/spec/lex.html>
- `d-ddoc`: D Language Specification: Embedded Documentation. <https://dlang.org/spec/ddoc.html>
- `dart-comments`: Dart: Comments. <https://dart.dev/language/comments>
- `effective-dart`: Effective Dart: Documentation. <https://dart.dev/effective-dart/documentation>
- `julia-punct`: Julia: Punctuation. <https://docs.julialang.org/en/v1/base/punctuation/>
- `julia-doc`: Julia: Documentation. <https://docs.julialang.org/en/v1/manual/documentation/>
- `elixir-docs`: Elixir: Writing documentation. <https://hexdocs.pm/elixir/writing-documentation.html>
- `exunit-doctest`: ExUnit.DocTest. <https://hexdocs.pm/ex_unit/ExUnit.DocTest.html>
- `jls3`: Java Language Specification SE 21, chapter 3 (3.3 Unicode Escapes, 3.7 Comments). <https://docs.oracle.com/javase/specs/jls/se21/html/jls-3.html>
- `javadoc-spec`: Documentation Comment Specification for the Standard Doclet. <https://docs.oracle.com/en/java/javase/21/docs/specs/javadoc/doc-comment-spec.html>
- `jep467`: JEP 467: Markdown Documentation Comments. <https://openjdk.org/jeps/467>
- `csharp-xmldoc`: C#: XML documentation comments. <https://learn.microsoft.com/en-us/dotnet/csharp/language-reference/xmldoc/>
- `csharp-pp`: C# preprocessor directives. <https://learn.microsoft.com/en-us/dotnet/csharp/language-reference/preprocessor-directives>
- `roslyn-syntax`: Roslyn: Work with syntax (trivia). <https://learn.microsoft.com/en-us/dotnet/csharp/roslyn-sdk/work-with-syntax>
- `ts-js`: TypeScript: JS Projects Utilizing TypeScript. <https://www.typescriptlang.org/docs/handbook/intro-to-js-ts.html>
- `ts-jsdoc`: TypeScript: JSDoc Reference. <https://www.typescriptlang.org/docs/handbook/jsdoc-supported-types.html>
- `ts-triple`: TypeScript: Triple-Slash Directives. <https://www.typescriptlang.org/docs/handbook/triple-slash-directives.html>
- `ts39`: TypeScript 3.9 release notes (`// @ts-expect-error`). <https://www.typescriptlang.org/docs/handbook/release-notes/typescript-3-9.html>

Tools and documentation systems:

- `doxygen`: Doxygen: Documenting the code. <https://www.doxygen.nl/manual/docblocks.html>
- `haddock`: Haddock: Documentation and Markup. <https://haskell-haddock.readthedocs.io/latest/markup.html>
- `yard`: YARD: Getting Started. <https://rubydoc.info/gems/yard/file/docs/GettingStarted.md>
- `hlint`: HLint README: Ignoring hints. <https://github.com/ndmitchell/hlint/blob/master/README.md>
- `eslint`: ESLint: Configure Rules. <https://eslint.org/docs/latest/use/configure/rules>
- `flake8`: flake8: Selecting and Ignoring Violations. <https://flake8.pycqa.org/en/latest/user/violations.html>
- `coverage`: coverage.py: Excluding code. <https://coverage.readthedocs.io/en/latest/excluding.html>
- `clang-tidy`: clang-tidy: Suppressing undesired diagnostics. <https://clang.llvm.org/extra/clang-tidy/>
- `prettier-rationale`: Prettier: Rationale (Comments). <https://prettier.io/docs/rationale>
- `kernel-spdx`: Linux kernel licensing rules. <https://docs.kernel.org/process/license-rules.html>
- `go-issue-20744`: golang/go#20744. <https://github.com/golang/go/issues/20744>
- `rustfmt-6667`: rustfmt#6667. <https://github.com/rust-lang/rustfmt/issues/6667>
- `rustfmt-5922`: rustfmt#5922. <https://github.com/rust-lang/rustfmt/issues/5922>
- `org-src`: Org manual: Working with Source Code. <https://orgmode.org/manual/Working-with-Source-Code.html>
- `nbformat`: nbformat: The Notebook file format. <https://nbformat.readthedocs.io/en/latest/format_description.html>

Security:

- `trojan`: Trojan Source: Invisible Vulnerabilities. <https://trojansource.codes/>
- `trojan-paper`: N. Boucher and R. Anderson, Trojan Source: Invisible Vulnerabilities, USENIX Security 2023. <https://arxiv.org/abs/2111.00169>
- `rust-cve`: Rust blog: Security advisory for rustc (CVE-2021-42574). <https://blog.rust-lang.org/2021/11/01/cve-2021-42574/>

History, secondary and esoteric:

- `wiki-comment`: Wikipedia: Comment (computer programming). <https://en.wikipedia.org/wiki/Comment_(computer_programming)>
- `wiki-rpg`: Wikipedia: IBM RPG. <https://en.wikipedia.org/wiki/IBM_RPG>
- `apl-wiki`: Wikipedia: APL syntax and symbols. <https://en.wikipedia.org/wiki/APL_syntax_and_symbols>
- `shebang-wiki`: Wikipedia: Shebang (Unix). <https://en.wikipedia.org/wiki/Shebang_(Unix)>
- `crockford`: Douglas Crockford, Comments in JSON (Google+, 2012-04-30), archived. <https://web.archive.org/web/20151209171246/https://plus.google.com/+DouglasCrockfordEsq/posts/RK8qyGVaGSr>
- `knuth-lp`: D. E. Knuth, Literate Programming, The Computer Journal 27(2), 1984. <https://doi.org/10.1093/comjnl/27.2.97>
- `esolang-bf`: Esolang wiki: Brainfuck. <https://esolangs.org/wiki/Brainfuck>
- `esolang-ws`: Esolang wiki: Whitespace. <https://esolangs.org/wiki/Whitespace>
- `esolang-intercal`: Esolang wiki: INTERCAL. <https://esolangs.org/wiki/INTERCAL>

Empirical studies:

- `storey2008`: M.-A. Storey, J. Ryall, R. I. Bull, D. Myers, J. Singer, TODO or to bug, ICSE 2008. <https://doi.org/10.1145/1368088.1368123>
- `potdar2014`: A. Potdar, E. Shihab, An Exploratory Study on Self-Admitted Technical Debt, ICSME 2014. <https://doi.org/10.1109/icsme.2014.31>
- `fluri2007`: B. Fluri, M. Würsch, H. C. Gall, Do Code and Comments Co-Evolve?, WCRE 2007. <https://doi.org/10.1109/wcre.2007.21>
- `tan2007`: L. Tan, D. Yuan, G. Krishna, Y. Zhou, /\*iComment: bugs or bad comments?\*/, SOSP 2007. <https://doi.org/10.1145/1294261.1294276>
- `wen2019`: F. Wen, C. Nagy, G. Bavota, M. Lanza, A Large-Scale Empirical Study on Code-Comment Inconsistencies, ICPC 2019. <https://doi.org/10.1109/icpc.2019.00019>
- `arafat2009a`: O. Arafat, D. Riehle, The comment density of open source software code, ICSE 2009 companion. <https://doi.org/10.1109/icse-companion.2009.5070980>
- `arafat2009b`: O. Arafat, D. Riehle, The commenting practice of open source, OOPSLA 2009 companion. <https://doi.org/10.1145/1639950.1640047>
- `tenny1988`: T. Tenny, Program readability: procedures versus comments, IEEE TSE 1988. <https://doi.org/10.1109/32.6171>
- `borstler2016`: J. Börstler, B. Paech, The Role of Method Chains and Comments in Software Readability and Comprehension, IEEE TSE 2016. <https://doi.org/10.1109/tse.2016.2527791>
- `abdelsalam2026`: Y. Abdelsalam, N. Peitek, A. Bergum, S. Apel, The Effect of Comments on Program Comprehension: An Eye-tracking Study, Empirical Software Engineering. <https://doi.org/10.1007/s10664-025-10721-2>
- `pascarella2017`: L. Pascarella, A. Bacchelli, Classifying Code Comments in Java Open-Source Software Systems, MSR 2017. <https://doi.org/10.1109/msr.2017.63>
- `pascarella2019`: L. Pascarella et al., Classifying code comments in Java software systems, EMSE 2019. <https://doi.org/10.1007/s10664-019-09694-w>
- `steidl2013`: D. Steidl, B. Hummel, E. Juergens, Quality analysis of source code comments, ICPC 2013. <https://doi.org/10.1109/icpc.2013.6613836>

<!-- Link reference definitions for the citations above. -->

[algol60]: https://www.masswerk.at/algol60/report.htm "Revised Report on the Algorithmic Language ALGOL 60"
[f77]: https://wg5-fortran.org/ARCHIVE/Fortran77.html "ANSI X3.9-1978 Fortran 77, section 3.2.1"
[ibm-cobol-ind]: https://www.ibm.com/docs/en/cobol-zos/6.4.0?topic=format-indicator-area "IBM Enterprise COBOL: Indicator area"
[ritchie-chist]: https://web.archive.org/web/2015/https://www.bell-labs.com/usr/dmr/www/chist.html "Dennis M. Ritchie, The Development of the C Language"
[cppref-c-comment]: https://en.cppreference.com/w/c/comment "cppreference: Comments (C)"
[cppref-phases]: https://en.cppreference.com/w/c/language/translation_phases "cppreference: Translation phases (C)"
[cppref-alt]: https://en.cppreference.com/w/c/language/operator_alternative "cppreference: Alternative operators and tokens (C)"
[cppref-cpp-alt]: https://en.cppreference.com/w/cpp/language/operator_alternative "cppreference: Alternative operator representations (C++)"
[gcc-warn]: https://gcc.gnu.org/onlinedocs/gcc/Warning-Options.html "GCC: Warning Options (-Wcomment, -Wbidi-chars)"
[iso7185]: https://www.standardpascal.org/iso7185.html "ISO 7185 Pascal, section 6.1.8"
[oberon07]: https://people.inf.ethz.ch/wirth/Oberon/Oberon07.Report.pdf "N. Wirth, The Programming Language Oberon (Oberon-07), section 3"
[clhs-semi]: http://www.lispworks.com/documentation/HyperSpec/Body/02_ddb.htm "CLHS 2.4.4.2 Notes about Style for Semicolon"
[clhs-hashbar]: http://www.lispworks.com/documentation/HyperSpec/Body/02_dhs.htm "CLHS 2.4.8.19 Sharpsign Vertical-Bar"
[clhs-doc]: https://www.lispworks.com/documentation/HyperSpec/Body/f_docume.htm "CLHS: documentation"
[elisp-tips]: https://www.gnu.org/software/emacs/manual/html_node/elisp/Comment-Tips.html "GNU Emacs Lisp Reference Manual: Comment Tips"
[r7rs]: https://small.r7rs.org/attachment/r7rs.pdf "R7RS small, section 2.2"
[srfi62]: https://srfi.schemers.org/srfi-62/srfi-62.html "SRFI 62: S-expression comments"
[racket-reader]: https://docs.racket-lang.org/reference/reader.html "Racket Reference: The Reader"
[clojure-reader]: https://clojure.org/reference/reader "Clojure: The Reader"
[clojuredocs-comment]: https://clojuredocs.org/clojure.core/comment "ClojureDocs: clojure.core/comment"
[forth-paren]: https://forth-standard.org/standard/core/p "Forth 2012: 6.1.0080 ( (paren)"
[forth-bs]: https://forth-standard.org/standard/block/bs "Forth 2012: 7.6.2.2535 \\ (backslash)"
[ada-rm]: http://www.ada-auth.org/standards/22rm/html/RM-2-7.html "Ada 2022 Reference Manual 2.7 Comments"
[pg-lex]: https://www.postgresql.org/docs/current/sql-syntax-lexical.html "PostgreSQL: Lexical Structure, 4.1.5 Comments"
[sqlite-comment]: https://sqlite.org/lang_comment.html "SQLite: SQL Comment Syntax"
[mysql-comment]: https://dev.mysql.com/doc/refman/8.4/en/comments.html "MySQL 8.4: Comments"
[haskell2010-lex]: https://www.haskell.org/onlinereport/haskell2010/haskellch2.html "Haskell 2010 Report, chapter 2 (2.3 Comments)"
[haskell2010-lit]: https://www.haskell.org/onlinereport/haskell2010/haskellch10.html "Haskell 2010 Report, chapter 10 (10.4 Literate comments)"
[ocaml-lex]: https://ocaml.org/manual/5.3/lex.html "OCaml manual: Lexical conventions"
[ocaml-lexer-mll]: https://github.com/ocaml/ocaml/blob/trunk/parsing/lexer.mll "OCaml compiler lexer (comment rule, Unterminated_string_in_comment)"
[fsharp-symbols]: https://learn.microsoft.com/en-us/dotnet/fsharp/language-reference/symbol-and-operator-reference/ "F# symbol and operator reference"
[posix-sh]: https://pubs.opengroup.org/onlinepubs/9799919799/utilities/V3_chap02.html "POSIX.1-2024 Shell Command Language, 2.3 Token Recognition"
[tcl]: https://www.tcl-lang.org/man/tcl8.6/TclCmd/Tcl.htm "Tcl(n), rule [10] Comments"
[python-lex]: https://docs.python.org/3/reference/lexical_analysis.html "Python Language Reference: Lexical analysis"
[python-cmdline]: https://docs.python.org/3/using/cmdline.html "Python: Command line (-OO)"
[python-doctest]: https://docs.python.org/3/library/doctest.html "Python: doctest"
[pep257]: https://peps.python.org/pep-0257/ "PEP 257: Docstring Conventions"
[pep263]: https://peps.python.org/pep-0263/ "PEP 263: Defining Python Source Code Encodings"
[pep484]: https://peps.python.org/pep-0484/ "PEP 484: Type Hints (Type comments)"
[pep701]: https://peps.python.org/pep-0701/ "PEP 701: Syntactic formalization of f-strings"
[pep350]: https://peps.python.org/pep-0350/ "PEP 350: Codetags (rejected)"
[ruby-comments]: https://docs.ruby-lang.org/en/master/syntax/comments_rdoc.html "Ruby: Code Comments"
[lua-manual]: https://www.lua.org/manual/5.4/manual.html "Lua 5.4 Reference Manual, 3.1 Lexical Conventions"
[latex-wikibook]: https://en.wikibooks.org/wiki/LaTeX/Basics "LaTeX Wikibook: Basics (Comments)"
[erlang-charset]: https://www.erlang.org/doc/system/character_set.html "Erlang: Character Set and Source File Encoding"
[edoc]: https://www.erlang.org/doc/apps/edoc/chapter.html "EDoc User's Guide"
[swi-nested]: https://www.swi-prolog.org/pldoc/man?section=nestedcomments "SWI-Prolog manual 2.15.1.2 Nested comments"
[powershell]: https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.core/about/about_comments "PowerShell: about_Comments"
[vb-comments]: https://learn.microsoft.com/en-us/dotnet/visual-basic/programming-guide/program-structure/comments-in-code "Visual Basic: Comments in Code"
[php-comments]: https://www.php.net/manual/en/language.basic-syntax.comments.php "PHP manual: Comments"
[php80]: https://www.php.net/manual/en/migration80.incompatible.php "PHP 8.0: Backward Incompatible Changes"
[raku-syntax]: https://docs.raku.org/language/syntax "Raku: Syntax (Multi-line / embedded comments)"
[raku-pod]: https://docs.raku.org/language/pod "Raku: Pod (Declarator blocks)"
[xml]: https://www.w3.org/TR/xml/ "XML 1.0, section 2.5 Comments"
[html401]: https://www.w3.org/TR/html401/intro/sgmltut.html "HTML 4.01, 3.2.4 Comments"
[whatwg-comments]: https://html.spec.whatwg.org/multipage/syntax.html#comments "WHATWG HTML Living Standard: 13.1.6 Comments"
[ecma-annexb]: https://tc39.es/ecma262/multipage/additional-ecmascript-features-for-web-browsers.html "ECMAScript Annex B.1.1 HTML-like Comments"
[rfc8259]: https://www.rfc-editor.org/rfc/rfc8259 "RFC 8259: The JSON Data Interchange Format"
[json5]: https://spec.json5.org/ "JSON5 specification, section 7 Comments"
[vscode-json]: https://code.visualstudio.com/docs/languages/json "VS Code: JSON with Comments"
[yaml]: https://yaml.org/spec/1.2.2/ "YAML 1.2.2, 6.6 Comments"
[toml]: https://toml.io/en/v1.0.0 "TOML v1.0.0: Comment"
[gnu-make]: https://www.gnu.org/software/make/manual/html_node/Makefile-Contents.html "GNU make: What Makefiles Contain"
[dockerfile]: https://docs.docker.com/reference/dockerfile/ "Dockerfile reference: Parser directives"
[nim-manual]: https://nim-lang.org/docs/manual.html "Nim Manual: Comments, Multiline comments"
[zig-doc]: https://ziglang.org/documentation/master/#Comments "Zig Language Reference: Comments"
[go-spec]: https://go.dev/ref/spec#Comments "The Go Programming Language Specification: Comments"
[go-doc]: https://go.dev/doc/comment "Go Doc Comments"
[go-117]: https://go.dev/doc/go1.17 "Go 1.17 Release Notes"
[go-cmd]: https://pkg.go.dev/cmd/go "cmd/go: Build constraints"
[go-compile]: https://pkg.go.dev/cmd/compile "cmd/compile: Compiler Directives"
[rust-ref]: https://doc.rust-lang.org/reference/comments.html "The Rust Reference: Comments"
[rustdoc-doctest]: https://doc.rust-lang.org/rustdoc/write-documentation/documentation-tests.html "rustdoc: Documentation tests"
[swift-lex]: https://docs.swift.org/swift-book/documentation/the-swift-programming-language/lexicalstructure/ "The Swift Programming Language: Lexical Structure"
[kotlin-syntax]: https://kotlinlang.org/docs/basic-syntax.html "Kotlin: Basic syntax (Comments)"
[kdoc]: https://kotlinlang.org/docs/kotlin-doc.html "Kotlin: Document Kotlin code: KDoc"
[scala-lex]: https://scala-lang.org/files/archive/spec/2.13/01-lexical-syntax.html "Scala 2.13 Specification: Lexical Syntax"
[d-lex]: https://dlang.org/spec/lex.html "D Language Specification: Lexical"
[d-ddoc]: https://dlang.org/spec/ddoc.html "D Language Specification: Embedded Documentation"
[dart-comments]: https://dart.dev/language/comments "Dart: Comments"
[effective-dart]: https://dart.dev/effective-dart/documentation "Effective Dart: Documentation"
[julia-punct]: https://docs.julialang.org/en/v1/base/punctuation/ "Julia: Punctuation"
[julia-doc]: https://docs.julialang.org/en/v1/manual/documentation/ "Julia: Documentation"
[elixir-docs]: https://hexdocs.pm/elixir/writing-documentation.html "Elixir: Writing documentation"
[exunit-doctest]: https://hexdocs.pm/ex_unit/ExUnit.DocTest.html "ExUnit.DocTest"
[jls3]: https://docs.oracle.com/javase/specs/jls/se21/html/jls-3.html "Java Language Specification SE 21, chapter 3 (3.3 Unicode Escapes, 3.7 Comments)"
[javadoc-spec]: https://docs.oracle.com/en/java/javase/21/docs/specs/javadoc/doc-comment-spec.html "Documentation Comment Specification for the Standard Doclet"
[jep467]: https://openjdk.org/jeps/467 "JEP 467: Markdown Documentation Comments"
[csharp-xmldoc]: https://learn.microsoft.com/en-us/dotnet/csharp/language-reference/xmldoc/ "C#: XML documentation comments"
[csharp-pp]: https://learn.microsoft.com/en-us/dotnet/csharp/language-reference/preprocessor-directives "C# preprocessor directives"
[roslyn-syntax]: https://learn.microsoft.com/en-us/dotnet/csharp/roslyn-sdk/work-with-syntax "Roslyn: Work with syntax (trivia)"
[ts-js]: https://www.typescriptlang.org/docs/handbook/intro-to-js-ts.html "TypeScript: JS Projects Utilizing TypeScript"
[ts-jsdoc]: https://www.typescriptlang.org/docs/handbook/jsdoc-supported-types.html "TypeScript: JSDoc Reference"
[ts-triple]: https://www.typescriptlang.org/docs/handbook/triple-slash-directives.html "TypeScript: Triple-Slash Directives"
[ts39]: https://www.typescriptlang.org/docs/handbook/release-notes/typescript-3-9.html "TypeScript 3.9 release notes (// @ts-expect-error)"

[doxygen]: https://www.doxygen.nl/manual/docblocks.html "Doxygen: Documenting the code"
[haddock]: https://haskell-haddock.readthedocs.io/latest/markup.html "Haddock: Documentation and Markup"
[yard]: https://rubydoc.info/gems/yard/file/docs/GettingStarted.md "YARD: Getting Started"
[hlint]: https://github.com/ndmitchell/hlint/blob/master/README.md "HLint README: Ignoring hints"
[eslint]: https://eslint.org/docs/latest/use/configure/rules "ESLint: Configure Rules"
[flake8]: https://flake8.pycqa.org/en/latest/user/violations.html "flake8: Selecting and Ignoring Violations"
[coverage]: https://coverage.readthedocs.io/en/latest/excluding.html "coverage.py: Excluding code"
[clang-tidy]: https://clang.llvm.org/extra/clang-tidy/ "clang-tidy: Suppressing undesired diagnostics"
[prettier-rationale]: https://prettier.io/docs/rationale "Prettier: Rationale (Comments)"
[kernel-spdx]: https://docs.kernel.org/process/license-rules.html "Linux kernel licensing rules"
[go-issue-20744]: https://github.com/golang/go/issues/20744 "golang/go#20744"
[rustfmt-6667]: https://github.com/rust-lang/rustfmt/issues/6667 "rustfmt#6667"
[rustfmt-5922]: https://github.com/rust-lang/rustfmt/issues/5922 "rustfmt#5922"
[org-src]: https://orgmode.org/manual/Working-with-Source-Code.html "Org manual: Working with Source Code"
[nbformat]: https://nbformat.readthedocs.io/en/latest/format_description.html "nbformat: The Notebook file format"

[trojan]: https://trojansource.codes/ "Trojan Source: Invisible Vulnerabilities"
[trojan-paper]: https://arxiv.org/abs/2111.00169 "N. Boucher and R. Anderson, Trojan Source: Invisible Vulnerabilities, USENIX Security 2023"
[rust-cve]: https://blog.rust-lang.org/2021/11/01/cve-2021-42574/ "Rust blog: Security advisory for rustc (CVE-2021-42574)"

[wiki-comment]: https://en.wikipedia.org/wiki/Comment_(computer_programming) "Wikipedia: Comment (computer programming)"
[wiki-rpg]: https://en.wikipedia.org/wiki/IBM_RPG "Wikipedia: IBM RPG"
[apl-wiki]: https://en.wikipedia.org/wiki/APL_syntax_and_symbols "Wikipedia: APL syntax and symbols"
[shebang-wiki]: https://en.wikipedia.org/wiki/Shebang_(Unix) "Wikipedia: Shebang (Unix)"
[crockford]: https://web.archive.org/web/20151209171246/https://plus.google.com/+DouglasCrockfordEsq/posts/RK8qyGVaGSr "Douglas Crockford, Comments in JSON (Google+, 2012-04-30), archived"
[knuth-lp]: https://doi.org/10.1093/comjnl/27.2.97 "D. E. Knuth, Literate Programming, The Computer Journal 27(2), 1984"
[esolang-bf]: https://esolangs.org/wiki/Brainfuck "Esolang wiki: Brainfuck"
[esolang-ws]: https://esolangs.org/wiki/Whitespace "Esolang wiki: Whitespace"
[esolang-intercal]: https://esolangs.org/wiki/INTERCAL "Esolang wiki: INTERCAL"

[storey2008]: https://doi.org/10.1145/1368088.1368123 "M.-A. Storey, J. Ryall, R. I. Bull, D. Myers, J. Singer, TODO or to bug, ICSE 2008"
[potdar2014]: https://doi.org/10.1109/icsme.2014.31 "A. Potdar, E. Shihab, An Exploratory Study on Self-Admitted Technical Debt, ICSME 2014"
[fluri2007]: https://doi.org/10.1109/wcre.2007.21 "B. Fluri, M. Würsch, H. C. Gall, Do Code and Comments Co-Evolve?, WCRE 2007"
[tan2007]: https://doi.org/10.1145/1294261.1294276 "L. Tan, D. Yuan, G. Krishna, Y. Zhou, /*iComment: bugs or bad comments?*/, SOSP 2007"
[wen2019]: https://doi.org/10.1109/icpc.2019.00019 "F. Wen, C. Nagy, G. Bavota, M. Lanza, A Large-Scale Empirical Study on Code-Comment Inconsistencies, ICPC 2019"
[arafat2009a]: https://doi.org/10.1109/icse-companion.2009.5070980 "O. Arafat, D. Riehle, The comment density of open source software code, ICSE 2009 companion"
[arafat2009b]: https://doi.org/10.1145/1639950.1640047 "O. Arafat, D. Riehle, The commenting practice of open source, OOPSLA 2009 companion"
[tenny1988]: https://doi.org/10.1109/32.6171 "T. Tenny, Program readability: procedures versus comments, IEEE TSE 1988"
[borstler2016]: https://doi.org/10.1109/tse.2016.2527791 "J. Börstler, B. Paech, The Role of Method Chains and Comments in Software Readability and Comprehension, IEEE TSE 2016"
[abdelsalam2026]: https://doi.org/10.1007/s10664-025-10721-2 "Y. Abdelsalam, N. Peitek, A. Bergum, S. Apel, The Effect of Comments on Program Comprehension: An Eye-tracking Study, Empirical Software Engineering"
[pascarella2017]: https://doi.org/10.1109/msr.2017.63 "L. Pascarella, A. Bacchelli, Classifying Code Comments in Java Open-Source Software Systems, MSR 2017"
[pascarella2019]: https://doi.org/10.1007/s10664-019-09694-w "L. Pascarella et al., Classifying code comments in Java software systems, EMSE 2019"
[steidl2013]: https://doi.org/10.1109/icpc.2013.6613836 "D. Steidl, B. Hummel, E. Juergens, Quality analysis of source code comments, ICPC 2013"
