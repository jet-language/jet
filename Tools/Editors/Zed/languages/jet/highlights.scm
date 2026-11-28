; Jet syntax highlighting for Zed.
; Node names here MUST exist in the compiled grammar (Tools/Editors/TreeSitter/
; grammar.js → src/node-types.json): a query naming a missing node or a string
; that is not an anonymous grammar token makes Zed drop the WHOLE language
; ("Invalid node type ..."). String literals in this file are therefore only
; anonymous grammar tokens; contextual words are colored through the named
; `keyword`, `control_keyword` and `decl_head` nodes instead of predicates.
; When several patterns capture the same node, the later pattern wins in Zed,
; so general captures come first and positional refinements follow.

; Comments
(line_comment) @comment
(block_comment) @comment
(doc_comment) @comment.doc

; Literals
(string_literal) @string
(multiline_string) @string
(raw_string) @string
(escape_sequence) @string.escape
(char_literal) @string.special
(number_literal) @number
(boolean) @boolean

; Types
(type_identifier) @type
(primitive_type) @type.builtin

; Applied rules (#Test, #Scrub(Input), #[Codable], @allow) and $facts
(attribute) @attribute
(lower_attribute) @attribute
(meta_name) @variable.special

; Keywords outside the generated anonymous set below
(keyword) @keyword
(control_keyword) @keyword.control

; D-ECO-INLINEPACKAGE1=A: the contextual carrier word is highlighted only
; inside the structural inline_package node, so `priv(package)` remains ordinary
; module-visibility syntax everywhere else.
(inline_package "package" @keyword)

; BEGIN GENERATED JET SYNTAX HIGHLIGHTS
; keyword.control: after break defer else if in loop return skip task task.all task.any task.group task.race
[
  "break"
  "else"
  "if"
  "in"
  "loop"
  "return"
] @keyword.control

; keyword.declaration: Context Impure Reactive Scrub State Test Todo Transact Unsafe add as change client distinct enum extern fn impl migration module policy priv protocol remove rename rust server state struct trait use validate via wrap
[
  "enum"
  "extern"
  "fn"
  "impl"
  "module"
  "struct"
  "trait"
  "use"
] @keyword

; keyword.ownership: uninit
; keyword.other: #build #caller #code #here #if #loop #package #phase #program #run @SOURCE @TYPES self
[
  "self"
] @keyword

; literal: Canceled DeadlineBlown None Panicked Val false true
[
  "false"
  "true"
] @constant.builtin

; type.builtin: () BTreeMap Bits Bool Budget BudgetApplies Bytes CSV Cache Char Complex Complex32 Computed Condition DBValue Decimal Derived Duration Dyn Effect EncodingError Err Event EventPolicy EventScope EventTrace F32 F64 Float HashMap Hook I16 I32 I64 I8 IOError Instant Int Iter JSON Key Measurement MemoStats PriorityQueue Ptr Queue Rank Receiver Sender Set Shared Shared.Weak SharedGuard SharedRevisionError SharedSnapshot Signal Stream String Subscription TOML Task TaskFailure U16 U32 U64 U8 UTF8Error ViewIter WatchEvent WatchHandle WatchSet YAML
[
  "Bool"
  "Char"
  "Err"
  "F32"
  "F64"
  "Float"
  "I16"
  "I32"
  "I64"
  "I8"
  "Int"
  "String"
  "U16"
  "U32"
  "U64"
  "U8"
] @type.builtin

; builtin: assert assert_eq channel check freeze input join print
; marker.rule: ABI Allow Arg As Bindgen CLI CatchAll Close Codable Commutative Comparable Context ContextKey Credential Deadline Debug Defer Deprecated DevPanel Doc Effect Equatable Error EveryField FFI FX Frame HTML Impure Inline Input Interrupt Job Kernel Layout Live Local MaxDepth Memo Meta MoveOnly MustUse NoPrelude Nondeterministic Numeric Off On Once Open Overflow PII Patchable Persist Policy Post Pre Printable Protocol Reactive Receipt Recorded Redact Region Rename Repeatable Replayable Root Runtime SQL Scalar Scrub Secret Shared Shield SingleUse Specified State States Static StepLimit Target Test Through Todo Track Transact Undo UnitFamily Unsafe Waive
; take: ^^
; sigil: # $ ... : :> <: ^
; operator: ! != % %% %%= %= & && &= &~ &~= * *= + += - -= -> .. ..< .[ / /% /%= /= < << <<= <= <=> <> == > >= >> >>= ? ?. ?? | |= |> || ~ ~=
; END GENERATED JET SYNTAX HIGHLIGHTS

; Operators and punctuation
[
  "!" "!=" "%" "%%" "%%=" "%=" "&" "&&" "&=" "*" "*=" "+" "+=" "-" "-=" "->"
  ".." "..." "..<" "/" "/%" "/%=" "/=" "::" ":>" "<" "<:" "<<" "<<="
  "<=" "<=>" "<>" "=" "==" "=>" ">" ">=" ">>" ">>=" "?" "?." "??" "^" "^^" "^=" "|"
  "|=" "|>" "||" "~" "~|" "~|=" "#" "$" "@"
] @operator

["(" ")" "[" "]" "{" "}"] @punctuation.bracket

["," "." ":"] @punctuation.delimiter

; Delimiters that belong to a construct (after the generic punctuation above)
(effect_row
  "-[" @operator
  "]>" @operator)
(list_import ".[" @punctuation.bracket)
(attribute_list
  "#[" @attribute
  "]" @attribute)

; The take mark `^^` in a parameter list, function type, call argument
; (`file: ^^GzFile`, `fn(^^Map)`, `archive(^^title)`), and right after a
; control word (`task ^^job`) is an ownership word, colored apart from the
; write mark `^`.
(parameters "^^" @keyword)
(arguments "^^" @keyword)
((control_keyword) . "^^" @keyword)

; `{expr}` inside a string is live Jet: the braces are delimiters and the
; expression keeps its own colors.
(interpolation
  "{" @punctuation.special
  "}" @punctuation.special) @embedded

; Contextual declaration words directly before a type name
; (`state Pending`, `protocol Checkout`, `fact Holds`).
(decl_head keyword: (identifier) @keyword)

; Definitions
(function_def name: (identifier) @function)
(function_def name: (type_identifier) @function)
(function_def name: (meta_name) @function)
(binding name: (type_identifier) @constant)
; A changeable name (`^count: 0`): its mark and its name stand apart from a
; fixed name (`total: 0`).
(binding "^" @keyword name: (identifier) @variable.special)
(label name: (type_identifier) @constant)

; Calls, members, constructors and variants
(call_expr function: (identifier) @function.call)
(method_call_expr method: (identifier) @function.method)
(member_expr field: (identifier) @property)
(constructor type: (type_identifier) @constructor)
(constructor
  type: (type_identifier) @constructor
  body: (record_body (multiline_string) @embedded))
(variant name: (type_identifier) @variant)

; Fields, record keys, named arguments, parameters
(label name: (identifier) @property)
(parameters (label name: (identifier) @variable.parameter))

