// tree-sitter grammar for Jet.
//
// Tracks the canonical syntax registry in Compiler/JetFoundation/Data/Syntax/
// (keyword/sigil/marker constants, each with a decision ID — invariant I7) plus the real code in
// Examples/*.jet. This grammar exists for editor syntax highlighting
// (Zed), not full compilation: it is permissive where the real parser is
// strict, but every keyword/sigil/marker it names is a *current* one. Retired
// spellings (`val`/`var`, `mut`/`take`/`view`, `when`/`switch`/`while`/
// `for`, bare `test`/`pure`/`todo`, and retired failure spellings are
// deliberately NOT recognized here.
//
// Run `tree-sitter generate` in this directory after editing, then rebuild the
// wasm via Tools/Editors/Zed/install.sh (FORCE=1). Tests/Guards/grammar.jet
// parses every Examples/**/*.jet with it and fails on any ERROR or MISSING node.

// BEGIN GENERATED JET SYNTAX HIGHLIGHTS
const JET_HIGHLIGHT_KEYWORD_CONTROL = ["after", "break", "else", "if", "in", "loop", "return", "skip", "task"];
const JET_HIGHLIGHT_KEYWORD_DECLARATION = ["Context", "Impure", "Reactive", "Scrub", "Test", "Todo", "Transact", "Unsafe", "as", "distinct", "enum", "extern", "fn", "impl", "module", "priv", "rust", "struct", "trait", "use"];
const JET_HIGHLIGHT_KEYWORD_OWNERSHIP = ["uninit"];
const JET_HIGHLIGHT_KEYWORD_OTHER = ["#build", "#caller", "#code", "#here", "#if", "#loop", "#package", "#phase", "#program", "#run", "@SOURCE", "@TYPES", "self"];
const JET_HIGHLIGHT_LITERAL = ["Canceled", "DeadlineBlown", "None", "Panicked", "Val", "false", "true"];
const JET_HIGHLIGHT_TYPE_BUILTIN = ["()", "BTreeMap", "Bits", "Bool", "Budget", "BudgetApplies", "Bytes", "Cache", "Char", "Complex", "Complex32", "Computed", "Condition", "DBValue", "Decimal", "Derived", "Duration", "Dyn", "Effect", "EncodingError", "Err", "Event", "EventPolicy", "EventScope", "EventTrace", "F32", "F64", "Float", "HashMap", "Hook", "I16", "I32", "I64", "I8", "IOError", "Instant", "Int", "Iter", "Key", "Measurement", "MemoStats", "PriorityQueue", "Ptr", "Queue", "Rank", "Receiver", "Sender", "Set", "Shared", "Shared.Weak", "SharedGuard", "SharedRevisionError", "SharedSnapshot", "Signal", "Stream", "String", "Subscription", "Task", "TaskFailure", "U16", "U32", "U64", "U8", "UTF8Error", "ViewIter", "WatchEvent", "WatchHandle", "WatchSet"];
const JET_HIGHLIGHT_BUILTIN = ["assert", "assert_eq", "channel", "input", "join", "print"];
const JET_HIGHLIGHT_MARKER_RULE = ["ABI", "Allow", "Arg", "As", "Bindgen", "CLI", "CatchAll", "Check", "Codable", "Commutative", "Comparable", "Context", "ContextKey", "Copy", "Credential", "Deadline", "Debug", "Defer", "Deprecated", "DevPanel", "Display", "Doc", "Effect", "Equatable", "Error", "EveryField", "FFI", "FX", "Frame", "HTML", "Impure", "Inline", "Input", "Interrupt", "Job", "Kernel", "Layout", "Linear", "Live", "Local", "MaxDepth", "Memo", "Meta", "MustUse", "NoPrelude", "Nondeterministic", "Numeric", "Off", "On", "Once", "Open", "PII", "Patchable", "Persist", "Policy", "Post", "Pre", "Reactive", "Receipt", "Recorded", "Redact", "Region", "Rename", "Repeatable", "Root", "Runtime", "SQL", "Scalar", "Scrub", "Secret", "Shared", "Shield", "Specified", "Static", "StepLimit", "Target", "Test", "Through", "Todo", "Track", "Transact", "Undo", "UnitFamily", "Unsafe", "Waive"];
const JET_HIGHLIGHT_TAKE_MARK = ["^^"];
const JET_HIGHLIGHT_SIGIL = ["#", "$", "...", ":", ":>", "<:", "^"];
const JET_HIGHLIGHT_OPERATOR = ["!", "!=", "%", "%%", "%%=", "%=", "&", "&&", "&=", "&~", "&~=", "*", "*=", "+", "+=", "-", "-=", "->", "..", "..<", ".[", "/", "/%", "/%=", "/=", "<", "<<", "<<=", "<=", "<=>", "<>", "==", ">", ">=", ">>", ">>=", "?", "?.", "??", "|", "|=", "|>", "||", "~", "~="];
const JET_MARKER_INBODY_SEPARATOR = ":";
// END GENERATED JET SYNTAX HIGHLIGHTS


// ── Design ────────────────────────────────────────────────────────────────────
// Editor grammar, not the compiler's parser. Jet source is a flat sequence of
// elements inside balanced (), [], {} and string/interpolation groups; only the
// shapes an editor colors, folds, indents or outlines get their own nodes
// (declarations, calls, members, bindings, labels, constructors, variants,
// markers, literals). Everything else is a loose element, so any current or
// future Jet syntax parses without ERROR nodes as long as its brackets balance,
// and the compiler stays the only authority on what is valid.
//
// Word keywords are split by the D-HL1 registry rules above:
// - lexer-reserved words named in the generated Zed query are anonymous
//   tokens (`fn`, `if`, `struct`, `true`, `Int`, ...);
// - the other reserved/statement words (`skip`, `task`, `as`, ...)
//   are the named `keyword` token, never anonymous, so the registry's
//   anonymous-literal guard keeps holding;
// - contextual declaration words (`fact`, ...) stay
//   identifiers and are colored only in declaration shape (`decl_head`:
//   a word directly followed by a type name).

const PREC = {
  head: 1,
  label: 2,
  member: 2,
  call: 3,
  binding: 4,
};

// Anonymous lowercase keywords that may still name a member after `.`.
const MEMBER_KEYWORDS = [
  "break", "else", "if", "in", "loop", "return", "enum", "extern",
  "fn", "impl", "module", "struct", "trait", "use", "self",
];

const OPERATORS = [
  "!", "!=", "%", "%%", "%%=", "%=", "&&", "&=", "*", "*=", "+", "+=", "-",
  "-=", "->", "..", "..<", "/", "/%", "/%=", "/=", "<", "<<", "<<=", "<=",
  "<=>", "<>", "==", ">", ">=", ">>", ">>=", "?.", "??", "^=", "|", "|=", "|>", "||",
  "~|", "~|=", "=", "=>", "&", "^", "^^", "~", "...", ":>", "<:", "#", "$", "@",
];

module.exports = grammar({
  name: "jet",

  word: ($) => $.identifier,

  // src/scanner.c scans block comments, which nest as the Jet lexer reads
  // them (S5). `_string_guard` is never produced: it marks where quoted text
  // continues, so the scanner leaves a `/*` there as text. `literal_text` is
  // a typed literal's body when it does not read as Jet elements
  // (`SQL{… 'x' …}`, `URL{https://…}`, `Regex{[}]}`).
  externals: ($) => [$.block_comment, $._string_guard, $.literal_text],

  extras: ($) => [/\s/, ";", $.line_comment, $.doc_comment, $.block_comment],

  conflicts: ($) => [
    // Before a kind word, `name:` and `owner.name:` head a declaration;
    // elsewhere `name:` is a label and `owner.name` a member read.
    [$._element, $._decl_label],
    [$._label_name, $._decl_label],
    [$.label, $._decl_label],
    // `[K: V]` is a map type; any other bracket group is a list/index/type list.
    [$._type, $._element],
    // `^name:` opens a changeable binding; any other `^` (`p: ^Player`,
    // `fn(^self)`) is the loose mark, so both readings stay open until `:`.
    [$.binding, $._operator],
  ],

  rules: {
    // D-ECO-INLINEPACKAGE1=A: one optional leading inline package record.
    source_file: ($) => seq(optional($.inline_package), repeat($._item)),

    // D-ECO-INLINEPACKAGE1=A: the carrier is contextual source structure.
    // PackageFacts owns its field grammar; tree-sitter only recognizes the
    // balanced record shell so editor spans remain intact.
    inline_package: ($) => seq("package", ":", $.record_literal),

    record_literal: ($) => seq("{", repeat($._item), "}"),

    _item: ($) => $._element,

    _element: ($) =>
      choice(
        $.function_def,
        $.struct_def,
        $.enum_def,
        $.trait_def,
        $.impl_block,
        $.module_def,
        $.decl_head,
        $.binding,
        $.inbody_marker,
        $.label,
        $.call_expr,
        $.states_member,
        $.constructor,
        $.member_expr,
        $.method_call_expr,
        $.variant,
        $.paren_expr,
        $.bracket_expr,
        $.map_type,
        $.list_import,
        $.effect_row,
        $.attribute_list,
        $.block,
        $.attribute,
        $.lower_attribute,
        $.meta_name,
        $.keyword,
        $.control_keyword,
        $.self,
        $.boolean,
        $.primitive_type,
        $.type_identifier,
        $.identifier,
        $.string_literal,
        $.multiline_string,
        $.raw_string,
        $.char_literal,
        $.number_literal,
        $._keyword_word,
        $._operator,
        ",",
        ":",
        "::",
        ".",
        "?",
        $._unknown,
      ),

    // ── Declarations ─────────────────────────────────────────────────────────
    // Every declaration is `name: value` (D-DECL-COLON1=A).
    // `name: fn<T>(params) -[Effects]> Ret E! { body }`; a signature with no
    // body (trait methods) or an extern `= "symbol"` ends at the first
    // non-signature element. `fn(Int) -> Int` is the anonymous function type.
    // A marker template (`expand: fn(self, target: Target) { … }`) emits its
    // functions in the keyword form `fn name(params) { … }`.
    function_def: ($) =>
      prec.right(
        seq(
          // `Point.render: fn(self)` defines a method of an existing type.
          optional($._decl_label),
          "fn",
          optional(field("name", $.identifier)),
          optional(field("type_parameters", $.type_parameters)),
          field("parameters", $.parameters),
          repeat($._signature_part),
          optional(field("body", $.block)),
        ),
      ),

    type_parameters: ($) => seq(choice("<", IMM("<")), repeat($._type_part), ">"),

    parameters: ($) => seq(LPAREN(), repeat($._element), ")"),

    _signature_part: ($) =>
      choice(
        $.primitive_type,
        $.type_identifier,
        $.identifier,
        $.effect_row,
        $.map_type,
        $.bracket_expr,
        $.paren_expr,
        $.attribute,
        "->",
        ".",
        "?",
        "!",
        "|",
        "&",
        "^",
        "~",
        ":",
        $.type_parameters,
      ),

    _type_part: ($) =>
      choice(
        $.primitive_type,
        $.type_identifier,
        $.identifier,
        $.map_type,
        $.bracket_expr,
        $.paren_expr,
        $.variant,
        $.type_parameters,
        $.number_literal,
        ",",
        ":",
        ".",
        "?",
        "!",
        "|",
        "&",
        "^",
        "+",
        "*",
        "/",
        "-",
        "->",
        "..",
        "=",
      ),

    struct_def: ($) => declaration($, "struct"),
    enum_def: ($) => declaration($, "enum"),
    trait_def: ($) => declaration($, "trait"),

    // `impl Type.Trait { … }`, `impl Trait for Type { … }`.
    impl_block: ($) =>
      prec.right(
        seq(
          "impl",
          optional(field("type_parameters", $.type_parameters)),
          field("type", $._head_name),
          repeat($._head_part),
          optional(field("body", $.block)),
        ),
      ),

    // `name: module { … }`, `name: module<K: Bound, value: Type> { … }`, and the C
    // import `#Import c.lib: module { … }`.
    module_def: ($) => declaration($, "module"),

    // `name:`, `Type.name:`, `c.lib:` before a declaration kind word.
    _decl_label: ($) =>
      prec.dynamic(PREC.binding, choice(
        prec(PREC.label, seq(field("name", choice($._label_name, $.type_identifier, $.meta_name)), ":")),
        seq(
          field("owner", choice($.type_identifier, $.identifier)),
          ".",
          field("name", choice($._label_name, $.type_identifier, $.meta_name)),
          ":",
        ),
      )),

    _head_name: ($) => choice($.type_identifier, $.primitive_type, $.identifier, $.meta_name, $.template_paste),

    // `#{name}`: a derive or marker template pastes a binding as the name
    // (`impl #{type_name} { … }`). Elsewhere `#` and the block are loose elements.
    template_paste: ($) => seq("#", $.block),

    _head_part: ($) =>
      choice($.type_parameters, $.paren_expr, $.bracket_expr, $.identifier, $.type_identifier, $.primitive_type, $.attribute, ".", ":", ",", "|", "+", "="),

    // Contextual declaration words (`fact`, …) directly
    // before a type name.
    decl_head: ($) =>
      prec(
        PREC.head,
        seq(field("keyword", $.identifier), field("name", $.type_identifier)),
      ),

    // ── Bindings, labels, calls, members ─────────────────────────────────────
    // `^name: value`; the immutable `name: value`, `LIMIT: #run { … }` and
    // `outer: loop` are labels.
    binding: ($) =>
      prec.dynamic(
        PREC.binding,
        seq(
          "^",
          field("name", choice($.identifier, $.type_identifier, $.lower_attribute, $.meta_name)),
          ":",
        ),
      ),

    // `#X: value` written inside a declaration's body: one of that
    // declaration's markers, the same as `#X(value)` above it.
    inbody_marker: ($) =>
      prec(PREC.binding, seq(field("name", $.attribute), JET_MARKER_INBODY_SEPARATOR)),

    // `field: Type`, `key: value`, `LIMIT: 10`, named arguments and manifest keys.
    label: ($) => prec(PREC.label, seq(field("name", choice($._label_name, $.type_identifier)), ":")),

    // Reserved words still name record fields and arguments (`copy: "x"`).
    _label_name: ($) =>
      prec(PREC.label, choice(
        $.identifier,
        alias($.keyword, $.identifier),
        alias($.control_keyword, $.identifier),
        ...MEMBER_KEYWORDS.map((word) => alias(word, $.identifier)),
      )),

    call_expr: ($) =>
      prec(
        PREC.call,
        seq(field("function", $.identifier), field("arguments", $.arguments)),
      ),

    arguments: ($) => seq(IMM("("), repeat($._element), ")"),

    // `Point(1, 2)`, `Val(x)`, `Point{x: 1}`, `[Int]{}` heads, typed literals
    // `Regex{"\d+"}`, and grammar literals `Name: Grammar{…}`. A body that
    // does not read as Jet elements is the typed literal's own text
    // (`literal_text`), as the compiler reads a DSL body.
    constructor: ($) =>
      prec(
        PREC.call,
        seq(
          field("type", choice($.type_identifier, $.primitive_type)),
          choice(field("arguments", $.arguments), field("body", $.record_body)),
        ),
      ),

    record_body: ($) => seq(IMM("{"), optional($.literal_text), repeat($._element), "}"),

    // `States{ Draft -> Confirmed; Open: Draft | Confirmed }`: a state list
    // (core.states). The head is one token with its touching `{`, so a
    // spaced `States {` stays a type name followed by a block.
    states_member: ($) =>
      seq(
        field("head", alias(token(prec(PREC.call, "States{")), $.states_head)),
        repeat($._element),
        "}",
      ),

    member_expr: ($) =>
      prec(PREC.member, seq(".", field("field", $._member_name))),

    method_call_expr: ($) =>
      prec(
        PREC.call,
        seq(".", field("method", $._member_name), field("arguments", $.arguments)),
      ),

    _member_name: ($) =>
      choice(
        $.identifier,
        alias($.keyword, $.identifier),
        alias($.control_keyword, $.identifier),
        alias($.lower_attribute, $.identifier),
        alias($.meta_name, $.identifier),
        ...MEMBER_KEYWORDS.map((word) => alias(word, $.identifier)),
      ),

    // `.Ok(x)`, `.Executable{…}`, `.None`, `Key.Enter`.
    variant: ($) =>
      prec.right(PREC.member, seq(".", field("name", $.type_identifier))),

    // ── Groups ───────────────────────────────────────────────────────────────
    paren_expr: ($) => seq(LPAREN(), repeat($._element), ")"),

    bracket_expr: ($) => seq(LBRACKET(), repeat($._element), "]"),

    // `[String:Int]` / `[String: Int]` map types.
    map_type: ($) =>
      prec.dynamic(1, seq("[", $._type, ":", $._type, "]")),

    _type: ($) =>
      choice($.primitive_type, $.type_identifier, $.map_type, $.bracket_expr),

    // `use math.[double, triple]`.
    list_import: ($) => seq(".[", repeat($._element), "]"),

    // D-SHAPE8/D-ARROW-CONTROL1: the callable effect row `-[IO, FS]>`.
    effect_row: ($) => seq("-[", repeat($._element), "]>"),

    block: ($) => seq(LBRACE(), repeat($._element), "}"),


    // ── Markers (D-SHAPE2, D-ATTR1/2/3, D-CASING1) ──────────────────────────
    // `#Test`, `#Scrub(Input)` (arguments are the following group),
    // `#!Rule`, `#[Rule, Rule(args)]`, lowercase `@allow`, and `#package`.
    attribute: (_) =>
      token(seq("#", optional("!"), /[A-Za-z_][A-Za-z0-9_]*(\.[A-Za-z_][A-Za-z0-9_]*)*/)),

    attribute_list: ($) => seq("#[", repeat($._element), "]"),

    lower_attribute: (_) => token(seq("@", /[A-Za-z_][A-Za-z0-9_]*/)),

    meta_name: (_) => token(seq("$", /[A-Za-z_][A-Za-z0-9_]*/)),

    // ── Words ────────────────────────────────────────────────────────────────
    // Reserved and statement words outside the generated anonymous set.
    control_keyword: (_) =>
      token(prec(1, choice("skip", "task", "after"))),

    keyword: (_) =>
      token(
        prec(
          1,
          choice(
            "priv", "null", "const", "copy", "move", "mutate",
            "as", "distinct", "uninit", "rust", "via",
          ),
        ),
      ),

    _keyword_word: ($) =>
      choice(
        "if", "else", "in", "loop", "break", "return",
        "extern", "use",
        // `module.id`: a declaration word used as a value.
        prec(-1, alias("module", $.identifier)),
      ),

    self: (_) => "self",

    boolean: (_) => choice("true", "false"),

    primitive_type: (_) =>
      choice(
        "Int", "Float", "Bool", "String", "Char", "Err",
        "I8", "I16", "I32", "I64", "U8", "U16", "U32", "U64", "F32", "F64",
      ),

    type_identifier: (_) => /[\p{Lu}][\p{XID_Continue}\u2070-\u209F\u00B2\u00B3\u00B9\u2202\u2207\u221E_]*/,

    identifier: (_) => /[_\p{XID_Start}\u2202\u2207\u221E][\p{XID_Continue}\u2070-\u209F\u00B2\u00B3\u00B9\u2202\u2207\u221E_]*/,

    _operator: (_) => choice(...OPERATORS),

    // Any other single punctuation character still parses (never an ERROR).
    _unknown: (_) => token(prec(-1, /[^\s\p{L}\p{N}_"'(){}\[\]]/)),

    // ── Literals ─────────────────────────────────────────────────────────────
    // Integers, floats, radix literals and unit suffixes (`10ms`, `2.5km`).
    number_literal: (_) =>
      token(
        choice(
          /0[xX][0-9a-fA-F][0-9a-fA-F_]*/,
          /0[oO][0-7][0-7_]*/,
          /0[bB][01][01_]*/,
          /[0-9][0-9_]*(\.[0-9][0-9_]*)?([eE][+-]?[0-9]+)?([\p{L}µ°%_][\p{L}\p{N}_]*)?/,
        ),
      ),

    char_literal: (_) =>
      token(seq("'", choice(/[^'\\\n]/, /\\u\{[0-9a-fA-F]+\}/, /\\./), "'")),

    string_literal: ($) =>
      seq(
        '"',
        repeat(choice($.string_content, $.escape_sequence, $.interpolation, $._string_guard)),
        '"',
      ),

    // Triple-quoted multiline string `"""…"""` (D-SG5); interpolation stays live.
    multiline_string: ($) =>
      seq(
        '"""',
        repeat(
          choice(
            alias($._multiline_content, $.string_content),
            alias($._multiline_quotes, $.string_content),
            $.escape_sequence,
            $.interpolation,
            $._string_guard,
          ),
        ),
        '"""',
      ),

    // Raw text between backtick fences (D-RAW1): ``…`` raw strings and the
    // ```…``` inline foreign bodies (C/Rust/shell/... sources) are opaque.
    raw_string: (_) =>
      token(
        choice(
          seq("`", /[^`]*/, "`"),
          seq("``", repeat(choice(/[^`]/, /`[^`]/)), "``"),
          seq("```", repeat(choice(/[^`]/, /`[^`]/, /``[^`]/)), "```"),
          seq("````", repeat(choice(/[^`]/, /`[^`]/, /``[^`]/, /```[^`]/)), "````"),
        ),
      ),

    // Above the comment tokens: `"///"` and `"//"` are string text.
    string_content: (_) => token.immediate(prec(2, /[^"\\{]+/)),

    _multiline_content: (_) => token.immediate(prec(2, /[^"\\{]+/)),

    // Below the `"""` closer: a lone `"` or `""` inside the text.
    _multiline_quotes: (_) => token.immediate(/""?/),

    // Every backslash pair (typed literal bodies such as `Regex{"\d+"}` keep
    // theirs), `\u{…}`, and doubled braces.
    escape_sequence: (_) =>
      token.immediate(choice(/\\u\{[0-9a-fA-F]+\}/, /\\./, "{{")),

    // Inside an interpolation the enclosing string's `\"…\"` delimits a nested
    // string literal (`"{xs.contains(\"a\")}"`).
    interpolation: ($) =>
      seq(
        alias(token.immediate("{"), "{"),
        repeat(choice($._element, alias($._escaped_string, $.string_literal))),
        "}",
      ),

    _escaped_string: (_) =>
      token(seq('\\"', repeat(choice(/[^\\\n]/, /\\[^"\n]/)), '\\"')),

    line_comment: (_) => token(seq("//", /[^\n]*/)),
    doc_comment: (_) => token(prec(1, seq("///", /[^\n]*/))),
  },
});

// A delimiter that must touch the previous token (`f(`, `Type{`, `f: fn<T>`),
// shown in the tree as the ordinary delimiter.
function IMM(text) {
  return alias(token.immediate(text), text);
}

function LPAREN() {
  return choice("(", IMM("("));
}

function LBRACKET() {
  return choice("[", IMM("["));
}

function LBRACE() {
  return choice("{", IMM("{"));
}

// `Name: struct<T> { … }` — name path, keyword, head parts, optional body.
function declaration($, keyword) {
  return prec.right(
    seq(
      optional($._decl_label),
      keyword,
      repeat($._head_part),
      optional(field("body", $.block)),
    ),
  );
}
