/-! Dialects: the working draft, and how each compiler departs from it.

`Dialect.standard` is the draft read strictly. Every other dialect differs from it only
through the switches below, and every switch has an entry in `catalogue` that says what
the draft requires, what kind of departure it is, and which compilers have it. -/
namespace Cxx

/-- Which line `__LINE__` reports inside a macro invocation that spans lines.
[cpp.predefined] says "the current source line" and does not say which. -/
inductive LineRule where
  | macroName | closeParen
  deriving BEq, Repr

/-- The switches of the semantics. All off is the draft. -/
structure Dialect where
  name : String
  -- lexing
  dollarInIdentifier : Bool := false
  loneQuote : Bool := false
  -- literals
  noOctalPrefix : Bool := false
  decimalAsUnsigned : Bool := false
  decimalAsInt128 : Bool := false
  integerTruncates : Bool := false
  sizeSuffixSigned : Bool := false
  escapeOutOfRange : Bool := false
  unknownEscape : Bool := false
  escapeE : Bool := false
  floatOverflowInfinity : Bool := false
  lazyNumber : Bool := false
  availabilityVersion : Bool := false
  -- macro definitions
  redefinition : Bool := false
  noSpaceAfterMacroName : Bool := false
  keywordMacro : Bool := false
  vaArgsOutsideVariadic : Bool := false
  namedVariadic : Bool := false
  -- macro replacement
  commaElision : Bool := false
  lineRule : LineRule := .macroName
  -- conditional inclusion
  definedAfterReplacement : Bool := false
  overflowWraps : Bool := false
  multicharLiteral : Bool := false
  extraTokens : Bool := false
  queries : List String := []
  -- other directives
  includeNext : Bool := false
  identDirective : Bool := false
  assertDirective : Bool := false
  pragmaOnce : Bool := false
  onceInMainFile : Bool := false
  pragmaPushPopMacro : Bool := false
  -- declarations
  zeroLengthArray : Bool := false
  scalarBraces : Bool := false
  narrowingNonConstant : Bool := false
  enumDoubleWidth : Bool := false
  designatedElision : Bool := false
  assignListDirect : Bool := false
  -- expressions
  enumEnumConversion : Bool := false
  enumFloatConversion : Bool := false
  deriving Repr

namespace Dialect

/-- The working draft, read strictly. -/
def standard : Dialect := { name := "standard" }

def clangQueries : List String :=
  ["__has_feature", "__has_extension", "__has_builtin", "__has_attribute",
   "__has_c_attribute", "__has_declspec_attribute", "__is_identifier", "__has_warning",
   "__has_constexpr_builtin", "__is_target_arch", "__is_target_vendor", "__is_target_os",
   "__is_target_environment", "__is_target_variant_os", "__is_target_variant_environment"]

/-- Clang 21 in its default mode. -/
def clang : Dialect :=
  { name := "clang"
    dollarInIdentifier := true, loneQuote := true
    decimalAsUnsigned := true, unknownEscape := true, escapeE := true, floatOverflowInfinity := true
    lazyNumber := true, availabilityVersion := true
    redefinition := true, noSpaceAfterMacroName := true, keywordMacro := true
    vaArgsOutsideVariadic := true, namedVariadic := true
    commaElision := true, lineRule := .closeParen
    definedAfterReplacement := true, overflowWraps := true, multicharLiteral := true
    extraTokens := true, queries := clangQueries
    includeNext := true, identDirective := true
    pragmaOnce := true, pragmaPushPopMacro := true
    zeroLengthArray := true, scalarBraces := true, enumDoubleWidth := true, designatedElision := true
    assignListDirect := true }

/-- GCC 16 in its default mode. -/
def gcc : Dialect :=
  { clang with
    name := "gcc"
    lineRule := .macroName
    noOctalPrefix := true
    lazyNumber := false
    decimalAsUnsigned := false, decimalAsInt128 := true, integerTruncates := true
    sizeSuffixSigned := true, escapeOutOfRange := true
    onceInMainFile := true
    queries := ["__has_feature", "__has_extension", "__has_builtin", "__has_attribute",
                "__has_c_attribute"]
    assertDirective := true
    scalarBraces := false, narrowingNonConstant := true, enumEnumConversion := true
    enumFloatConversion := true
    enumDoubleWidth := false, assignListDirect := false }

/-- MSVC with `/Zc:preprocessor`. Nothing here has been checked against the compiler. -/
def msvc : Dialect :=
  { name := "msvc"
    dollarInIdentifier := true
    redefinition := true, extraTokens := true
    commaElision := true
    pragmaOnce := true, pragmaPushPopMacro := true }

def all : List Dialect := [standard, clang, gcc, msvc]

def byName (n : String) : Option Dialect := all.find? (·.name == n)

end Dialect

/-- How a behavior relates to the draft. -/
inductive Kind where
  /-- Gives meaning to a program the draft makes ill-formed, with or without a warning.
  Conforming only if a diagnostic is issued ([intro.compliance.general]/8). -/
  | extension
  /-- The draft makes the program ill-formed and requires no diagnostic. -/
  | noDiagnosticRequired
  /-- The draft allows several behaviors and this is one of them. -/
  | unspecified
  /-- The draft leaves the behavior to the implementation, which must document it. -/
  | implementationDefined
  /-- The draft requires a feature the implementation does not provide. An implementation
  that "has" such an entry lacks the feature. -/
  | missing
  /-- A well-formed program gets a meaning other than the draft's. -/
  | nonconforming
  deriving BEq, Repr

/-- How we know what a compiler does. -/
inductive Evidence where
  /-- Checked by `tests/deviations` against the compiler. -/
  | probed
  /-- From documentation or memory. Not checked here. -/
  | recalled
  deriving BEq, Repr

inductive Status where
  | has : Evidence → Status
  | lacks : Evidence → Status
  | unknown : Status
  deriving BEq, Repr

def Status.isHas : Status → Bool
  | .has _ => true
  | _ => false

/-- One way an implementation departs from, or completes, the draft. -/
structure Entry where
  id : String
  kind : Kind
  rules : List String
  /-- What the draft requires. -/
  standard : String
  /-- What implementations that have this do instead. -/
  behavior : String
  /-- The switch in the semantics, if the reference models it. -/
  switch : Option (Dialect → Bool)
  clang : Status
  gcc : Status
  msvc : Status

open Evidence in
def catalogue : List Entry := [
  { id := "dollar-in-identifier", kind := .extension, rules := ["[lex.name]/1"]
    standard := "`$` is not an identifier character; it is a token of its own."
    behavior := "`$` may appear in identifiers."
    switch := some (·.dollarInIdentifier)
    clang := .has probed, gcc := .has probed, msvc := .has recalled },
  { id := "lone-quote", kind := .extension, rules := ["[lex.pptoken]/1"]
    standard := "A `'` or `\"` that matches no literal makes the program ill-formed, even in a skipped group."
    behavior := "It becomes a token of its own."
    switch := some (·.loneQuote)
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "macro-redefinition", kind := .extension, rules := ["[cpp.replace.general]/2"]
    standard := "Redefining a macro with a different replacement list is ill-formed."
    behavior := "The new definition replaces the old one, with a warning."
    switch := some (·.redefinition)
    clang := .has probed, gcc := .has probed, msvc := .has recalled },
  { id := "no-space-after-macro-name", kind := .extension, rules := ["[cpp.replace.general]/4"]
    standard := "Whitespace is required between an object-like macro's name and its replacement list."
    behavior := "The replacement list may follow directly, with a warning."
    switch := some (·.noSpaceAfterMacroName)
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "keyword-macro", kind := .extension, rules := ["[cpp.replace.general]/9"]
    standard := "A macro name shall not be a keyword, a special identifier or an attribute-token."
    behavior := "Such names can be defined and undefined, without a diagnostic."
    switch := some (·.keywordMacro)
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "va-args-outside-variadic", kind := .extension, rules := ["[cpp.replace.general]/6"]
    standard := "`__VA_ARGS__` shall occur only in the replacement list of a variadic macro."
    behavior := "Elsewhere it is an ordinary identifier."
    switch := some (·.vaArgsOutsideVariadic)
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "named-variadic", kind := .extension, rules := ["[cpp.replace.general]/12"]
    standard := "The variable arguments are written `...` and named `__VA_ARGS__`."
    behavior := "`#define f(args...)` names them `args`."
    switch := some (·.namedVariadic)
    clang := .has probed, gcc := .has probed, msvc := .lacks recalled },
  { id := "comma-elision", kind := .extension, rules := ["[cpp.concat]/3"]
    standard := "`, ## __VA_ARGS__` pastes the comma with the first variable argument, which is ill-formed unless the result is one token."
    behavior := "The comma is deleted when the variable arguments are absent, and nothing is pasted otherwise."
    switch := some (·.commaElision)
    clang := .has probed, gcc := .has probed, msvc := .has recalled },
  { id := "line-in-multiline-invocation", kind := .unspecified, rules := ["[cpp.predefined]/1"]
    standard := "`__LINE__` is the line of \"the current source line\"; for an invocation spanning lines the draft does not say which."
    behavior := "Clang reports the line of the closing parenthesis; GCC the line of the macro name."
    switch := some (·.lineRule == .closeParen)
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "defined-after-replacement", kind := .noDiagnosticRequired, rules := ["[cpp.cond]/10"]
    standard := "`defined` produced by macro replacement in `#if` is ill-formed, no diagnostic required."
    behavior := "It is evaluated as the `defined` operator."
    switch := some (·.definedAfterReplacement)
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "if-overflow-wraps", kind := .extension, rules := ["[cpp.cond]/13", "[expr.const.core]/2"]
    standard := "Signed overflow in `#if` is undefined, so the expression is not constant and the program is ill-formed."
    behavior := "The result wraps modulo 2^64, with a warning."
    switch := some (·.overflowWraps)
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "multichar-literal", kind := .implementationDefined, rules := ["[lex.ccon]/1"]
    standard := "A multicharacter literal is conditionally-supported with an implementation-defined value."
    behavior := "Supported; the value packs the characters as base-256 digits, first character most significant."
    switch := some (·.multicharLiteral)
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "extra-tokens-after-directive", kind := .extension, rules := ["[cpp.pre]/1"]
    standard := "`#else`, `#endif`, `#ifdef X`, `#ifndef X` and `#undef X` take nothing else on the line."
    behavior := "Further tokens are ignored, with a warning."
    switch := some (·.extraTokens)
    clang := .has probed, gcc := .has probed, msvc := .has recalled },
  { id := "include-next", kind := .extension, rules := ["[cpp.pre]/1"]
    standard := "`#include_next` is not a directive, and `__has_include_next` is not an operator."
    behavior := "Both search onward from the directory where the current file was found."
    switch := some (·.includeNext)
    clang := .has probed, gcc := .has probed, msvc := .lacks recalled },
  { id := "ident-directive", kind := .extension, rules := ["[cpp.pre]/1"]
    standard := "`#ident` is not a directive."
    behavior := "It is accepted and passed through."
    switch := some (·.identDirective)
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "assert-directive", kind := .extension, rules := ["[cpp.pre]/1"]
    standard := "`#assert` is not a directive."
    behavior := "It is accepted."
    switch := some (·.assertDirective)
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "pragma-once", kind := .implementationDefined, rules := ["[cpp.pragma]/1"]
    standard := "The effect of a pragma is implementation-defined; an unrecognized one is ignored."
    behavior := "`#pragma once` makes later inclusions of the same file empty."
    switch := some (·.pragmaOnce)
    clang := .has probed, gcc := .has probed, msvc := .has recalled },
  { id := "pragma-once-main-file", kind := .implementationDefined, rules := ["[cpp.pragma]/1"]
    standard := "The effect of a pragma is implementation-defined."
    behavior := "`#pragma once` in the main file also stops the main file from including itself. Without this, it is included one more time."
    switch := some (·.onceInMainFile)
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "pragma-push-pop-macro", kind := .implementationDefined, rules := ["[cpp.pragma]/1"]
    standard := "The effect of a pragma is implementation-defined; an unrecognized one is ignored."
    behavior := "`push_macro(\"X\")` saves the definition of `X` and `pop_macro(\"X\")` restores it."
    switch := some (·.pragmaPushPopMacro)
    clang := .has probed, gcc := .has probed, msvc := .has recalled },
  { id := "feature-queries", kind := .extension, rules := ["[cpp.cond]/1"]
    standard := "Only `defined`, `__has_include`, `__has_embed` and `__has_cpp_attribute` are operators in `#if`."
    behavior := "Further queries such as `__has_builtin(x)` exist; which ones differs per compiler."
    switch := some (fun d => !d.queries.isEmpty)
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "octal-prefix", kind := .missing, rules := ["[lex.icon]"]
    standard := "`0o17` and `0O17` are octal literals."
    behavior := "The prefix is not recognized; `0o17` is `0` with the ud-suffix `o17`."
    switch := some (·.noOctalPrefix)
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "decimal-literal-as-unsigned", kind := .extension, rules := ["[lex.icon]/3", "[lex.icon]/4"]
    standard := "A decimal literal without `u` that fits no signed type in its list is ill-formed, unless a signed extended integer type can hold it."
    behavior := "It gets type `unsigned long long`, with a warning."
    switch := some (·.decimalAsUnsigned)
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "decimal-literal-as-int128", kind := .implementationDefined, rules := ["[lex.icon]/4"]
    standard := "A literal that fits none of its types may have an extended integer type, signed if all listed types are signed."
    behavior := "It gets type `__int128`."
    switch := some (·.decimalAsInt128)
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "integer-literal-truncated", kind := .extension, rules := ["[lex.icon]/4"]
    standard := "An integer literal that fits no type is ill-formed."
    behavior := "A value of 2^64 or more is reduced modulo 2^64, with a warning."
    switch := some (·.integerTruncates)
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "size-suffix-signed", kind := .nonconforming, rules := ["[lex.icon]/3"]
    standard := "A non-decimal literal with suffix `z` that does not fit the signed type corresponding to `std::size_t` has type `std::size_t`."
    behavior := "It keeps the signed type and the value wraps."
    switch := some (·.sizeSuffixSigned)
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "escape-out-of-range", kind := .extension, rules := ["[lex.ccon]/3", "[lex.string]/10"]
    standard := "A numeric escape sequence whose value does not fit the code unit type is ill-formed."
    behavior := "The value is reduced modulo 2^N for an N-bit code unit, with a warning."
    switch := some (·.escapeOutOfRange)
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "unknown-escape", kind := .implementationDefined, rules := ["[lex.ccon]/3"]
    standard := "A conditional-escape-sequence such as `\\q` is conditionally-supported with an implementation-defined value."
    behavior := "Supported; the value is the character after the backslash."
    switch := some (·.unknownEscape)
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "escape-e", kind := .implementationDefined, rules := ["[lex.ccon]/3"]
    standard := "`\\e` is a conditional-escape-sequence."
    behavior := "It is the escape character, U+001B."
    switch := some (·.escapeE)
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "float-overflow-infinity", kind := .extension, rules := ["[lex.fcon]/4"]
    standard := "A floating-point literal whose scaled value is out of range for its type is ill-formed."
    behavior := "It has the value infinity, with a warning."
    switch := some (·.floatOverflowInfinity)
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "lazy-number-validation", kind := .extension, rules := ["[lex.pptoken]/3"]
    standard := "Every preprocessing token converted to a token must have the form of a valid token; `10.13.4` does not."
    behavior := "A malformed number is an error only where the parser uses it as a literal, so it may appear in the arguments of an attribute that is skipped."
    switch := some (·.lazyNumber)
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "availability-version", kind := .extension, rules := ["[lex.pptoken]/3"]
    standard := "A version such as `10.13.4` is not a valid token."
    behavior := "It is accepted inside the arguments of the `availability` attribute."
    switch := some (·.availabilityVersion)
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "ucn-out-of-range", kind := .extension, rules := ["[lex.universal.char]/2"]
    standard := "A universal-character-name above U+10FFFF is ill-formed."
    behavior := "GCC accepts `'\\U00110000'` with a warning and gives it type `int`."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "counter", kind := .extension, rules := ["[cpp.predefined]"]
    standard := "`__COUNTER__` is not a predefined macro."
    behavior := "It expands to 0, 1, 2 and so on, once per use."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .has recalled },
  { id := "non-utf8-source", kind := .implementationDefined, rules := ["[lex.phases]/1"]
    standard := "A UTF-8 source file shall be well-formed; other kinds of file are implementation-defined."
    behavior := "Bytes that are not well-formed UTF-8 are accepted."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "msvc-traditional-va-args", kind := .extension, rules := ["[cpp.subst]/1"]
    standard := "Variable arguments forwarded to another macro are separate arguments again."
    behavior := "Without `/Zc:preprocessor`, MSVC passes `__VA_ARGS__` on as a single argument."
    switch := none
    clang := .lacks recalled, gcc := .lacks recalled, msvc := .has recalled },
  { id := "msvc-charize", kind := .extension, rules := ["[cpp.stringize]"]
    standard := "`#@` is not an operator."
    behavior := "`#@x` makes a character literal from a macro argument."
    switch := none
    clang := .lacks recalled, gcc := .lacks recalled, msvc := .has recalled },
  { id := "zero-length-array", kind := .extension, rules := ["[dcl.array]/1", "[dcl.init.aggr]/11"]
    standard := "An array bound shall be greater than zero, and an array without a bound shall not be initialized with `{}`; so shall a later bound of an array new-expression ([expr.new]/6: `new float[n][0]` ill-formed, probe 3) and the bound of the parenthesized nofun-type-id's array type (probe 4; S64), and the bound of a parameter's array declarator before [dcl.fct]/5 adjusts it to a pointer ([dcl.fct]/5's example `void j(int[0]);`, probe 5; S93)."
    behavior := "Both declare an array of no elements, with a diagnostic only when pedantic."
    switch := some (·.zeroLengthArray)
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "scalar-braces", kind := .extension, rules := ["[dcl.init.list]/3"]
    standard := "A scalar is list-initialized from at most one element, which is not itself a braced list."
    behavior := "Extra braces around the initializer of a scalar are ignored, with a warning."
    switch := some (·.scalarBraces)
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "narrowing-non-constant", kind := .extension, rules := ["[dcl.init.list]/3", "[dcl.init.list]/7"]
    standard := "A narrowing conversion in a list-initialization is ill-formed."
    behavior := "It is an error only when the source is a constant that does not fit; otherwise the conversion is done, with a warning."
    switch := some (·.narrowingNonConstant)
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "enum-enum-conversion", kind := .extension, rules := ["[expr.arith.conv]/1"]
    standard := "An operator that applies the usual arithmetic conversions is ill-formed when its operands have two different enumeration types."
    behavior := "Both operands of unscoped enumeration type are promoted as before C++26, with a warning."
    switch := some (·.enumEnumConversion)
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "enum-float-conversion", kind := .extension, rules := ["[expr.arith.conv]/1"]
    standard := "An operator that applies the usual arithmetic conversions is ill-formed when one operand has enumeration type and the other floating-point type."
    behavior := "The operand of unscoped enumeration type is converted to the floating-point type as before C++26, with a warning."
    switch := some (·.enumFloatConversion)
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "float-overflow-constant", kind := .extension, rules := ["[expr.const.core]/2"]
    standard := "An arithmetic expression whose operands are finite and whose result is not is not a core constant expression, so it cannot appear where a constant expression is required."
    behavior := "Clang evaluates it to an infinity and accepts it, for example in a case label, an enumerator's value, the initializer of a const variable used as one, or the condition of a static_assert-declaration (probe 4), also where the operation is in the body of a constexpr function the constant expression calls (probe 5, S52)."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "designated-brace-elision", kind := .extension, rules := ["[dcl.init.aggr]/5"]
    standard := "A member named by a designator is initialized by its brace-or-equal-initializer: `= e` copy-initializes it from `e`, which an aggregate member of class or array type cannot be initialized from unless `e` has its class type."
    behavior := "Braces are elided as in C: the expression initializes the member's first element and the others are value-initialized."
    switch := some (·.designatedElision)
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "designator-mixture", kind := .extension, rules := ["[dcl.init.aggr]/4"]
    standard := "Initializer-clauses without a designator before the designated ones appertain to base classes; after them none is allowed."
    behavior := "Clang accepts a mixture with a warning and gives it the meaning of C, where an undesignated clause initializes the member after the previous one."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "designator-base-member", kind := .missing, rules := ["[dcl.init.aggr]/4", "[dcl.init.aggr]/5"]
    standard := "A designator names a non-static data member of the class or of an aggregate base class; the base class subobject is initialized from the designators of its members. Also a base class's member that a member using-declarator of the class names, the lookup set's one subobject being the class itself ([class.member.lookup]/3)."
    behavior := "A designator names only a direct non-static data member; one of a base class is rejected."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "mem-initializer-parameter-scope", kind := .missing, rules := ["[class.base.init]/2"]
    standard := "Lookup for an unqualified name in a mem-initializer-id ignores the constructor's function parameter scope, so `D(int B) : B(B)` initializes the base class `B`."
    behavior := "The parameter is found, and the mem-initializer is rejected as naming neither a member nor a base class."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "default-argument-own-parameter", kind := .missing, rules := ["[basic.scope.pdecl]/1", "[dcl.fct.default]/9"]
    standard := "A parameter's locus is immediately after its declarator, so it is in scope in its own default argument: `int f(int T = sizeof(T))` takes the size of the parameter even when a type `T` is declared outside, and `int f(int x = x)` names the parameter in a potentially-evaluated expression, which is ill-formed."
    behavior := "The parameter is not in scope in its own default argument: the name finds the declaration outside, so the first gives the size of that type and the second is accepted."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "elaborated-inaccessible-injected", kind := .extension, rules := ["[basic.lookup.elab]/1", "[class.access.general]/4"]
    standard := "In `struct C : B { struct A* p; };` with `B` derived privately from `A`, the type-only lookup of `A` finds the injected-class-name of `A`, inaccessible in `C`, so the program is ill-formed."
    behavior := "GCC accepts the elaborated-type-specifier, as if the lookup found the class `A` of the namespace; it rejects `A* p` alone."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "designator-base-clause", kind := .missing, rules := ["[dcl.init.aggr]/4"]
    standard := "Initializer-clauses without a designator before the designated ones initialize the base class subobjects."
    behavior := "GCC rejects any mixture of clauses with and without designators; Clang accepts it as its C99 extension, with the same meaning here."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "designator-order", kind := .extension, rules := ["[dcl.init.list]/3.1"]
    standard := "The members named by designators are in declaration order."
    behavior := "Clang accepts another order, with a warning."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "designator-repeated", kind := .extension, rules := ["[dcl.init.general]/20"]
    standard := "The same identifier does not appear in two designators of one list."
    behavior := "Clang accepts it, the later initializer overriding the earlier, with a warning."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "designator-nested", kind := .extension, rules := ["[dcl.init.general]/1"]
    standard := "A designator is `.` followed by one identifier."
    behavior := "Clang accepts C's nested designators such as `.b.z`, with a warning."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "designator-array", kind := .extension, rules := ["[dcl.init.general]/1"]
    standard := "There are no array designators."
    behavior := "Clang accepts C's `[i] =` designators, with a warning."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "flexible-array-member", kind := .extension, rules := ["[class.mem.general]/20"]
    standard := "A non-static data member does not have an incomplete type, such as an array of unknown bound."
    behavior := "A last member of array type without a bound is a flexible array member as in C, of size zero, with a diagnostic only when pedantic."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .has recalled },
  { id := "member-declares-nothing", kind := .extension, rules := ["[class.mem.general]/17"]
    standard := "A member declaration omits the member-declarator-list only after a class-specifier or an enum-specifier, or in a friend declaration."
    behavior := "Clang ignores a declaration such as `int;`, with a warning."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "unnamed-bit-field-cv", kind := .extension, rules := ["[class.bit]/2"]
    standard := "An unnamed bit-field is not declared with a cv-qualified type."
    behavior := "GCC accepts `const int : 3;` without a diagnostic in its default mode."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "sizeof-bit-field-assignment", kind := .extension, rules := ["[expr.sizeof]/1", "[expr.assign]/1"]
    standard := "An assignment whose left operand is a bit-field is a bit-field, so `sizeof` cannot be applied to it."
    behavior := "GCC accepts `sizeof(s.b = 1)` and `sizeof(s.b += 1)` for a bit-field `s.b`; for `unsigned b : 8` it gives 1."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "conditional-bit-field-promotion", kind := .nonconforming, rules := ["[expr.cond]/5", "[conv.prom]/1", "[conv.prom]/5"]
    standard := "A conditional expression whose second and third operands are lvalue bit-fields of the same type is a bit-field, so the value read from it is a converted bit-field: one of type `unsigned int` and width 8 promotes to `int`."
    behavior := "The value promotes as one of the bit-field's declared type, so `(b ? s.u : s.u) - 5` is unsigned; the result is treated as a bit-field otherwise (no address, no `sizeof`, no binding of a reference to non-const)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "postfix-bit-field-promotion", kind := .nonconforming, rules := ["[expr.post.incr]/1", "[conv.prom]/5"]
    standard := "The result of a postfix increment or decrement is a prvalue of the operand's type; read as not being a converted bit-field (an interpretation, MODEL.md section 14), it promotes as a value of that type."
    behavior := "GCC promotes the result of `s.u++` for a bit-field `unsigned u : 8` to `int`, as for a value read from the bit-field."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "anonymous-struct-member", kind := .extension, rules := ["[class.mem.general]/4"]
    standard := "A member-declaration declares at least one member name or an unnamed bit-field; an unnamed class without declarators other than an anonymous union declares none."
    behavior := "An anonymous structure: its members are accessed as members of the enclosing class (a C11 feature), with a warning only under -pedantic."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "enum-declares-nothing", kind := .extension, rules := ["[dcl.pre]/6"]
    standard := "A simple-declaration without declarators introduces a name; `enum { };` introduces none (the example in [dcl.pre]/6 marks it an error)."
    behavior := "The declaration is accepted, with a warning only under -pedantic."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "typedef-without-declarator", kind := .extension, rules := ["[dcl.typedef]/1"]
    standard := "A declaration with the `typedef` specifier and no declarator is ill-formed."
    behavior := "Clang ignores a declaration such as `typedef int;`, with a warning, also when its decl-specifier-seq defines an unnamed class: `typedef struct { int a; };` (probe 2; at block scope, probe 3), which GCC rejects."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "typedef-type-definition-without-declarator", kind := .extension, rules := ["[dcl.typedef]/1"]
    standard := "A declaration with the `typedef` specifier and no declarator is ill-formed, also when its decl-specifier-seq defines a class or an enumeration: `typedef struct S { int a; };`, `typedef enum E { a };`, `typedef enum { a };` and, as a member, `typedef struct In { int a; };`."
    behavior := "Clang and GCC ignore the `typedef`, with a warning, and define the class or enumeration (GCC rejects it only before an unnamed class, `typedef-without-declarator`)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "duplicate-typedef-specifier", kind := .extension, rules := ["[dcl.spec.general]/2"]
    standard := "At most one `typedef` shall appear in a decl-specifier-seq: `typedef struct { int a; } typedef T;` is ill-formed."
    behavior := "Clang accepts it with a warning (-Wduplicate-decl-specifier); GCC rejects it."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "typedef-linkage-non-c-class", kind := .extension, rules := ["[dcl.typedef]/5", "[class.mem.general]/3", "[class.mem.general]/5"]
    standard := "An unnamed class with a typedef name for linkage purposes, and every member class of it, recursively, declares no members other than non-static data members, member enumerations and member classes and has no base class or default member initializer: a member function (the paragraph's example, probes 1 and 2), `operator=` (probe 3, deleted in probe 4), a member type alias by a typedef declaration or an alias-declaration (probes 5, 6), a base class (probe 7), a default member initializer (probe 8), and a member class with a member function or a default member initializer (probes 9, 10, an anonymous union's member in probe 11), also one defined outside the class (probe 12), make the program ill-formed, at namespace, class (probe 13) and block scope (probe 14)."
    behavior := "Clang and GCC accept them with a warning (-Wnon-c-typedef-for-linkage), and the member class defined outside the class without one."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "return-reference-member-temporary", kind := .extension, rules := ["[stmt.return]/6"]
    standard := "A return statement that binds a constituent reference of the returned object to a temporary is ill-formed."
    behavior := "GCC accepts it and the member dangles; it warns only for a returned reference."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "assignment-list-direct", kind := .extension, rules := ["[expr.assign]/8"]
    standard := "`x = {v}` for a scalar `x` of type `T` is `x = t` with `T t = {v}`: copy-list-initialization, so an enumeration with a fixed underlying type cannot take an integer this way."
    behavior := "Clang gives it the earlier meaning `x = T{v}`, a direct-list-initialization."
    switch := some (·.assignListDirect)
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "enumerator-increment-type", kind := .unspecified, rules := ["[dcl.enum]/5"]
    standard := "An enumerator without an initializer whose value does not fit the previous enumerator's type has an unspecified integral type that can hold it. The reference takes the first of int, unsigned int, long, unsigned long, long long, unsigned long long, as GCC does."
    behavior := "Clang takes the type of twice the width and the same signedness."
    switch := some (·.enumDoubleWidth)
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "enumerator-increment-wraps", kind := .nonconforming, rules := ["[dcl.enum]/2", "[dcl.enum]/5"]
    standard := "After an enumerator with the largest value of `long`, the next has that value plus one, which `unsigned long` can hold."
    behavior := "Clang finds no wider signed type, keeps `long` and wraps the value to the most negative one, with a warning."
    switch := some (·.enumDoubleWidth)
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "enumerator-increment-overflow", kind := .extension, rules := ["[dcl.enum]/5"]
    standard := "If no integral type can hold the incremented value, the program is ill-formed."
    behavior := "Clang keeps the type and wraps to zero, with a warning. GCC gives the enumerator the type `__int128` and the enumeration a 16-byte underlying type."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "local-class-dmi-odr-use", kind := .extension, rules := ["[basic.def.odr]/10"]
    standard := "A default member initializer of a local class that odr-uses an automatic variable of the enclosing function is ill-formed: the class scope intervenes, so the variable is not odr-usable there."
    behavior := "Clang diagnoses it only where the default member initializer is used to initialize an object, and accepts the class otherwise."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "dmi-reference-temporary", kind := .extension, rules := ["[class.base.init]/13"]
    standard := "A temporary expression bound to a reference member from a default member initializer is ill-formed where the initializer is used, as by default-initialization; a static_cast's result designating the temporary it binds is one ([class.temporary]/6, probe 2)."
    behavior := "GCC accepts it, without a diagnostic in its default mode; the member dangles once the constructor returns."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "meminit-reference-temporary", kind := .extension, rules := ["[class.base.init]/8"]
    standard := "A temporary expression bound to a reference member in a mem-initializer is ill-formed; a static_cast's result designating the temporary it binds is one ([class.temporary]/6, probe 2); [I] so is a reference member of the aggregate a braced mem-initializer initializes (probe 3, MODEL.md 14, S44)."
    behavior := "GCC accepts it, with a warning only; the member dangles once the constructor returns."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "overload-worst-conversion", kind := .extension, rules := ["[over.match.best.general]/2", "[over.match.best.general]/3"]
    standard := "A viable function is better than another only if none of its conversion sequences is worse; in the example of /3, `Fcn(&i, s)` with `Fcn(const int*, short)` and `Fcn(int*, int)` is ambiguous."
    behavior := "GCC picks the function whose worst conversion sequence is better, with a warning that ISO C++ says the call is ambiguous."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "overload-bit-field-promotion", kind := .missing, rules := ["[conv.prom]/5", "[over.ics.rank]/4"]
    standard := "The value read from a bit-field `long x : 3` is a converted bit-field, which promotes to `int`; the promotion beats the conversion to `long long`, so `f(s.x)` calls `f(int)`. Candidate Core issue: the note in [over.best.ics.general]/2 says that whether the argument is a bit-field is ignored."
    behavior := "GCC ranks the conversion to `int` as a conversion from the bit-field's declared type, and calls the call ambiguous."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "overload-list-explicit-constructor", kind := .extension, rules := ["[over.ics.list]/7", "[over.match.list]/1"]
    standard := "In forming the implicit conversion sequence of a braced-init-list to a class, an explicit constructor is a candidate; only if that initialization is part of the final result does choosing it make the program ill-formed (note of /1). So `f({1})` with `f(X)` and `f(Y)`, `X` having `explicit X(int)` and `Y` having `Y(int)`, is ambiguous."
    behavior := "Clang does not consider the explicit constructor, and calls `f(Y)`."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "member-ref-qualifier-correspond", kind := .extension, rules := ["[basic.scope.scope]/3", "[basic.scope.scope]/4", "[class.mem.general]/8"]
    standard := "Two member functions with the same parameter-type-list, exactly one of them without a ref-qualifier and both with the same cv-qualification, have corresponding object parameters, so `int f();` and `int f() &&;` correspond and declare the member twice: the class is ill-formed."
    behavior := "GCC accepts the class and treats the two as overloads, reporting only a call for an rvalue as ambiguous."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "aggregate-element-destructor-access", kind := .extension, rules := ["[dcl.init.aggr]/10", "[class.dtor]/14", "[class.protected]/1"]
    standard := "Aggregate initialization potentially invokes the destructor of each element from the context where it occurs, so `D d{};` in `main`, for an aggregate `D` whose base class `B` has a protected destructor, is ill-formed; `D d;` is not, since only D's destructor, a member of D, destroys the base class subobject."
    behavior := "GCC accepts the aggregate initialization."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "unevaluated-prvalue-destructor", kind := .missing, rules := ["[class.temporary]/1", "[class.dtor]/14", "[expr.sizeof]/1"]
    standard := "[I] A class prvalue in an unevaluated operand that is not materialized creates no object, so its destructor is not potentially invoked: `sizeof(X{})` is well-formed though `~X()` is deleted. A temporary that is materialized there, as in `sizeof(X{}.v)` or the operand of `typeid(X{})` ([expr.typeid]/5), keeps the semantic restrictions ([class.temporary]/1). `sizeof(X())` is the same case, the operand `X()` an expression ([dcl.ambig.res]/2, [dcl.name]/1), probed by `sizeof-function-type` (probe 2), on which Clang and GCC deviate for another reason (S34 took `X()` there for a type-id, a bug fixed by S47).)"
    behavior := "Clang and GCC reject `sizeof(X{})` as a use of the deleted destructor."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "member-access-in-class-definition", kind := .missing, rules := ["[expr.ref]/5", "[class.member.lookup]/3"]
    standard := "The class of the object expression of `E.m` or `E->m` shall be complete unless the class member access appears in the definition of that class, a nested class's definition included; there the search from the point finds the members declared before it, so `struct S { int a; static S s; static const int n = sizeof(s.a); };` is well-formed, and so are member function calls `s.f()` and `p->f()` there of member functions declared before them."
    behavior := "Clang rejects any member access into a class not complete at the point (\"member access into incomplete type\"), also in the definition of that class, member function calls included."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "memptr-union-equal-constant", kind := .nonconforming, rules := ["[expr.eq]/5", "[expr.const.core]/2"]
    standard := "Two pointers to (possibly different) members of the same union compare equal, members of an anonymous union member of a class included (`&U::a == &U::b` is `true`), however the comparison is evaluated."
    behavior := "Clang's constant evaluation gives `false` for `&U::a == &U::b` (a `static_assert` of it fails, and a condition, a conditional expression or a constant initializer it folds is `false`), though the code it generates for the comparison gives `true`."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "duplicate-virtual", kind := .extension, rules := ["[dcl.fct.spec]/1"]
    standard := "At most one `virtual` keyword appears in a decl-specifier-seq, so `virtual virtual int f();` is ill-formed."
    behavior := "Clang accepts it with a warning (duplicate 'virtual' declaration specifier)."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "override-ref-qualifier", kind := .extension, rules := ["[basic.scope.scope]/3", "[class.virtual]/2", "[class.virtual]/7"]
    standard := "`void f();` in a class derived from one with `virtual void f() &;` has corresponding object parameters with it (exactly one has no ref-qualifier), so it overrides it, and an overrider has the overridden function's ref-qualifier: the program is ill-formed."
    behavior := "GCC accepts the class, as if the two did not correspond (see member-ref-qualifier-correspond): D::f hides B::f and does not override it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "covariant-incomplete-at-locus", kind := .extension, rules := ["[class.virtual]/9"]
    standard := "A class in a covariant return type that differs from the overridden function's is complete at the locus of the overriding declaration or is the class itself, so `Y* f() override;` in C, for a class Y nested in C and defined after it, is ill-formed."
    behavior := "GCC accepts the override, the class being complete at the end of C."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "lookup-typedef-same-type", kind := .missing, rules := ["[class.member.lookup]/2", "[class.member.lookup]/5"]
    standard := "In the declaration set of a lookup set, type declarations are replaced by the types they designate, so `U` found as `typedef long U` in two base classes is one declaration set and unambiguous."
    behavior := "GCC calls the reference to U ambiguous, comparing the two typedef declarations instead of the types."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "lookup-virtual-discarded-invalid", kind := .missing, rules := ["[class.member.lookup]/5", "[class.member.lookup]/6"]
    standard := "Merging a lookup set whose subobjects are all base class subobjects of the intermediate set's leaves it unchanged, an invalid declaration set included: in the example of [class.member.lookup]/6, S(x,D) is invalid but its subobjects, in the virtual base class C, are base class subobjects of E, so S(x,F) is S(x,E) and `f.x` finds E::x."
    behavior := "GCC calls the reference to x ambiguous, keeping the invalid set of the virtual base class."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "abstract-virtual-base-mem-initializer", kind := .extension, rules := ["[class.base.init]/7", "[class.base.init]/9", "[special]/7"]
    standard := "A mem-initializer naming a virtual base class in a constructor of an abstract class is ignored during execution, the class never being a most derived class, but it is still a direct-initialization of the virtual base class that must be well-formed: `A() : V(nullptr)` with only `V(int)` is ill-formed."
    behavior := "GCC accepts the constructor without checking the mem-initializer of the virtual base class of the abstract class."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-virtual-base", kind := .missing, rules := ["[class.default.ctor]/4", "[expr.const.init]", "[basic.start.static]/2", "[basic.types.general]/9", "[dcl.constexpr]/6"]
    standard := "The implicitly-defined default constructor is constexpr, of a class with a virtual base class too, so a variable with static storage duration of such a class initialized by it is constant-initialized, before any dynamic initialization (probe 1); and such a class is a literal type, so `constexpr D d{};` is well-formed (probe 2, since S40); dynamic_cast from a pointer to the virtual base class subobject of such a constexpr object, in constant expressions (probe 3, S50), and [expr.dynamic.cast]/10's example as constant expressions (probe 4, S50); a member of the virtual base class of such a constexpr object read through a base class (probe 5, S56), and constexpr constructors of such classes in constant evaluations and a constant-initialized namespace-scope object of one (probe 6, S56)."
    behavior := "Clang initializes the variable dynamically, in the order of the definitions, so an earlier dynamic initializer sees it zero-initialized, and rejects the constexpr variable, calling the type not literal, and constexpr constructors and member functions of such a class (probe 6)."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "memptr-conversion-undefined-constant", kind := .extension, rules := ["[conv.mem]/2", "[expr.const.core]/2"]
    standard := "A conversion of a pointer to member to a derived class D that neither contains the original member nor is a base class of its class has undefined behavior, so it is not a core constant expression: `static_cast<int M::*>(px) != 0` in an enumerator's value, with `px` referring to a member of a class unrelated to M, is ill-formed."
    behavior := "GCC's constant evaluation computes the conversion as the Itanium offset arithmetic and accepts the expression."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "memptr-unspecified-equal-constant", kind := .extension, rules := ["[expr.eq]/5", "[expr.const.core]/2"]
    standard := "The comparison of pointers to members of two classes neither of which is a base class of the other has an unspecified result, so it is not a core constant expression: the first example of [expr.eq]/5 in an enumerator's value is ill-formed."
    behavior := "Clang's and GCC's constant evaluations fold the comparison, Clang to `false` and GCC to `true` (the Itanium offsets being equal)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "memptr-cast-other-subobject-constant", kind := .extension, rules := ["[expr.static.cast]/11", "[conv.mem]/2", "[expr.const.core]/2"]
    standard := "Read per subobject (MODEL.md 14 [I], a candidate Core issue): a pointer to member of D referring to A::a in D's base class subobject B, cast to `int C::*` for the other base class C of `D : B, C` (both derived from A), points to no member of C's subobjects, so the cast has undefined behavior and is not a core constant expression; in an enumerator's value it is ill-formed."
    behavior := "GCC's constant evaluation computes the cast as the Itanium offset arithmetic and accepts it, the result selecting the B side's member when applied to the C subobject of a D (Clang's constant evaluation calls the cast not constant, as the reading does)."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "memptr-cast-away-const", kind := .extension, rules := ["[expr.static.cast]/11"]
    standard := "`static_cast` converts a pointer to member of D of type `cv1 T` to one of its base class B of type `cv2 T` only if cv2 is at least cv1, so `static_cast<int B::*>(p)` for `p` of type `const int D::*` is ill-formed."
    behavior := "Clang accepts the cast without a diagnostic, removing the const."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "base-conversion-incomplete-class", kind := .extension, rules := ["[conv.ptr]/3", "[class.mem.general]/11"]
    standard := "A pointer to a class D converts to a pointer to its base class B only where D is a complete class type; in the initializer of a static data member of D, not a complete-class context, D is incomplete, so `static inline B* p = &d;` there, for `static D d;`, is ill-formed."
    behavior := "Clang accepts the conversion (GCC rejects it, D being incomplete)."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "memptr-conversion-incomplete-class", kind := .extension, rules := ["[conv.mem]/2", "[expr.type]/3", "[class.mem.general]/8"]
    standard := "A pointer to member converts to one of a complete class derived from its class only; in the initializer of a static data member of D, not a complete-class context, D is incomplete, so `&B::x == &D::y` there, whose composite pointer type is `int D::*`, is ill-formed."
    behavior := "Clang accepts the comparison and evaluates it as a constant expression."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "base-init-call-constant", kind := .extension, rules := ["[class.base.init]/18", "[expr.const.core]/2"]
    standard := "A member function called for an object under construction in its ctor-initializer before all the mem-initializers for its base classes have completed has undefined behavior, so it is not a core constant expression: a constexpr variable of class B whose constructor is `constexpr B() : A(f()) {}`, f a constexpr member function of B, is ill-formed, and so is one of [class.base.init]/18's D with `C(f())`."
    behavior := "Clang's and GCC's constant evaluations accept both (Clang diagnoses the call when the function called is a member of the base class A not yet initialized, GCC does not)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "cdtor-before-construction-constant", kind := .extension, rules := ["[class.cdtor]/1", "[class.cdtor]/3", "[expr.const.core]/2"]
    standard := "Converting a pointer to an object to a pointer to its base class, or forming a pointer to its direct non-static member, before its construction has started, or converting through a base class subobject whose construction has not started, has undefined behavior, so it is not a core constant expression: in a constexpr variable's initialization, a mem-initializer converting a pointer to a later member to its base class, forming a pointer to that member's member, or converting `this` to a base class through a later base class, is ill-formed."
    behavior := "Clang's and GCC's constant evaluations accept them (both diagnose a call of a member function of the member whose construction has not started)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "cdtor-after-destruction-constant", kind := .extension, rules := ["[class.cdtor]/3", "[expr.const.core]/2"]
    standard := "Converting a pointer to an object to a pointer to its base class through a base class subobject whose destruction has completed has undefined behavior, so it is not a core constant expression: in a constant evaluation, a destructor of D's base class B converting D* to A* through D's base class C, derived from A and destroyed before B, is ill-formed."
    behavior := "Clang's and GCC's constant evaluations accept the conversion."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "cdtor-virtual-sibling-constant", kind := .extension, rules := ["[class.cdtor]/4", "[expr.const.core]/2"]
    standard := "During the destruction (probe 1) or the construction (probe 2, S56) of D's base class subobject B, a virtual call through an explicit class member access whose object expression refers to B's sibling A, a base class subobject of the complete object that is neither B nor a base of B, has undefined behavior, so it is not a core constant expression."
    behavior := "Clang's and GCC's constant evaluations accept the call, Clang running A's own function and GCC D's final overrider in the destructor, both D's in the constructor."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "cdtor-own-initializer-constant", kind := .extension, rules := ["[basic.scope.pdecl]/1", "[class.cdtor]/1", "[class.cdtor]/3", "[expr.const.core]/2"]
    standard := "A variable is declared before its initializer, so the initializer can name it; for an object with a non-trivial constructor, forming a pointer to one of its non-static members there, before its constructor begins, has undefined behavior, so it is not a core constant expression: `constexpr S s(&s.a);`, and a local `S s(&s.a);` in a function called by a constant expression, are ill-formed."
    behavior := "Clang's and GCC's constant evaluations accept both (both diagnose calling a member function of the object, reading its member, or applying a pointer to member to it there)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "dynamic-cast-cdtor-constant", kind := .extension, rules := ["[class.cdtor]/6", "[expr.const.core]/2"]
    standard := "During the construction or destruction of D's base class subobject B, a dynamic_cast whose operand points to B's sibling A, of static type A*, neither B nor a base of B, has undefined behavior, so it is not a core constant expression."
    behavior := "Clang's and GCC's constant evaluations accept the cast, in the constructor and in the destructor."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "dynamic-cast-cdtor-derived-constant", kind := .extension, rules := ["[class.cdtor]/6", "[expr.const.core]/2"]
    standard := "During the construction of D's base class subobject B, a dynamic_cast whose operand, of static type D*, points to the D under construction has undefined behavior (D is neither B nor a base of B), so it is not a core constant expression."
    behavior := "GCC's constant evaluation accepts the cast; Clang's diagnoses it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "dynamic-cast-base-init-constant", kind := .extension, rules := ["[class.base.init]/18", "[expr.const.core]/2"]
    standard := "A dynamic_cast whose operand refers to the object under construction, during its ctor-initializer before all the mem-initializers for its base classes have completed, has undefined behavior, so it is not a core constant expression."
    behavior := "Clang's and GCC's constant evaluations accept the cast, giving the object whose base class subobject the operand points to."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "typeid-cdtor-sibling-constant", kind := .extension, rules := ["[class.cdtor]/5", "[expr.const.core]/2"]
    standard := "During the construction of D's base class subobject B, typeid of a glvalue that refers to B's sibling A, a base class subobject of the complete object that is neither B nor a base of B, has undefined behavior, so it is not a core constant expression (S56)."
    behavior := "Clang's and GCC's constant evaluations accept it, giving the type_info of the dynamic type they record."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "typeid-constexpr-unknown-reference-parameter", kind := .extension, rules := ["[expr.const.core]/2", "[expr.const.core]/9", "[expr.typeid]/4"]
    standard := "typeid of a reference parameter bound to an object not usable in constant expressions that the constant expression names (`static_assert(f(d))`, `typeid(a)` in f): /9 makes the dynamic type of `d` constexpr-unknown, so the typeid is not a core constant expression (S56)."
    behavior := "Clang 21 accepts it, giving the type of the object; GCC rejects it."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "constexpr-virtual-call-virtual-base", kind := .missing, rules := ["[dcl.constexpr]/4", "[class.virtual]/2", "[expr.call]/2", "[expr.const.core]/2"]
    standard := "A virtual call in a constant evaluation through a virtual base class subobject (or a base class of the most derived object that has it), whose final overrider is a member of another base class, runs that final overrider as at run time (S56)."
    behavior := "GCC rejects the call (\"calling constexpr member function ... through virtual base subobject\"); Clang rejects constexpr member functions of a class with a virtual base class (catalogue `constexpr-virtual-base`)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-covariant-return-adjustment", kind := .missing, rules := ["[class.virtual]/9", "[dcl.constexpr]/4", "[expr.const.core]/2"]
    standard := "A virtual call in a constant evaluation whose final overrider has a covariant return type converted to a base class subobject at a nonzero offset, its result stored in a local, is a constant expression with the converted pointer (S56)."
    behavior := "GCC 16 stops with an internal compiler error (in cxx_eval_store_expression), a GCC bug; Clang evaluates it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "union-no-active-member-constant", kind := .missing, rules := ["[intro.object]/11", "[intro.object]/12", "[expr.const.const]/4", "[basic.start.static]/2"]
    standard := "A union none of whose members a constexpr constructor initializes has no active member ([class.union.general]/2); its members are inactive union elemental subobjects, which have no constituent values ([intro.object]/11, /12), so the object's initialization is a constant expression ([expr.const.const]/4): `constexpr A a;` is well-formed (probe 1), and a namespace-scope object so initialized is constant-initialized, its value read by an earlier dynamic initialization (probe 2; S57, before not in the reference yet)."
    behavior := "GCC 16 rejects the constexpr variable (\"'A{1}' is not a constant expression\") and initializes the namespace-scope object dynamically (25 for 235); Clang accepts both."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "union-no-active-member-read-constant", kind := .extension, rules := ["[expr.const.core]/2", "[class.union.general]/2"]
    standard := "Reading a member of a union without an active member, here the union of a constexpr variable a class result initializes, is an lvalue-to-rvalue conversion of a non-active member: not a core constant expression (S57)."
    behavior := "GCC 16 accepts the static_assert (reading 0); Clang rejects it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-union-no-constituent-values", kind := .extension, rules := ["[dcl.init.general]/7", "[dcl.constexpr]/6", "[intro.object]/12"]
    standard := "`constexpr A v1;` declares a const object ([dcl.constexpr]/6) and default-initializes it, so its type shall be const-default-constructible ([dcl.init.general]/7), which `A` is not: its anonymous union member's type is a union with non-static data members none of which has a default member initializer. [intro.object]/12's example calls the declaration \"OK, no constituent values\", which the normative text contradicts: candidate Core issue (or an editorial fix of the example, S57)."
    behavior := "GCC 16 accepts it, as the example says; Clang rejects it (\"default initialization of an object of const type 'const A' without a user-provided default constructor\")."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-reference-temporary-constant-destruction", kind := .missing, rules := ["[dcl.constexpr]/6", "[expr.const.defns]/3", "[basic.start.term]/3"]
    standard := "The temporary a constexpr reference binds shall have constant destruction ([dcl.constexpr]/6); a temporary of a class whose user-provided constexpr destructor modifies only the temporary has it ([expr.const.defns]/3: its lifetime considered to start within the hypothetical destruction), so `constexpr const D& rd = D{5};` is well-formed (S55), and the temporary is destroyed at termination after every other object with static storage duration ([basic.start.term]/3, S57; MODEL.md 14 has the order of destruction, which a probe cannot observe)."
    behavior := "Clang 21 rejects the reference (\"non-trivial destruction of lifetime-extended temporary ... is not yet supported\"); GCC 16 accepts it, but destroys the temporary in /4's order, before an object with static storage duration constructed before the reference."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "static-constant-destruction-termination-order", kind := .nonconforming, rules := ["[basic.start.term]/3", "[expr.const.defns]/3", "[stmt.dcl]/4", "[class.temporary]/11"]
    standard := "A complete object with static storage duration having constant destruction is destroyed after every other complete object with static storage duration ([basic.start.term]/3), whether or not it is usable in constant expressions: an object of a class whose user-provided constexpr destructor modifies only the object has it ([expr.const.defns]/3, its lifetime considered to start within the hypothetical destruction; S58 decides it at the start of termination, on the object's values then), so the destructor of an object constructed before it, run first by /4, reads it within its lifetime: a variable at namespace scope, a constructed block variable with static storage duration, a static data member, and a temporary a reference that is not constexpr extends to static storage duration, at namespace or (S59) block scope; (S59) also a block variable first initialized during the destruction of another object with static storage duration, its constant destruction decided when its initialization completes."
    behavior := "Clang 21's and GCC 16's binaries destroy such an object in /4's order, before an object with static storage duration constructed before it, whose destructor then finds the values the first destructor wrote."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-reference-temporary-termination-order", kind := .nonconforming, rules := ["[basic.start.term]/3", "[dcl.constexpr]/6", "[expr.const.defns]/3"]
    standard := "The temporary a constexpr reference binds has constant destruction ([dcl.constexpr]/6), so it is destroyed after every other complete object with static storage duration ([basic.start.term]/3, S57): the destructor of an object constructed before the reference reads it within its lifetime."
    behavior := "Clang 21 rejects the reference (\"non-trivial destruction of lifetime-extended temporary ... is not yet supported\", the entry `constexpr-reference-temporary-constant-destruction`); GCC 16's binary destroys the temporary in /4's order, just after its reference, before an object constructed before it, whose destructor then finds the values the temporary's destructor wrote."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-block-reference-temporary-constant-destruction", kind := .missing, rules := ["[dcl.constexpr]/6", "[expr.const.defns]/3", "[basic.start.term]/3", "[stmt.dcl]/4"]
    standard := "The temporary a constexpr block variable of reference type with static storage duration binds, of a class whose user-provided constexpr destructor modifies only the temporary, has constant destruction ([dcl.constexpr]/6, [expr.const.defns]/3), so the reference is well-formed (S59), and once control has passed through its declaration ([stmt.dcl]/4) the temporary is destroyed at termination after every other object with static storage duration ([basic.start.term]/3): the destructor of an object constructed before it reads it within its lifetime."
    behavior := "Clang 21 rejects the reference (\"must be initialized by a constant expression\"); GCC 16 rejects it (\"call to non-'constexpr' function '__cxa_atexit'\"), the registration of the temporary's destructor in its constant initialization."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "block-static-extended-temporary-unwind", kind := .nonconforming, rules := ["[stmt.dcl]/3", "[except.ctor]/2", "[class.temporary]/6"]
    standard := "When the initialization of a block variable with static storage duration exits via an exception, the temporaries whose lifetime it extends that were constructed (the temporary a reference member of the temporary a block reference binds, or of the variable itself, binds) are destroyed then, and the initialization is tried again the next time control passes through the declaration ([stmt.dcl]/3): two passes destroy one temporary before main returns."
    behavior := "Clang 21 and GCC 16 do not destroy such a temporary when the initialization exits via an exception (they do for a block variable with automatic storage duration); their binaries destroy it at termination."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "throw-copy-initialization", kind := .extension, rules := ["[except.throw]/5"]
    standard := "Copy-initialization of an object of the exception object's class T from an lvalue of type const T, in a context unrelated to T, shall be well-formed, and T's destructor is potentially invoked there: `throw S()` is ill-formed when S's copy constructor is deleted or inaccessible, though the prvalue initializes the exception object itself."
    behavior := "Clang and GCC check only the initialization the throw-expression performs, and accept `throw S()` for a class whose copy constructor is deleted or private."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "catch-pointer-reference", kind := .nonconforming, rules := ["[except.handle]/3"]
    standard := "A handler of type `B*&`, a reference to a pointer that is not const, matches an exception object of pointer type only if its type is `B*`: the standard pointer conversion from `D*` makes a match only for a handler of type `cv B*` or `B* const&` (the third bullet: `cv T` or `const T&`)."
    behavior := "Clang and GCC (the Itanium C++ ABI's matching of type_info objects, which sees the referenced type only) let `catch (B*&)` match a thrown `D*`."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "aggregate-member-destructor-unwind", kind := .nonconforming, rules := ["[except.ctor]/3", "[dcl.init.aggr]"]
    standard := "When an exception terminates an aggregate initialization, the destructor is invoked for each member whose initialization completed: for a member of a class with a user-provided destructor, that destructor, which then destroys the member's own members."
    behavior := "GCC destroys such a member's members without invoking its destructor."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "qualified-definition-block-declaration", kind := .nonconforming, rules := ["[dcl.meaning.general]/3", "[basic.scope.scope]/7"]
    standard := "A definition whose declarator-id is a qualified-id that nominates a namespace corresponds to declarations nominable in it, which precede it and do not inhabit a block scope: a function declared only at block scope belongs to the namespace, but the definition is ill-formed (the example of [dcl.meaning.general]/3: `r` cannot be declared by qualified-id)."
    behavior := "Clang and GCC accept the definition by a qualified name of a function of a namespace declared only at block scope."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "c-linkage-global-variable", kind := .nonconforming, rules := ["[dcl.link]/7"]
    standard := "A declaration of a function with C language linkage and a declaration of a variable that belongs to the global scope, of one name, declare the same entity, whatever namespace the function's declaration is in; a function and a variable cannot be one entity, so the program is ill-formed (the example of [dcl.link]/7: `A::x`)."
    behavior := "GCC accepts a function with C language linkage declared in a namespace with the name of a variable of the global scope, in either order."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "namespace-alias-own-name", kind := .missing, rules := ["[basic.scope.scope]/6", "[namespace.alias]/4"]
    standard := "A namespace-alias-definition whose name is that of a namespace of the same scope and whose qualified-namespace-specifier denotes that namespace (`namespace A {} namespace B = A; namespace A = B;`) declares the name again for the entity it already denotes, so the declarations do not potentially conflict (the example of [basic.scope.scope]/6: \"OK, no effect\")."
    behavior := "Clang rejects the alias as a redefinition of the namespace."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "using-directive-undeclared-std", kind := .extension, rules := ["[namespace.udir]/1", "[basic.lookup.udir]/1", "[basic.lookup.general]/1"]
    standard := "The namespace-name of a using-directive is looked up considering only namespaces, and the program is ill-formed if nothing is found: `using namespace std;` with no declaration of `std` (no header included) is ill-formed; the implicit declarations of the global allocation functions do not introduce `std` ([basic.stc.dynamic.general]/2, note)."
    behavior := "Clang and GCC accept `using namespace std;` when no namespace `std` is declared, as if it were."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "namespace-alias-undeclared-std", kind := .extension, rules := ["[namespace.alias]/1", "[basic.lookup.udir]/1", "[basic.lookup.general]/1"]
    standard := "The qualified-namespace-specifier of a namespace-alias-definition must denote a namespace found by lookup: `namespace s = std;` with no declaration of `std` is ill-formed."
    behavior := "GCC accepts the alias, as if `std` were declared."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "namespace-definition-ambiguous-inline", kind := .extension, rules := ["[namespace.def.general]/2", "[basic.lookup.general]/1"]
    standard := "The identifier of a named-namespace-definition is looked up in the namespace where it appears and in every element of that namespace's inline namespace set; when it finds two namespaces of the name, one there and one in an inline namespace, the lookup is ambiguous and the program is ill-formed."
    behavior := "Clang accepts the definition, extending one of the two namespaces."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "c-linkage-internal", kind := .missing, rules := ["[basic.link]/4", "[dcl.link]/5", "[dcl.link]/7"]
    standard := "A function declared in an unnamed namespace has internal linkage, and a linkage-specification gives C language linkage only to functions and variables whose names have external linkage, so `namespace { extern \"C\" int g() { } }` has no language linkage and is not the same entity as a function with C language linkage of the name in another namespace: both can be defined. [I] Possibly a Core issue: the strict reading separates the two, which then cannot both have the unmangled name the C language linkage of the other gives."
    behavior := "Clang rejects the second definition as a redefinition of the function; GCC accepts the source and fails to assemble it, both definitions having the symbol of the name."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "qualified-definition-two-target-scopes", kind := .extension, rules := ["[dcl.meaning.general]/3", "[basic.scope.scope]/7"]
    standard := "A declarator whose declarator-id is qualified corresponds to declarations nominable in the namespace, those of its inline namespace set included, and they shall all have the same target scope: `int N::f(int)` when `N` and its inline namespace `I` both declare `int f(int)` is ill-formed."
    behavior := "Clang accepts the definition, as of one of the two functions."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "function-type-language-linkage", kind := .extension, rules := ["[dcl.link]/1", "[dcl.link]/5"]
    standard := "Two function types with different language linkages are distinct types even if they are otherwise identical: a pointer to a C function does not convert to a pointer to a C++ function of the same parameters and return type, nor the other way: `extern \"C\" int c(int); int (*pc)(int) = c;` (probe 1) and `extern \"C\" { typedef int (*CF)(int); } CF x = g;` for a C++ `g` (probe 2) are ill-formed (S92), and so is `extern \"C\" { typedef int CF(int); } CF* x = g;` (probe 3, a type alias of a function type; S93)."
    behavior := "Clang 21 and GCC 16 accept both: their function types carry no language linkage, and Itanium mangling has no `Y` in either (`typeid(CF).name()` is `FiiE`)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown  },
  { id := "function-pointer-arithmetic", kind := .extension, rules := ["[expr.add]/1", "[expr.post.incr]/1", "[expr.sub]/1"]
    standard := "A pointer operand of additive arithmetic is a pointer to a completely-defined object type, and a pointer to function is none: `p + 1` (probe 1), `p++` (probe 2) and `p[0]` (probe 3) for a pointer to function `p` are ill-formed (S92)."
    behavior := "GCC 16 accepts them (a -Wpointer-arith warning, an error with -pedantic-errors); Clang 21 rejects them."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown  },
  { id := "main-named-by-expression", kind := .extension, rules := ["[basic.start.main]/3"]
    standard := "The function main shall not be named by an expression: a call `main()` is ill-formed (probe 1), and so are `&main` and `main` converted to a pointer to function (probe 2; S92)."
    behavior := "Clang 21 and GCC 16 accept both, warning only with -pedantic (Clang's -Wmain, GCC's -Wpedantic)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown  },
  { id := "c-linkage-main", kind := .extension, rules := ["[basic.start.main]/3", "[dcl.link]/5"]
    standard := "A program that declares an entity named `main` with C language linkage, in any namespace, is ill-formed, and the main function shall not be declared with a linkage-specification other than `\"C++\"`: `namespace N { extern \"C\" int main(); }` and `extern \"C\" int main() { }` are ill-formed."
    behavior := "Clang and GCC accept both."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown  },
  { id := "using-declaration-later-default-argument", kind := .missing, rules := ["[namespace.udecl]/9", "[dcl.fct.default]/12"]
    standard := "A using-declarator names the declarations of a function that precede it, and the default arguments a later redeclaration in the namespace adds are considered ([namespace.udecl]/9, note): when an overload set contains a declaration of a function whose host scope is the namespace, the default arguments of every reachable declaration with that host scope are available to the call ([dcl.fct.default]/12, notes). After `namespace N { int f(int a, int b = 2); } using N::f; namespace N { int f(int a = 5, int b); }`, the call `f()` is `N::f(5, 2)`."
    behavior := "Clang rejects the call, using only the default arguments of the declarations the using-declarator names."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "using-declarator-parameter-name", kind := .missing, rules := ["[basic.scope.block]/2", "[basic.scope.scope]/4", "[namespace.udecl]/10"]
    standard := "A using-declarator corresponds to no declaration ([basic.scope.scope]/4), so one in the outermost block of a function body that names `N::x` does not potentially conflict with the parameter `x` ([basic.scope.block]/2), and [namespace.udecl]/10 compares the declarations it names only with those whose host scope is the block, which a parameter's is not: it hides the parameter. [I] Possibly a Core issue: a variable `x` declared there is ill-formed."
    behavior := "Clang rejects the using-declaration as conflicting with the parameter; GCC accepts it."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "using-declarator-member-conflict", kind := .extension, rules := ["[namespace.udecl]/10", "[basic.scope.scope]/4", "[basic.scope.scope]/6"]
    standard := "A declaration named by a member using-declarator and a member of the class of that name potentially conflict when they correspond and denote different entities, in either order: `struct D : B { using B::x; int x; };`, both data members, is ill-formed."
    behavior := "Clang accepts a data member declared after a using-declarator that names a base class's data member of its name, the member hiding it; it rejects the other order."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "using-declarator-member-duplicate", kind := .extension, rules := ["[namespace.udecl]/8"]
    standard := "A declaration named by two using-declarators that inhabit the same class scope makes the program ill-formed, also when the two name it through different base classes: in the example, `using D2::i;` after `using D1::i;`, both naming `C::i`."
    behavior := "Clang accepts the second using-declarator when its nested-name-specifier differs from the first's; it rejects the same using-declarator twice."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "address-of-member-two-subobjects", kind := .missing, rules := ["[class.member.lookup]/5", "[class.member.lookup]/11", "[expr.unary.op]/3"]
    standard := "A lookup set whose declarations are found through two base class subobjects of one class is the shared declaration set with both subobjects, not invalid, so `&D::i` naming `B1::i` through two `B1` subobjects is unambiguous and has type `int B1::*` (the example of [class.member.lookup]/11, \"Unambiguous\"); only its conversion to `int D::*` is ambiguous ([conv.mem]/2)."
    behavior := "Clang and GCC reject `&D::i` as finding a non-static member in multiple base class subobjects."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "using-declarator-member-typedef", kind := .missing, rules := ["[namespace.udecl]/10", "[basic.scope.scope]/6", "[class.mem.general]/8"]
    standard := "A member using-declarator naming a base class's type alias and a member typedef of the class of that name denoting the same type do not potentially conflict ([basic.scope.scope]/6: they do not denote different entities), and the using-declaration declares no member ([class.mem.general]/4), so the typedef is the class's only declaration of its name ([class.mem.general]/8). [I] Possibly a Core issue: compilers treat it as a redeclaration of the member."
    behavior := "Clang and GCC reject the typedef as a redefinition of, or conflicting with, the name the using-declaration introduced."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "using-declarator-hidden-inaccessible", kind := .missing, rules := ["[namespace.udecl]/11", "[namespace.udecl]/14", "[basic.scope.scope]/4"]
    standard := "The set a member using-declarator of `D` names leaves out the base member functions that, considered as members of `D`, correspond to a function `D` declares (/11), so only the declarations left must be accessible (/14): `using B::f;` with `B::f(char)` private and `D::f(char)` declared after it is well-formed; likewise `using B::operator=;` with `B::operator=(int)` private behind `D::operator=(int)` (probe 2)."
    behavior := "Clang and GCC reject the using-declarator, `B::f(char)` being private, though `D::f(char)` hides it."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "using-declarator-hidden-inaccessible-earlier", kind := .missing, rules := ["[namespace.udecl]/11", "[namespace.udecl]/14"]
    standard := "As `using-declarator-hidden-inaccessible`, with `D::f(char)` declared before the using-declarator: the private `B::f(char)` is hidden, not named, and need not be accessible."
    behavior := "Clang rejects the using-declarator as naming the private `B::f(char)`; GCC accepts it when the hiding declaration precedes it."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "using-declarator-hidden-ref-qualifier", kind := .missing, rules := ["[namespace.udecl]/11", "[basic.scope.scope]/3", "[basic.scope.scope]/4"]
    standard := "`B::g() &`, considered as a member of `D`, corresponds to `D::g()`: exactly one of them has no ref-qualifier and their object parameters, `D&` and `D&`, are the same after removing references ([basic.scope.scope]/3), so `using B::g;` does not name it (/11) and `d.g()` calls `D::g()`; likewise `B::k() const` and `D::k() const &` (probe 2), and `B::operator=(int) &` behind `D::operator=(int)` (probe 3)."
    behavior := "GCC keeps `B::g() &` among the candidates and calls `d.g()` ambiguous, and `c.k()` for a const `D`; Clang hides them."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "using-declarator-constructor-terminal-name", kind := .extension, rules := ["[class.qual]/1", "[namespace.udecl]/1"]
    standard := "A using-declarator names a constructor when the search in the class its nested-name-specifier names finds that class's injected-class-name, or, only for a dependent terminal name, when that name is the nested-name-specifier's terminal name: with `using T = B;`, `using T::T;` in `D : B` searches `B` for `T`, finds nothing and is ill-formed (`using T::B;` names `B`'s constructors)."
    behavior := "Clang and GCC take `using T::T;` to name `B`'s constructors, as C++11 to C++17 said of a using-declarator that is a member-declaration whose name is the last component of its nested-name-specifier."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "inherited-constructor-tie-break-types", kind := .extension, rules := ["[over.match.best.general]/2", "[over.match.best.general]/3"]
    standard := "A constructor `D(long)` of `D` is better than the inherited `B(short)` only if their conversion sequences say so, or, if not that, the parameters for all arguments have the same type: for an `int` both are conversions, the types differ, and `D d(1);` is ambiguous."
    behavior := "Clang prefers the constructor of the derived class to the inherited one whatever their parameter types (it does not implement the condition on them), and calls `D(long)`."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "inherited-constructor-omitted-arguments", kind := .missing, rules := ["[class.inhctor.init]/1"]
    standard := "The invocation of an inherited constructor, including the evaluation of any arguments, is omitted if its base class subobject is not to be initialized as part of the object: in the second example of [class.inhctor.init]/1, `B() : A(bar()) {}` does not call `bar` for `C c;` (nor for `B b;`), the virtual base class `V` being initialized by the most derived object."
    behavior := "Clang evaluates the arguments (`bar()` is called) and omits only the call of `V(int)`; GCC omits both."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "using-declarator-function-duplicate", kind := .extension, rules := ["[namespace.udecl]/8"]
    standard := "A member function named by two using-declarators that inhabit the same class scope makes the program ill-formed, also when they name it through different nested-name-specifiers: `using C1::f; using C2::f;` both naming `A::f` through two base classes of `A`, and `using A::operator=; using C::operator=;` both naming `A::operator=(int)`, the second through `C`'s using-declarator (probe 2)."
    behavior := "Clang and GCC accept the second using-declarator when its nested-name-specifier differs from the first's (GCC rejects it for a data member, `using-declarator-member-duplicate`), also when /11 hides from both some of the functions they name but not the others: `A::f(double)` beside a hidden `A::f(int)` (probe 3), and `A::f() const`, which does not correspond to `D::f()` (probe 4)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "using-declarator-hidden-duplicate", kind := .missing, rules := ["[namespace.udecl]/8", "[namespace.udecl]/11"]
    standard := "A base member function that, considered as a member of `D`, corresponds to a function `D` declares is not in the set any using-declarator of `D` names (/11), so it is named by none, and two using-declarators that would name it do not make the program ill-formed (/8: \"if a declaration is named by two using-declarators\"): `using B::f; using B::f;` beside `D::f(int)`, which hides `B::f(int)`. [I] Read literally (MODEL.md 11); possibly a Core issue, /8 being meant to forbid a using-declarator repeated in a class."
    behavior := "Clang and GCC reject the second using-declarator as a redeclaration of the first when their nested-name-specifiers are the same (they accept it when they differ)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "using-declarator-ignored-class-duplicate", kind := .extension, rules := ["[namespace.udecl]/1", "[namespace.udecl]/8", "[basic.lookup.general]/4"]
    standard := "A using-declarator names the set of declarations its lookup finds, a class that [basic.lookup.general]/4 would discard included (/1: \"merely ignored when checking for ambiguity\"), so two using-declarators of a class whose lookups find the class `A::g` beside the function `A::g` both name the class, and the program is ill-formed (/8), though `D::g(int)` hides the function (/11)."
    behavior := "Clang and GCC accept the second using-declarator: the class they do not count as named."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "aggregate-default-member-initializer-temporary", kind := .nonconforming, rules := ["[intro.execution]/5", "[dcl.init.aggr]/6", "[class.temporary]/4"]
    standard := "In aggregate initialization (`D d{};`, `D d = {};`, [dcl.init.list]/3), \"performing the initialization of the entity (including evaluating default member initializers of an aggregate) is also considered part of the full-expression\" ([intro.execution]/5), so a temporary a default member initializer creates is destroyed at the end of the init-declarator, after the later members are initialized ([class.temporary]/4); also for an aggregate member copy-initialized from `{}` (probe 3). A default member initializer a constructor uses is a full-expression of its own."
    behavior := "Clang destroys the temporary at the end of the default member initializer, before the next member is initialized, as for a constructor."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "trivial-assignment-base-using-declarator", kind := .nonconforming, rules := ["[class.copy.assign]/7", "[class.copy.assign]/9", "[class.copy.assign]/12", "[namespace.udecl]/12"]
    standard := "For `Y : M`, where `M` declares only `M& operator=(M&)` (so no move assignment operator, /4) and `using B::operator=;`, overload resolution for the xvalue `M` subobject selects `B`'s move assignment operator, which is not a direct member of `M`: `Y`'s implicit move assignment operator is not trivial (/9) and assigns the `B` subobject of its `M` subobject only (/12), leaving `M::w` as it was."
    behavior := "Clang and GCC take `Y`'s move assignment operator for trivial (`__is_trivially_assignable(Y&, Y&&)`) and copy the whole object, `M::w` included."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "trivial-assignment-member-using-declarator", kind := .nonconforming, rules := ["[class.copy.assign]/7", "[class.copy.assign]/9", "[class.copy.assign]/12"]
    standard := "For `X { M m; }`, with `M` as in `trivial-assignment-base-using-declarator`, overload resolution for the xvalue member selects `B`'s move assignment operator named by `M`'s using-declarator, so `X`'s implicit move assignment operator assigns `m` as if by that call (/12): its `B` subobject only. [I] /9 calls it trivial, the operator selected for a member needing only to be trivial (for a base class subobject it must also be a direct member of that class), which is possibly a Core issue: a trivial assignment that does not assign all of the object."
    behavior := "Clang and GCC copy the whole member, `M::w` included, as for a trivial assignment of the whole object."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "anonymous-union-member-beside-class", kind := .extension, rules := ["[basic.scope.scope]/4", "[basic.scope.scope]/6", "[class.union.anon]/1"]
    standard := "A class or an enumeration and a member of an anonymous union of its name, bound in one scope, correspond (/4 exempts from correspondence a type beside a \"non-static data member other than of an anonymous union\") and denote different entities, so they potentially conflict and the program is ill-formed: in a class, in either order (probes 1, 2, 4 for an enumeration), and in a block (probe 3)."
    behavior := "GCC accepts the class or enumeration and the member; Clang rejects them (\"redefinition of 'x' as different kind of symbol\", \"member of anonymous union redeclares 'x'\")."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "using-declarator-type-beside-member", kind := .missing, rules := ["[namespace.udecl]/10", "[basic.scope.scope]/4", "[basic.lookup.general]/3", "[basic.lookup.general]/4"]
    standard := "`using B::x;` naming the member class `B::x` and a data member `int x` of the class do not correspond, so they do not conflict in either order; the class search replaces the using-declarator by the class and discards it beside the data member, so `d.x` is the data member and `struct D::x` the class; in a class derived from it, `x` finds that data member too (probe 2)."
    behavior := "GCC rejects the using-declarator after the data member (\"'B::x' invalid in 'struct D' because of local member 'int D::x' with same name\"), and in the further derived class takes `x` for the type; Clang follows the draft."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "class-named-like-parameter", kind := .missing, rules := ["[basic.scope.block]/2", "[basic.scope.scope]/4"]
    standard := "A class declared in the outermost block of a function body with the name of a parameter does not correspond to the parameter (a type and a variable), so it does not potentially conflict with it, and /2 does not make the program ill-formed."
    behavior := "GCC rejects the class (\"declaration of 'struct f(int)::x' shadows a parameter\")."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "parameter-hides-class-in-body", kind := .nonconforming, rules := ["[basic.scope.param]/1", "[basic.scope.block]/1", "[basic.lookup.unqual]/2"]
    standard := "The compound-statement of a function body has a block scope of its own, nested in the function parameter scope, so an unqualified name used in the body after a class of its name declared there finds the class before the parameter: `sizeof(x)` is the size of the class."
    behavior := "Clang finds the parameter, as if the parameters and the class were bound in one scope where the variable hides the class, and gives the size of `int`. GCC rejects the class (`class-named-like-parameter`), so the probe does not tell what its lookup would find."
    switch := none
    clang := .has probed, gcc := .unknown, msvc := .unknown },
  { id := "sizeof-function-type", kind := .nonconforming, rules := ["[expr.unary.general]/1", "[dcl.name]/1", "[dcl.ambig.res]/2", "[expr.sizeof]/1"]
    standard := "The operand of `sizeof ( ... )` is a nofun-type-id or an expression ([expr.unary.general]/1), and `X()` is no nofun-type-id ([dcl.name]/1: a noptr-nofun-declarator's parameters-and-qualifiers follow a noptr-nofun-declarator), so no ambiguity arises ([dcl.ambig.res]/2, note and example `sizeof(int());  // expression`): `sizeof(X())` is the size of a value-initialized `X` prvalue, an unevaluated operand, `sizeof(X)` (probe 1); its destructor is not potentially invoked (probe 2, deleted; `unevaluated-prvalue-destructor`, MODEL.md 14 [I]); `sizeof(int())` is `sizeof(int)` (probe 3), and so is `sizeof(int(unsigned(a)))`, a functional cast (probe 4, /2's example: `// expression`)."
    behavior := "Clang and GCC take `X()` there for the type-id \"function returning X\", as before the nofun-type-id of the draft: Clang rejects the program (\"invalid application of 'sizeof' to a function type\"), GCC gives 1 with a warning (-Wpointer-arith); both read `int(unsigned(a))` as the function type `int(unsigned a)` too."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "sizeof-function-type-accepted", kind := .extension, rules := ["[expr.unary.general]/1", "[dcl.name]/1", "[expr.sizeof]/1"]
    standard := "`sizeof(X(void))` and `sizeof(int(int))` are no nofun-type-ids ([dcl.name]/1), so their operands are the expressions `X(void)` and `int(int)`, which do not parse: the programs are ill-formed (and sizeof of a function type is ill-formed too, [expr.sizeof]/1), as is `sizeof(F)` for a typedef-name `F` of a function type (probe 3; S93)."
    behavior := "GCC accepts them as sizeof applied to a function type, giving 1, with only a warning (-Wpointer-arith); Clang rejects them."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "alignof-function-type", kind := .extension, rules := ["[expr.unary.general]/1", "[expr.alignof]/1", "[dcl.name]/1"]
    standard := "The operand of alignof is a nofun-type-id ([expr.unary.general]/1, [expr.alignof]/1), with no expression form, and `X()` and `X(void)` are none ([dcl.name]/1): `alignof(X())` and `alignof(X(void))` are ill-formed, and so is `alignof(F)` for a typedef-name `F` of a function type, which is no complete object type (probe 3; S93)."
    behavior := "GCC accepts alignof applied to the function type, giving 1, without a diagnostic; Clang rejects it (\"invalid application of 'alignof' to a function type\")."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "alignof-expression", kind := .extension, rules := ["[expr.unary.general]/1", "[expr.alignof]/1", "[dcl.name]/1"]
    standard := "alignof has only the form `alignof ( nofun-type-id )` ([expr.unary.general]/1, [expr.alignof]/1): `alignof(a)` for a variable `a` (probe 1) and `alignof(int(a))` (probe 2: `int(a)` is no nofun-type-id, [dcl.name]/1) are ill-formed."
    behavior := "Clang and GCC accept alignof applied to an expression, the alignment of its type, as a GNU extension (a warning only with -pedantic)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "cstyle-cast-value-initialization", kind := .missing, rules := ["[expr.cast]/2", "[dcl.name]/1", "[dcl.ambig.res]/2"]
    standard := "A cast-expression's `( nofun-type-id ) cast-expression` takes a nofun-type-id, and `int()` and `int(unsigned(a))` are none ([dcl.name]/1), so `(int())+1` and `(int(unsigned(a)))+1` are additions of a parenthesized expression ([dcl.ambig.res]/2's example: `// expression`): 1 (probe 1), and `a + 1` (probe 2)."
    behavior := "Clang and GCC read the parentheses as a cast to a function type and reject the programs (\"C-style cast from 'int' to 'int ()' is not allowed\", \"invalid cast to function type\")."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "sizeof-trailing-return-type-expression", kind := .missing, rules := ["[dcl.ambig.res]/2", "[expr.unary.general]/1"]
    standard := "A construct that could be a type-id whose outermost abstract-declarator would have a trailing-return-type is one only if it starts with `auto` ([dcl.ambig.res]/2), and `B()->C[1]` is no nofun-type-id anyway: `sizeof(B()->C[1])` for `typedef struct BB { int C[2]; } *B;` is sizeof of the expression, `sizeof(int)` (/2's example: OK)."
    behavior := "GCC rejects it (\"'type name' function with trailing return type not declared with 'auto' type specifier\"); Clang follows the draft."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "object-declaration-trailing-return-type", kind := .missing, rules := ["[dcl.ambig.res]/1"]
    standard := "A construct that could be a declaration whose outermost declarator would have a trailing-return-type is one only if it starts with `auto` ([dcl.ambig.res]/1), so in `S a(B()->C);` the potential parameter declaration `B()->C` is none and the declaration is an object's, its initializer the expression `B()->C` (/1's example: object declaration; its execution is undefined, `B()` being a null pointer value: tests/run's `ub-dcl-ambig-res-trailing-arrow.cpp`)."
    behavior := "GCC rejects it (\"'parameter' function with trailing return type not declared with 'auto' type specifier\"), taking it for a function declaration; Clang follows the draft."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "typeid-member-without-object", kind := .missing, rules := ["[expr.prim.id.general]/4", "[expr.typeid]/5"]
    standard := "A non-static data member may be named without an object in an unevaluated operand, which the operand of typeid is when it is not a glvalue of a polymorphic class type: `typeid(m)` in a static member function is well-formed, as `sizeof(m)` is."
    behavior := "GCC rejects `typeid(m)` in a static member function (\"invalid use of member in static member function\"), though it accepts `sizeof(m)` there."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "dynamic-cast-reference-prvalue", kind := .extension, rules := ["[expr.dynamic.cast]/2"]
    standard := "If T is an lvalue reference type, the operand of `dynamic_cast<T>(v)` shall be an lvalue of a complete class type: `dynamic_cast<B&>(A())` and `dynamic_cast<const A&>(B())` (whose operand is a prvalue) are ill-formed, whether the cast is a run-time check or /4's conversion to a base class."
    behavior := "GCC accepts a prvalue operand of a cast to an lvalue reference type (probe 1: the run-time check, which then fails and throws; probe 2: to a base class)."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "global-std-predeclared", kind := .nonconforming, rules := ["[basic.scope.scope]/6", "[basic.link]/8", "[namespace.std]/1"]
    standard := "A translation unit that includes no header may declare `std` in the global namespace as other than a namespace when the declaration does not declare the same entity as the library's namespace `std` ([basic.link]/8: a variable with internal linkage, `const int std = 1;`, [basic.link]/3): no declaration of the namespace precedes it in the unit."
    behavior := "GCC declares the namespace `std` in every translation unit, and rejects the variable as a redeclaration of `std` as a different kind of entity."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "using-enum-type-only-lookup", kind := .missing, rules := ["[enum.udecl]/1", "[basic.lookup.general]/4"]
    standard := "A using-enum-declarator names the declarations type-only lookup finds for it, so a variable, a function or a data member of the enumeration's name does not hide the enumeration: /1's example `int E; using enum E;` in a block is OK, as are `int E();` beside `enum class E` at namespace scope (probe 2), a data member `int E;` of the class whose member enumeration `S::E` is named (probes 3 and 5) and a variable `N::E` beside the enumeration `N::E` (probe 4)."
    behavior := "GCC's lookup for a using-enum-declarator finds the declaration that hides the enumeration and rejects it (\"'E' is not a type\"); Clang follows the draft."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "using-declarator-own-member-enumerator", kind := .missing, rules := ["[namespace.udecl]/3", "[namespace.udecl]/10", "[basic.scope.scope]/6", "[enum.udecl]/2"]
    standard := "A member using-declarator may name an enumerator of the class's own member enumeration (/3: it names an enumerator), and naming an unscoped one, whose name is also bound in the class scope ([dcl.enum]/12), denotes the same entity as that binding, so nothing potentially conflicts: `struct S { enum E { a }; using E::a; };` and `struct S { enum E { a }; using enum E; };` are well-formed."
    behavior := "GCC rejects the using-declarator as conflicting with the enumerator's own binding in the class (\"'using S::E::a' conflicts with a previous declaration\"); Clang follows the draft."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "using-declarator-enumerator-two-bases", kind := .missing, rules := ["[class.member.lookup]/5", "[namespace.udecl]/2", "[enum.udecl]/2"]
    standard := "When the using-declarators of two base classes name one enumerator, the lookup sets of the two base class subobjects have the same declaration set, so the merge shares it ([class.member.lookup]/5) and `D::a` names the enumerator: with `using enum E;` (probe 1) and with `using E::a;` (probe 2) in each base."
    behavior := "GCC rejects the name as ambiguous (\"reference to 'a' is ambiguous\"); Clang follows the draft."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "using-enum-empty-duplicate", kind := .missing, rules := ["[enum.udecl]/2", "[namespace.udecl]/8"]
    standard := "A using-enum-declaration is equivalent to a using-declaration for each enumerator (/2), so two of one enumeration without enumerators in a class name no declaration twice ([namespace.udecl]/8): well-formed. [I] [class.mem.general]/4 does not list a using-enum-declaration among the member-declarations that declare no member, read with /2 (MODEL.md 14); possibly a Core issue."
    behavior := "Clang rejects the second using-enum-declaration as a redeclaration of the first (\"redeclaration of using-enum declaration\"); GCC accepts it."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "using-enum-declarator-duplicate", kind := .extension, rules := ["[namespace.udecl]/8", "[enum.udecl]/2"]
    standard := "A using-enum-declaration in a class is equivalent to a using-declaration for each enumerator (/2), whose using-declarators inhabit the class scope, so `using enum E;` and `using E::a;` in one class name the enumerator `E::a` twice, in either order: ill-formed ([namespace.udecl]/8)."
    behavior := "Clang accepts a using-declarator and a using-enum-declaration of one class that name one enumerator, in either order (probes 1 and 2); it rejects two using-enum-declarations of one enumeration. GCC follows the draft."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "using-declarator-later-enumerator", kind := .extension, rules := ["[namespace.udecl]/10", "[dcl.enum]/12", "[enum.udecl]/2"]
    standard := "[I] (MODEL.md 14) An unscoped enumerator binds its name in the scope that contains its enum-specifier ([dcl.enum]/12), and [namespace.udecl]/10's \"inhabits the target scope of another declaration B\" is read as the scope where B binds its name (S26's host scope, and for an unscoped enumerator that scope too): a using-declaration naming `E::a` and an unscoped enumerator `a` of another enumeration in one scope potentially conflict in either order, ill-formed. Candidate Core issue: literally the enumerator's target scope is its enumeration's scope, and a using-declarator corresponds to no declaration ([basic.scope.scope]/4), so neither /10 nor [basic.scope.scope]/6 would apply."
    behavior := "Clang accepts the enumerator declared after the using-declaration (probe 1: `using E::a;`, probe 2: `using enum E;`) and rejects the other order; GCC rejects both orders."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "anonymous-union-unnamed-namespace", kind := .missing, rules := ["[class.union.anon]/2", "[basic.link]/4"]
    standard := "Only an anonymous union declared in the scope of a namespace with external linkage shall use `static`; an unnamed namespace has internal linkage, so `namespace { union { int a; }; }` is a namespace-scope anonymous union variable, its members named in the namespace (unqualified, by `N::a` and through using-directives), zero-initialized, constant-initialized by a default member initializer."
    behavior := "GCC rejects every anonymous union of an unnamed namespace that is not `static` (\"namespace-scope anonymous aggregates must be static\"); Clang follows the draft for the unnamed namespace itself."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "anonymous-union-internal-named-namespace", kind := .missing, rules := ["[class.union.anon]/2", "[basic.link]/4"]
    standard := "A namespace declared directly or indirectly within an unnamed namespace has internal linkage ([basic.link]/4), so an anonymous union of `namespace { namespace M { ... } }` need not be `static`."
    behavior := "Clang and GCC reject it, requiring `static` in every named namespace."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "anonymous-union-member-enclosing-name", kind := .missing, rules := ["[class.union.anon]/1", "[basic.scope.scope]/4"]
    standard := "The names of the members of an anonymous union are bound in the scope inhabited by the union declaration: those of `namespace N { static union { int a; }; }` in N's scope, where they correspond to no declaration of the global namespace, so `int a;` at global scope is another entity, `::a`, and `N::a` the member."
    behavior := "GCC rejects the anonymous union as a redeclaration of the global `a`, and then finds no `N::a` (probe 1; probe 2 through an unnamed namespace); in a block it follows the draft. Clang follows the draft."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "duplicate-storage-class-specifier", kind := .extension, rules := ["[dcl.stc]/1"]
    standard := "At most one storage-class-specifier shall appear in a decl-specifier-seq, except that `thread_local` may appear with `static` or `extern`: `static static int x;` is ill-formed, and so is `S static static s;` at namespace (probe 3) and block scope (probe 4)."
    behavior := "Clang accepts a repeated `static` with a warning (-Wduplicate-decl-specifier), at namespace scope and on a static anonymous union of a block; GCC rejects it."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "storage-class-without-declarator", kind := .extension, rules := ["[dcl.stc]/1", "[dcl.stc]/4"]
    standard := "If a storage-class-specifier appears in a decl-specifier-seq, the init-declarator-list shall not be empty, except for an anonymous union declared in a namespace scope, and `static` applies only to variables, functions, structured bindings and anonymous unions: `static struct S {};`, `static enum E { e };` and `static union U { int a; };` are ill-formed (in a member-declaration too, before or after the class-specifier, probes 6 and 7), at namespace and at block scope."
    behavior := "Clang accepts them with a warning that `static` is not permitted on a declaration of a type; GCC rejects them."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "using-declarator-anonymous-union-member", kind := .extension, rules := ["[namespace.udecl]/10", "[basic.scope.scope]/4", "[basic.scope.scope]/6"]
    standard := "A member of an anonymous union corresponds to every declaration of its name in its scope that is not a using-declarator ([basic.scope.scope]/4: not a function, and a data member of an anonymous union beside a type), and is a new entity, so a declaration that a using-declarator of the scope names potentially conflicts with it: `using M::a; union { int a; };` is ill-formed in a block and at namespace scope, and so is a using-enum-declaration naming an enumerator `a` before it ([enum.udecl]/2)."
    behavior := "Clang accepts the anonymous union declared after the using-declarator, the member hiding the declaration it names; it rejects the other order. GCC rejects both."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "c-linkage-internal-static", kind := .missing, rules := ["[basic.link]/3", "[dcl.link]/5", "[dcl.link]/7", "[dcl.stc]/6"]
    standard := "A function explicitly declared `static` has internal linkage, in that declaration or an earlier one of it, and a linkage-specification gives C language linkage only to functions whose names have external linkage ([dcl.link]/5, its example's `f4`): `extern \"C\" { static int f() { } }` has no language linkage and is another entity than a function with C language linkage of its name in another namespace ([dcl.link]/7), and `static int f(); extern \"C\" int f() { }` defines the static function. As `c-linkage-internal` for an unnamed namespace, where Clang deviates too."
    behavior := "GCC gives the static function the symbol of its name and fails to assemble two definitions (probe 1), and rejects the later declaration in a linkage-specification as conflicting (probe 2). Clang follows the draft."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "cv-qualifier-without-declarator", kind := .extension, rules := ["[dcl.type.cv]/1"]
    standard := "If a cv-qualifier appears in a decl-specifier-seq, the init-declarator-list of the simple-declaration or the member-declarator-list of the member-declaration shall not be empty: `const struct S { int a; };` (probe 1), `struct S { int a; } const;` (probe 2), `const enum E { e };` (probe 3), the member-declaration `const struct S { int a; };` (probe 4) and `const struct S { int x; };` in a block (probe 5) are ill-formed."
    behavior := "Clang accepts them with a warning that `const` is not permitted on a declaration of a type; GCC rejects them."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "const-anonymous-union", kind := .extension, rules := ["[dcl.type.cv]/1", "[class.union.anon]/1"]
    standard := "An anonymous union is `union { member-specification } ;`, and a declaration whose decl-specifier-seq has a cv-qualifier needs an init-declarator or a member-declarator: `const union { int a; };` in a block (probe 1), `static const union { int a; };` at namespace scope (probe 2) and the member-declaration `const union { int a; };` (probe 3) are ill-formed."
    behavior := "Clang and GCC accept them without a diagnostic."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "duplicate-cv-qualifier", kind := .extension, rules := ["[dcl.type.general]/2"]
    standard := "`const` can be combined with any type specifier except itself: `const const int x = 1;` (probe 1) and `const struct S { int a; } const s{1};` (probe 2) are ill-formed."
    behavior := "Clang accepts them with a warning (-Wduplicate-decl-specifier); GCC rejects them."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "union-variant-member-default-constructor", kind := .missing, rules := ["[class.default.ctor]/2", "[class.default.ctor]/3", "[class.base.init]/9"]
    standard := "The defaulted default constructor of a union is deleted only for the reasons of [class.default.ctor]/2, none of which concerns a variant member with a non-trivial default constructor (P3074R7 removed that bullet); it is trivial (/3), and default-initialization of `union U { S s; int i; };` initializes no member, so `U u;` and a static anonymous union with such a member are well-formed. S60: so is the default constructor of a class with such a union as a member or an anonymous union member, which is trivial: an assignment through a member of such a class type creates it ([class.union.general]/5, probes 3 and 4; before S60 the subset called the union's default constructor non-trivial, so the assignment created no member, undefined), and a jump may pass its default-initialization ([stmt.dcl]/2, probe 5; before S60 called ill-formed)."
    behavior := "Clang and GCC reject the default-initialization, calling the union's (or the class's) default constructor deleted, as before P3074R7."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "union-variant-member-destructor", kind := .missing, rules := ["[class.dtor]/7", "[class.dtor]/8", "[class.union.general]/5"]
    standard := "A union's defaulted destructor is deleted only by [class.dtor]/7's union rules (P3074R7; the first not applied by the policy for CWG2999 and CWG3189, MODEL.md), none of which a variant member with a non-trivial destructor and no default member initializer meets, and it is trivial (/8: \"either X is a union or\"): `union U { S s; int i; U() : i(1) {} }; U u;` (probe 1), a class whose anonymous union member has such a member, its destructor trivial too (probe 2), a union member of a class with a trivial default constructor and assignment but a user-provided destructor, created by an assignment (probe 3), and anonymous union variables with static storage duration with such a member (probe 4) are well-formed (S60)."
    behavior := "Clang and GCC reject them, calling the union's (or the class's) destructor or default constructor deleted, as before P3074R7."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "union-variant-member-deleted-destructor", kind := .missing, rules := ["[class.default.ctor]/2", "[class.dtor]/7"]
    standard := "A variant member whose destructor is deleted (probe 1) or inaccessible (probe 2) makes a union's defaulted default constructor deleted only if it has a default member initializer ([class.default.ctor]/2's last bullet: \"either S is non-variant or S has a default member initializer\"), and the union's destructor not deleted (/7's union rules); a class whose anonymous union member has one is default-constructible too (probe 3) (S60)."
    behavior := "Clang and GCC reject the default-initialization, calling the default constructor deleted, as before P3074R7."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-call-inactive-union-member", kind := .extension, rules := ["[expr.const.core]/2", "[basic.life]/7", "[basic.life]/8", "[class.union.general]/2"]
    standard := "A member function called for a variant member that is not the active member of its union is undefined ([basic.life]/7, /8: the member is not within its lifetime), so not a core constant expression: a non-virtual call (probe 1), a virtual call through a polymorphic member of a constexpr union (probe 2) and one after another member became active by assignment within the evaluation (probe 3) (S60)."
    behavior := "GCC 16 accepts the static_assert-declarations; Clang rejects them (\"member call on member 'p' of union with active member 'i' is not allowed in a constant expression\")."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "explicit-destructor-call-base-subobject-virtual-base", kind := .nonconforming, rules := ["[class.dtor]/13", "[class.dtor]/16", "[class.virtual]/16"]
    standard := "A qualified explicit destructor call for a base class subobject, `u.d.B::~B()` (probe 1) or `p->B::~B()` through a pointer to it (probe 2, the destructor virtual and the call not), runs `B`'s destructor for an object that is not a most derived object, so it destroys none of `B`'s virtual base classes ([class.dtor]/13: \"if X is the most derived class ..., its destructor calls the destructors for X's virtual base classes\") (S61)."
    behavior := "Clang 21 and GCC 16 run `B`'s complete-object destructor (Itanium D1), which destroys the virtual base class subobject `V` too: the probes exit 1."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "destructor-name-base-class-unqualified", kind := .extension, rules := ["[basic.lookup.qual.general]/4", "[class.dtor]/16"]
    standard := "In `u.d.~B()` for an object expression of class `D` derived from `B`, the member-qualified type-name `B` denotes `B` under both its unqualified lookup and its search in `D`, never `D`, its lookup context: [basic.lookup.qual.general]/4's \"shall refer to its (original) lookup context\" makes it ill-formed; only a qualified name destroys a base class subobject (S61)."
    behavior := "GCC 16 accepts it and runs `B`'s destructor; Clang rejects it (\"destructor type 'B' in object destruction expression does not match the type 'D' of the object being destroyed\")."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "pseudo-destructor-block-exit-constant", kind := .nonconforming, rules := ["[expr.call]/4", "[stmt.dcl]/2", "[expr.const.core]/2"]
    standard := "[I] (MODEL.md 9.1, docs/UNCLEAR.md) A pseudo-destructor call ends the lifetime of an automatic object of scalar type ([basic.life]/2), whose block then exits: no destructor is invoked there ([class.dtor]/18 is about destructors, [basic.life]/11 about a type with a non-trivial destructor) and no rule makes the destruction of the scalar at the exit undefined, so `constexpr int f() { int i = 1; i.~I(); return 0; }` is a constant expression (S61)."
    behavior := "Clang 21 and GCC 16 reject the static_assert-declaration (Clang: \"destroying object 'i' whose lifetime has already ended\"; GCC: \"destroying 'i' outside its lifetime\"), treating the exit's destruction of the scalar as undefined."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-placement-new-const-object", kind := .extension, rules := ["[expr.const.core]/2", "[basic.life]/9", "[basic.life]/12"]
    standard := "A const complete object is not transparently replaceable ([basic.life]/9), and creating an object within the storage of a const complete object with automatic storage duration is undefined (/12), so `constexpr int f() { const int c = 1; new (const_cast<int*>(&c)) int(4); return 1; }` is not a core constant expression ([expr.const.core]/2's new-expression bullet) and its static_assert-declaration is ill-formed (S62)."
    behavior := "GCC 16 accepts the static_assert-declaration; Clang 21 rejects it (\"modification of object of const-qualified type 'const int' is not allowed in a constant expression\")."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-placement-new-const-member", kind := .missing, rules := ["[expr.const.core]/2", "[basic.life]/9", "[dcl.type.cv]/4"]
    standard := "A const member of a complete object that is not const is transparently replaceable by an object of its type ([basic.life]/9's second bullet), and creating that object is no modification of a const object ([dcl.type.cv]/4), so a placement new-expression into the member's storage of a local aggregate in a constexpr function, followed by a read of the member, is a core constant expression (S62; docs/UNCLEAR.md on whether the new object is const)."
    behavior := "Clang 21 rejects the static_assert-declaration (\"modification of object of const-qualified type 'const int' is not allowed in a constant expression\", at the new-expression); GCC 16 accepts it."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "constexpr-placement-new-default-init-write", kind := .missing, rules := ["[expr.const.core]/2", "[basic.life]/2", "[expr.new]/24"]
    standard := "The int a placement new-expression without a new-initializer creates is default-initialized, its lifetime begun once its vacuous initialization is complete ([basic.life]/2), so `int i = 1; new (&i) int; i = 2; return i;` in a constexpr function is a core constant expression (S62)."
    behavior := "GCC 16 rejects the static_assert-declaration (\"modification of 'i' outside its lifetime is not a constant expression\"); Clang 21 accepts it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-placement-new-const-modification", kind := .extension, rules := ["[expr.const.core]/2", "[basic.life]/9", "[basic.life]/10", "[dcl.type.cv]/4"]
    standard := "A complete object that is not const is transparently replaceable by a const object of its type ([basic.life]/9: of the same type ignoring top-level cv-qualifiers), so after `S s{1}; new (&s) const S{2};` the name `s` refers to the new const object (/10) and `s.v = 3` modifies a const object, undefined behavior ([dcl.type.cv]/4), which a core constant expression does not evaluate (S62)."
    behavior := "Clang 21 and GCC 16 accept the static_assert-declaration, the modification evaluated."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-placement-new-base-subobject", kind := .extension, rules := ["[expr.const.core]/2", "[intro.object]/2", "[intro.object]/7", "[basic.life]/9"]
    standard := "A base class subobject is potentially-overlapping ([intro.object]/7), so an object created in its storage is no subobject of the derived object ([intro.object]/2) and the base class subobject is not transparently replaceable by it ([basic.life]/9): the placement new-expression is not a core constant expression ([expr.const.core]/2's new-expression bullet), and its static_assert-declaration is ill-formed (S62). So for an empty base class subobject, of zero size (probe 2, S74)."
    behavior := "Clang 21 and GCC 16 accept the static_assert-declaration, reading the new object's value through the derived object (probe 2: calling a member function of the empty base class subobject after it)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-placement-new-member-under-construction", kind := .extension, rules := ["[expr.const.core]/2", "[intro.object]/2", "[basic.life]/2", "[basic.life]/9"]
    standard := "In a constructor's body the lifetime of the object under construction has not begun ([basic.life]/2), so an object created in the storage of its member is a complete object, not the member's corresponding direct subobject ([intro.object]/2): the member is not transparently replaceable by it ([basic.life]/9) and the placement new-expression is not a core constant expression ([expr.const.core]/2) (S62; docs/UNCLEAR.md: candidate Core issue)."
    behavior := "Clang 21 and GCC 16 accept the static_assert-declaration, treating the new object as the member."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "delete-void-pointer", kind := .extension, rules := ["[expr.delete]/1"]
    standard := "The operand of a delete-expression shall be a prvalue of pointer to object type, and void is no object type ([basic.types.general]/8), so `delete (void*)p` is ill-formed (S63), and so is `delete[] (void*)p` (S64, probe 2)."
    behavior := "GCC 16 accepts both with a warning (\"deleting 'void*' is undefined\") and the binary frees the storage; Clang 21 rejects it (\"cannot delete pointer to incomplete type 'void'\")."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "delete-array-operand", kind := .missing, rules := ["[expr.delete]/1", "[basic.lval]/6"]
    standard := "The operand of a delete-expression shall be a prvalue of pointer to object type, and a glvalue operand of an operator that requires a prvalue is converted by the array-to-pointer conversion ([basic.lval]/6), so `int a[2]; delete a;` is well-formed: its evaluation has undefined behavior ([expr.delete]/2), no non-array new-expression having created the first element (S63; tests/run/ub-delete-array-operand.cpp)."
    behavior := "Clang 21 rejects it (\"cannot delete expression of type 'int[2]'\"); GCC 16 accepts it, and its binary aborts in free()."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "constexpr-implicit-virtual-destructor", kind := .missing, rules := ["[class.dtor]/9", "[dcl.fct.def.default]/5", "[basic.def.odr]/8", "[expr.const.core]/2"]
    standard := "The implicitly declared destructor of a class `D` derived from a class whose destructor is a constexpr virtual destructor is virtual, so odr-used ([basic.def.odr]/8: a virtual member function that is not pure), so implicitly defined ([dcl.fct.def.default]/5), and constexpr ([class.dtor]/9: a defaulted destructor is a constexpr destructor); a delete-expression through `B*` within a constant evaluation invokes it and is a core constant expression ([expr.const.core]/2): `static_assert(f() == 1);` is well-formed (probe 1), also for a `D` with new-extended alignment, whose deallocation function has a std::align_val_t parameter (probe 2; S78)."
    behavior := "Clang 21 rejects both static_assert-declarations (its note: \"undefined function '~D' cannot be used in a constant expression\"); GCC 16 accepts them."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "constexpr-delete-null-pointer", kind := .extension, rules := ["[expr.const.core]/2", "[expr.delete]/6"]
    standard := "[expr.const.core]/2 excludes \"a delete-expression, unless it deallocates a region of storage allocated within the evaluation of E\"; a delete-expression whose operand is the null pointer value deallocates no region of storage ([expr.delete]/6, [basic.stc.dynamic.deallocation]/4), so by the letter `constexpr int f() { int* p = nullptr; delete p; return 1; }` makes `static_assert(f() == 1);` ill-formed (S63; MODEL.md 9.2 [I], docs/UNCLEAR.md: candidate Core issue)."
    behavior := "Clang 21 and GCC 16 accept the static_assert-declaration."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-dynamic-cast-same-class-outside-lifetime", kind := .extension, rules := ["[expr.const.core]/2", "[expr.dynamic.cast]/7", "[basic.life]/7", "[basic.life]/8"]
    standard := "A dynamic_cast whose result is the operand or its implicit conversion ([expr.dynamic.cast]/3, /4: to the operand's own class or a base class) still has undefined behavior where the operand points to or refers to an object outside its lifetime ([expr.dynamic.cast]/7, [basic.life]/7, /8: \"used as the operand of a dynamic_cast\"; MODEL.md 9.1's S75 [I], docs/UNCLEAR.md), so it is not part of a core constant expression: after an explicit destructor call within the evaluation (probe 1), after a delete-expression (probe 2), to a reference to a base class after an explicit destructor call (probe 3) (S75)."
    behavior := "Clang 21 and GCC 16 accept the static_assert-declarations (they evaluate such a cast as its operand)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-while-condition-variable-destruction", kind := .missing, rules := ["[stmt.while]/2", "[stmt.dcl]/2", "[class.temporary]/6", "[expr.const.core]/2"]
    standard := "The variable a while statement's condition declares is destroyed and created with each iteration of the loop, also for the condition that yields false ([stmt.while]/2 and its note: the constructor and destructor \"are each called twice, once for the condition that succeeds and once for the condition that fails\"); in `constexpr int f(int n) { int c = 0; while (const int& k = D{n--, &c}.v) {} return c; }`, with a constexpr destructor of `D` incrementing `*c`, the temporary the reference extends is destroyed with it each iteration, so `static_assert(f(3) == 4);` holds (probe 1; S79)."
    behavior := "Clang 21 rejects the static_assert-declaration (its constant evaluator gives 3: it omits the destruction after the condition that yields false; its binary and a for statement's condition give 4, also with a class variable converted by a conversion function); GCC 16 accepts it."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "alignas-type-appertainment", kind := .extension, rules := ["[dcl.spec.general]/1", "[dcl.ptr]/1", "[dcl.array]/3", "[dcl.align]/1"]
    standard := "An attribute-specifier-seq after a decl-specifier-seq appertains to the type it determines ([dcl.spec.general]/1), one after a ptr-operator to the pointer type ([dcl.ptr]/1), one after an array declarator's `]` to the array type ([dcl.array]/3), and an alignment-specifier may be applied only to a variable, a class data member that is not a bit-field, or a class ([dcl.align]/1): `int alignas(8) x;` (probe 1), `struct S { int v; } alignas(8) s;` (probe 2), `int* alignas(8) p;` (probe 3) and `int a[2] alignas(8);` (probe 4) are ill-formed (S77), and so is a condition-declaration's `while (int alignas(8) i = 0)` (probe 5; S79)."
    behavior := "GCC 16 accepts them with a warning (-Wattributes, or none for probes 1 and 2), applying the alignment to the variable; Clang 21 rejects them."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "alignas-entity-not-allowed", kind := .extension, rules := ["[dcl.align]/1", "[dcl.fct.def.general]/1", "[dcl.typedef]/2", "[dcl.enum]/1", "[class.bit]/1"]
    standard := "An alignment-specifier shall not be applied to a function (probe 1, a definition; probe 8, a member function), a typedef-name (probe 2, `alignas(8) typedef int T;`; probe 3, the alias-declaration `using T alignas(8) = int;`), an enumeration (probe 4, `enum alignas(8) E { a };`), a bit-field (probe 5, at the start of the member-declaration; probe 6, after its identifier) or the variable of an exception-declaration (probe 7) ([dcl.align]/1, which lists what it may be applied to) (S77)."
    behavior := "GCC 16 accepts them with a warning (-Wattributes, -Wpedantic for the exception-declaration); Clang 21 rejects them."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "alignas-redeclaration", kind := .extension, rules := ["[dcl.align]/6"]
    standard := "If the defining declaration of an entity has an alignment-specifier, a non-defining declaration specifies an equivalent alignment or has none, and if any declaration has one, every defining declaration specifies an equivalent alignment ([dcl.align]/6): `struct alignas(16) S;` after `struct alignas(8) S { ... };` (probe 1), `struct S { ... };` after `struct alignas(8) S;` (probe 2), the definition of a static data member declared `alignas(16)` in its class without an alignment-specifier (probe 3) or with `alignas(32)` (probe 4), the definition of a const one initialized in its class without the alignment-specifier its declaration there has (probe 5), and a redeclaration with `alignas(16)` of a constexpr one declared `alignas(8)` in its class, its definition (probe 6, [depr.static.constexpr]) are ill-formed, within one translation unit diagnosable (S77); so are a member class declared `alignas(8)` and defined in its class with `alignas(16)` (probe 7) and one declared `alignas(16)` and defined outside it without an alignment-specifier (probe 8; S79)."
    behavior := "GCC 16 accepts them without a diagnostic (the alignment of probes 1 and 2 is the definition's); Clang 21 rejects them."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "member-class-redeclaration", kind := .extension, rules := ["[class.mem.general]/8"]
    standard := "A member shall not be declared twice in the member-specification, except that a nested class can be declared and then later defined ([class.mem.general]/8): `struct T { struct U { char c; }; struct U; };` (probe 1, a declaration after the definition) and `struct T { struct U; struct U; struct U { char c; }; };` (probe 2, two declarations before it) are ill-formed (S79; before S79 kijun accepted both)."
    behavior := "GCC 16 accepts both without a diagnostic; Clang 21 accepts them with a warning (\"class member cannot be redeclared\", -Wredeclared-class-member), an error only under -pedantic-errors."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "alignas-elaborated-type-specifier", kind := .extension, rules := ["[dcl.type.elab]/3"]
    standard := "An elaborated-type-specifier other than the sole constituent `class-key attribute-specifier-seq identifier ;` shall not have an attribute-specifier-seq ([dcl.type.elab]/3): `struct alignas(8) S* p;` is ill-formed (S77)."
    behavior := "GCC 16 accepts it without a diagnostic; Clang 21 rejects it (\"an attribute list cannot appear here\")."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "alignas-without-declarator", kind := .extension, rules := ["[dcl.pre]/1", "[dcl.pre]/4"]
    standard := "A simple-declaration begins with an attribute-specifier-seq only with an init-declarator-list ([dcl.pre]/1: `attribute-specifier-seq decl-specifier-seq init-declarator-list ;`), whose entities it appertains to (/4): `alignas(8) struct S { int v; };` is ill-formed (S77)."
    behavior := "GCC 16 accepts it without a diagnostic (applying the alignment to nothing); Clang 21 rejects it (\"misplaced attributes; expected attributes here\")."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "alignas-less-strict", kind := .extension, rules := ["[dcl.align]/5"]
    standard := "The combined effect of the alignment-specifiers of a declaration shall not specify an alignment less strict than the entity would have without them ([dcl.align]/5): `alignas(1) int x;` (probe 1), the member `alignas(1) int v;` (probe 2) and /5's example `struct alignas(1) U { S s; };` with `struct alignas(8) S {};` (probe 3) are ill-formed (S77), and so is the condition-declaration `if (alignas(1) int i = 1)` (probe 4; S79)."
    behavior := "GCC 16 accepts them without a diagnostic (keeping the stricter alignment); Clang 21 rejects them."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "alignas-member-without-declarator", kind := .extension, rules := ["[class.mem.general]/18"]
    standard := "The attribute-specifier-seq of a member-declaration shall not appear if its member-declarator-list is omitted ([class.mem.general]/18): `alignas(8) struct S { int v; };` in a class (probe 1) and the anonymous union member `alignas(8) union { char c; };` (probe 2) are ill-formed (S77)."
    behavior := "Clang 21 and GCC 16 accept them without a diagnostic (Clang aligns the anonymous union member)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "alignas-class-head-strictest", kind := .nonconforming, rules := ["[dcl.align]/4"]
    standard := "The alignment requirement of an entity is the strictest nonzero alignment its alignment-specifiers specify ([dcl.align]/4): `struct alignas(16) alignas(4) S { char c; };` has alignment 16 (S77)."
    behavior := "GCC 16 takes the last alignment-specifier of a class-head (alignof(S) is 4, and 8 for `alignas(4) alignas(16) alignas(8)`), the strictest for variables and members; Clang 21 gives 16."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "alignas-function-type-expression", kind := .missing, rules := ["[dcl.attr.grammar]/1", "[dcl.name]/1", "[dcl.ambig.res]/2", "[dcl.align]/4"]
    standard := "In `alignas ( nofun-type-id )` and `alignas ( constant-expression )` ([dcl.attr.grammar]/1), `int()` is no nofun-type-id ([dcl.name]/1: a noptr-nofun-declarator's parameters-and-qualifiers follow a noptr-nofun-declarator), so `alignas(int())` is the constant-expression `int()`, a value-initialized int of value 0, which has no effect ([dcl.align]/4): `struct alignas(int()) S { char c; };` has alignment 1 (S77, as S47's `sizeof-function-type`)."
    behavior := "Clang 21 takes `int()` for the type-id of a function type and rejects the program (\"invalid application of 'alignas' to a function type\"); GCC 16 takes it for that type-id too, with a warning (-Wpedantic), giving alignment 1, as the draft's value does."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "constexpr-delete-base-non-virtual", kind := .extension, rules := ["[expr.const.core]/2", "[expr.delete]/3"]
    standard := "A single-object delete expression whose operand points to a base class subobject of the object a new-expression created, whose class has no virtual destructor, has undefined behavior ([expr.delete]/3), so it is not part of a core constant expression (S63)."
    behavior := "GCC 16 accepts the static_assert-declaration; Clang 21 rejects it (its note: \"delete of object with dynamic type 'D' through pointer to base class type 'B' with non-virtual destructor\")."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-automatic-reference", kind := .missing, rules := ["[expr.const.init]/2", "[expr.const.init]/3", "[expr.const.init]/4", "[dcl.constexpr]/6"]
    standard := "An object with automatic storage duration is constexpr-referenceable from a point in the same function (the smallest enclosing scopes that are not block scopes are one function parameter scope), so a constexpr variable at block scope with automatic storage duration may hold its address or refer to it: `constexpr int& ar = x;` ([dcl.constexpr]/6's example, probe 1), `constexpr int* p = &x;` (probe 2), a constexpr reference bound to a temporary whose lifetime is extended to it (probe 3), and a constexpr aggregate whose reference member binds such a temporary (probe 4, S44) are well-formed (P2686R5); so are constexpr pointers to such an object's base class subobject (probe 5), by pointer arithmetic (probe 6) and by dynamic_cast (probe 7), which the subset called ill-formed before S50; and (S54) a constexpr pointer and a constexpr reference from calls of constexpr functions passed the object (probes 8, 9), and a constexpr reference bound to the temporary a call materializes (probe 10)."
    behavior := "Clang and GCC reject them: the initializer is not a constant expression."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "duplicate-constexpr-specifier", kind := .extension, rules := ["[dcl.spec.general]/2"]
    standard := "At most one of constexpr, consteval and constinit appears in a decl-specifier-seq: `constexpr constexpr int x = 1;` (probe 1), the member-declaration `static constexpr constexpr int n = 1;` (probe 2) and `constexpr S constexpr s{1};`, one before and one after a type name (probe 3), are ill-formed, and so are `constexpr constexpr int f() { return 1; }` (probe 4) and the constructor `constexpr constexpr S() {}` (probe 5)."
    behavior := "Clang accepts them with a warning (-Wduplicate-decl-specifier); GCC rejects them."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "duplicate-inline-specifier", kind := .extension, rules := ["[dcl.spec.general]/2"]
    standard := "At most one inline appears in a decl-specifier-seq: `inline inline int v = 1;` (probe 1) and the member-declaration `static inline inline int n = 5;` (probe 2) are ill-formed."
    behavior := "Clang accepts them with a warning (-Wduplicate-decl-specifier); GCC rejects them."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "inline-after-definition", kind := .extension, rules := ["[dcl.inline]/4"]
    standard := "If a definition of a function is reachable at the point of its first declaration as inline, the program is ill-formed: `int g() { return 4; } inline int g();`, and `extern \"C\" inline int f();` after `extern \"C\" int f() { return 1; }` (probe 2)."
    behavior := "GCC accepts it without a diagnostic; Clang rejects it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "inline-block-function", kind := .extension, rules := ["[dcl.inline]/1"]
    standard := "The inline specifier shall not appear on a block scope declaration: `inline int f();` in a function body is ill-formed."
    behavior := "GCC accepts the block-scope function declaration without a diagnostic; Clang rejects it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-enum-out-of-range", kind := .extension, rules := ["[expr.const.core]/2", "[expr.static.cast]/8", "[dcl.constexpr]/6"]
    standard := "Converting 5 to an enumeration without a fixed underlying type whose values are 0 and 1 has undefined behavior, so it is not a core constant expression and `constexpr E e = static_cast<E>(5);` is ill-formed."
    behavior := "GCC accepts it; Clang rejects it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-polymorphic-value-initialization", kind := .missing, rules := ["[dcl.constexpr]/6", "[basic.types.general]/9", "[class.default.ctor]/4"]
    standard := "A polymorphic class with no user-provided constructor has an implicitly defined default constructor, which is constexpr, so it is a literal type and `constexpr B b{};` (value-initialization) is a constant initialization."
    behavior := "GCC rejects it (the virtual table pointer is not a constant expression); Clang accepts it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-value-initialization-dmi", kind := .missing, rules := ["[dcl.constexpr]/6", "[dcl.init.general]/9"]
    standard := "Value-initialization of an aggregate with a default member initializer by `S()` or `S{}` is a constant expression: `constexpr S s = S();` and `constexpr S t = S{};` are well-formed (probe 1), and so is `S().v` read in a static_assert, a class temporary created within the evaluation (probe 2, S48)."
    behavior := "GCC 16 rejects them, calling the variable incompletely initialized, and the static_assert's condition non-constant; Clang accepts them."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-value-initialization-user-member", kind := .missing, rules := ["[dcl.constexpr]/6", "[dcl.init.general]/9", "[class.default.ctor]/4"]
    standard := "Value-initialization `T()` of an aggregate `T { S s; int k; }` whose member's class has a user-provided constexpr default constructor zero-initializes the object and then default-initializes it by its implicitly defined default constructor, which is constexpr: `constexpr T t = T();` is well-formed, `t.k` zero (probe 1, S85)."
    behavior := "GCC 16 rejects it (\"'T{S{2}}' is not a constant expression\", \"because it refers to an incompletely initialized variable\"); Clang accepts it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "union-bit-field-narrowing", kind := .missing, rules := ["[dcl.init.list]/7.4", "[dcl.init.aggr]/4", "[class.bit]/4"]
    standard := "The list-initialization of a union's bit-field member `unsigned b : 3` from the constant `9` converts an `int` to `unsigned int`, the bit-field's type; the source is a constant expression whose value fits into the target type, so it is not narrowing, and the bit-field's value is implementation-defined ([dcl.init.general]/15.9): `union U { unsigned b : 3; int i; }; U u{9};` (probe 1) and `union V { int i; unsigned b : 3; }; V v{.b = 9};` (probe 2) are well-formed (S49)."
    behavior := "GCC 16 rejects both, calling the conversion from `int` to `unsigned char:3` narrowing (it does not for the same member of a class that is not a union); Clang accepts them, the bit-field holding 1."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "deleted-definition-not-first-declaration", kind := .extension, rules := ["[dcl.fct.def.delete]/4", "[class.mem.general]/9"]
    standard := "A deleted definition of a function shall be its first declaration; a member function's first declaration is in its class, so a deleted definition outside it is ill-formed: /4's example `sometype::sometype() = delete;` (probe 1), `void S::f() = delete;` (2), `S::~S() = delete;` (3), `S& S::operator=(const S&) = delete;` (4); so are `void f(); void f() = delete;` (5) and `namespace N { void f(); } void N::f() = delete;` (6) (S86)."
    behavior := "GCC 16 accepts them all; Clang rejects them (\"deleted definition must be first declaration\")."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "deleted-definition-block-scope", kind := .extension, rules := ["[dcl.fct.def.general]/2", "[dcl.fct.def.delete]/1"]
    standard := "A function shall be defined only in namespace or class scope, and a deleted definition is a function definition: `void g() = delete;` in a block is ill-formed (S86)."
    behavior := "GCC 16 accepts it; Clang rejects it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "defaulted-assignment-rvalue-ref-qualifier", kind := .extension, rules := ["[dcl.fct.def.default]/2"]
    standard := "An explicitly defaulted special member function differs from the implicitly declared one only as /2 lists; an assignment operator may have the `&` ref-qualifier, not `&&`: `S& operator=(const S&) && = default;` is ill-formed, in its class (probe 1) and defaulted after its first declaration (probe 2; S89)."
    behavior := "Clang 21 and GCC 16 accept both without a diagnostic."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "defaulted-move-const-parameter", kind := .extension, rules := ["[dcl.fct.def.default]/2", "[class.copy.ctor]/9", "[class.copy.assign]/5"]
    standard := "An explicitly defaulted special member function differs from the implicitly declared one only as /2 lists; none of its differences is a move constructor's or move assignment operator's `const X&&` parameter, so `S(const S&&) = default;` (probes 1 and 2, used and unused) and `S& operator=(const S&&) = default;` (probe 3) in the class are ill-formed (S91)."
    behavior := "Clang 21 and GCC 16 accept all three in the class without a diagnostic and treat the function as defined as deleted (probes 1 and 3 run, the copy constructor or copy assignment operator selected); both reject the move constructor defaulted after its first declaration (tests/run/ill-move-ctor-defaulted-outside-const.cpp)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "unevaluated-string-numeric-escape", kind := .extension, rules := ["[lex.string.uneval]/2", "[dcl.pre]/12"]
    standard := "An unevaluated-string that contains a numeric-escape-sequence or a conditional-escape-sequence is ill-formed; a static_assert-message that is a string-literal without an encoding-prefix is one: `static_assert(true, \"\\x41\");` (probe 1) and `static_assert(true, \"\\101\");` (probe 2) are ill-formed; so is the unevaluated-string of a deleted-function-body ([dcl.fct.def.general]/1), `S() = delete(\"\\x41\");` (probe 3, S86)."
    behavior := "GCC 16 accepts them; Clang rejects them."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "static-assert-message-not-constant", kind := .missing, rules := ["[dcl.pre]/12", "[dcl.pre]/13"]
    standard := "If the condition of a static_assert-declaration is true, the static_assert-message is an unevaluated operand; an expression `M` is required only to make `M.size()` and `M.data()` implicitly convertible to std::size_t and pointer to const char, so a class whose size and data are not constexpr is a valid message there."
    behavior := "Clang 21 rejects the declaration: the message is not a constant expression (-Winvalid-static-assert-message, an error by default); GCC accepts it."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "address-past-the-end-subscript-constant", kind := .extension, rules := ["[expr.unary.op]/1", "[expr.sub]/2", "[expr.const.core]/2"]
    standard := "`a[3]` for an array of three elements is `*(a + 3)`, an indirection through a pointer that points to no object, which has undefined behavior; so `&a[3]` (probe 1) and `&*(a + 3)` (probe 2) are not constant expressions and cannot initialize a constexpr variable."
    behavior := "Clang and GCC accept both, as the pointer past the end of the array."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-pointer-arithmetic-out-of-bounds", kind := .extension, rules := ["[expr.add]/4", "[expr.const.core]/2"]
    standard := "Pointer arithmetic that leaves an array object (`a + 4` and `a - 1` for `int a[3]`, probes 1 and 2), or the single-element array an object that is not an array element belongs to (`&g + 2`, probe 3), has undefined behavior and is not a constant expression."
    behavior := "GCC 16 accepts them in the initializer of a constexpr variable; Clang rejects them."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-pointer-base-subobject-order", kind := .extension, rules := ["[expr.rel]/4", "[expr.rel]/5", "[expr.const.core]/2"]
    standard := "Pointers to members of two base class subobjects (probe 1), or to a member of a base class subobject and a member of the derived class (probe 2), point to subobjects that are not non-static data members of one object, so neither is required to compare greater: the result of `<` is unspecified, not a constant expression; also through constexpr pointers converted to the two base classes (probe 3; S46)."
    behavior := "GCC 16 evaluates them by the layout and accepts the static_assert-declarations; Clang rejects them."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-reference-class-temporary", kind := .missing, rules := ["[expr.const.init]/8", "[expr.const.init]/9"]
    standard := "A temporary object of const-qualified literal type whose lifetime is extended to that of a variable usable in constant expressions is potentially usable in constant expressions: the members of the class temporary a constexpr reference (probe 1) or a reference initialized by a constant expression (probe 2) binds to are read in constant expressions; so are a class temporary a constexpr aggregate's reference member binds (probe 3), the temporary a reference member of an extended aggregate temporary binds ([class.temporary]/6's second note, probe 4; S44), the D temporary a constexpr reference through a static_cast to a reference to D extends (the cast bullet of [class.temporary]/6, [expr.static.cast]/2, probe 5; S46), a class temporary a constexpr reference binds, initialized by aggregate initialization with a call of a constexpr function, folded (probe 6; S54), and one initialized by a call returning an object of class type, folded (probe 7; S55)."
    behavior := "GCC 16 rejects the reads: the value of the temporary is not usable in a constant expression (it accepts a temporary of scalar type); Clang accepts them."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "c-linkage-inline-namespace-definition", kind := .nonconforming, rules := ["[dcl.link]/7", "[dcl.inline]/2", "[basic.def.odr]/13"]
    standard := "Two declarations of a function with C language linkage with the same name in different namespaces declare one function, so `namespace N { extern \"C\" inline int m() { return 6; } }` defines the inline function that `extern \"C\" int m();` declares at global scope, and a call through that declaration calls it."
    behavior := "GCC 16 does not emit the inline definition and the program fails to link (undefined reference to m); Clang runs it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "const-object-trivial-assignment-constant", kind := .extension, rules := ["[dcl.type.cv]/4", "[class.copy.assign]/12", "[expr.const.core]/2"]
    standard := "Any attempt to modify a const object during its lifetime is undefined; a trivial copy assignment operator called on `const_cast<S&>(s)` for a const object `s` modifies it, so a constant expression that evaluates it is not one."
    behavior := "GCC 16 accepts the static_assert of such a constexpr function, though it diagnoses the modification by a member assignment; Clang rejects it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "const-aggregate-initialization-modification-constant", kind := .missing, rules := ["[dcl.type.cv]/4", "[basic.life]/2", "[dcl.init.aggr]/7"]
    standard := "[I] (MODEL.md 9.1) The lifetime of a const aggregate begins when its initialization is complete, so a member modified through `const_cast<S&>(s)` during the aggregate initialization of a later member is not a modification of a const object during its lifetime, and a constant expression may do it."
    behavior := "GCC 16 rejects the constant expression (\"modifying a const object\"); Clang accepts it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "functional-braced-reference-temporary", kind := .nonconforming, rules := ["[expr.type.conv]/2", "[dcl.init.list]/3.9", "[dcl.init.ref]/5"]
    standard := "Functional notation to a reference type with a braced-init-list direct-initializes an invented reference from it: with one element whose type the referenced type is reference-related to, the reference is initialized from that element and binds directly to an lvalue, so `CR{i}` for `typedef const int& CR;` refers to `i` (probe 1) and `R{i}` for `typedef int& R;` is well-formed and refers to `i` (probe 2)."
    behavior := "GCC 16 binds a temporary holding the value of `i` (probe 1) and rejects probe 2 (\"cannot bind non-const lvalue reference ... to an rvalue\"); for a variable `const int& r{i};` it binds directly. Clang binds directly."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "dynamic-cast-lifetime-extension", kind := .nonconforming, rules := ["[class.temporary]/6", "[expr.dynamic.cast]/3", "[expr.dynamic.cast]/9"]
    standard := "A dynamic_cast converting, without a user-defined conversion, a glvalue operand that is a temporary expression to a glvalue that refers to a subobject of its object (probe 1, to a base class) or to its complete object (probe 2, to a derived class) extends the temporary's lifetime to the reference's."
    behavior := "GCC 16 destroys the temporary at the end of the full-expression, leaving the reference dangling; Clang extends it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "cstyle-cast-reference-temporary", kind := .missing, rules := ["[expr.cast]/4", "[expr.static.cast]/5", "[expr.const.cast]/4"]
    standard := "[I] By the letter of [expr.cast]/4, `(int&)1` is neither a const_cast (/4 converts an lvalue) nor a static_cast (`int& t(1);` is ill-formed) but a static_cast to `const int&`, the only intermediate type that works, followed by a const_cast: well-formed, an lvalue referring to a const temporary. CWG 2878 (open) questions that model for C-style casts to reference types, so the reference stops (MODEL.md 14)."
    behavior := "Clang 21 and GCC 16 reject it (\"C-style cast from rvalue to reference type\", \"invalid cast of a prvalue expression\")."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "meminit-aggregate-prvalue-reference-temporary", kind := .extension, rules := ["[class.base.init]/8", "[class.temporary]/6"]
    standard := "[I] (MODEL.md 14, S44) A mem-initializer `t(T{M{1}})` whose aggregate prvalue initializes the member binds the member's reference member to a temporary expression: ill-formed."
    behavior := "Clang and GCC accept it; the member dangles once the constructor's full-expression ends."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "dmi-aggregate-reference-temporary", kind := .extension, rules := ["[class.base.init]/13", "[class.temporary]/6", "[dcl.init.aggr]/6"]
    standard := "[I] (MODEL.md 14, S44) A default member initializer `T t{M{1}};` binds the member's own reference member to a temporary expression, ill-formed where it is used (probe 1, default-initialization); and aggregate initialization uses the default member initializer of a reference member that binds a temporary (probe 2)."
    behavior := "Clang and GCC accept both; the member dangles."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "return-reference-member-temporary-prvalue", kind := .extension, rules := ["[stmt.return]/6", "[intro.object]/12"]
    standard := "A return statement whose operand, an aggregate prvalue (probe 1) or a prvalue conditional's operand (probe 2), binds a constituent reference of the returned object to a temporary expression is ill-formed (S44)."
    behavior := "Clang and GCC accept it, without a diagnostic by default; the member dangles."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "exception-object-reference-member-temporary", kind := .nonconforming, rules := ["[class.temporary]/6", "[except.throw]/4", "[except.handle]/15"]
    standard := "The temporary a reference member of the exception object binds (`throw T0{M{1}};`) persists for the exception object's lifetime, to its last point of potential destruction ([except.throw]/4): the handler sees it alive, by a reference (probe 1), a copy whose member refers to it (probe 2), `...` (probe 3), after a rethrow (probe 4), and through a member aggregate and a base class (probe 5) (S45)."
    behavior := "Clang 21 and GCC 16 destroy the temporary at the end of the throw-expression's full-expression, before the handler; the member dangles in it. With no handler (std::terminate, the exception object never destroyed), GCC also destroys it first and Clang not (MODEL.md 14; a probe sees exit statuses only)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "parameter-reference-member-temporary-order", kind := .nonconforming, rules := ["[class.temporary]/6", "[class.temporary]/11", "[expr.call]/7"]
    standard := "The temporary a by-value parameter's reference member binds persists for the parameter's lifetime and is destroyed with it, at the end of the full-expression (the policy, `ParamEnd.itanium`), so before a temporary created after it within the parameter's initialization (`f(T2{M{1}, X{2}.v})`), which by /11 is destroyed after the parameter; for a parameter's class with a trivial destructor (probe 1) or not (probe 2) (S45)."
    behavior := "Clang 21 and GCC 16 destroy it as a temporary of the full-expression, after the later temporary."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-parameter-destruction-point", kind := .nonconforming, rules := ["[dcl.constexpr]/4", "[expr.call]/7", "[expr.const.core]/2"]
    standard := "An invocation of a constexpr function produces the result of an equivalent non-constexpr invocation ([dcl.constexpr]/4), so in a constant evaluation a by-value parameter of a class with a destructor that is not trivial is destroyed where the implementation destroys it at run time ([expr.call]/7, implementation-defined; the policy's `itanium`, as Clang's and GCC's binaries: at the end of the full-expression containing the call), and a constant expression observing the order gives the run-time value (S55)."
    behavior := "Clang 21's constant evaluator destroys the parameter when the function exits (213 for 231), while its binaries destroy it at the end of the full-expression (231 for the same function called at run time); GCC 16 gives 231 in both."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "constexpr-virtual-base-conversion-through-subobject", kind := .missing, rules := ["[conv.ptr]/3", "[expr.const.core]/2", "[expr.const.core]/9"]
    standard := "A conversion to a virtual base class is no bullet of [expr.const.core]/2, and an object whose lifetime did not begin within the evaluation is within its lifetime throughout it (/9), so a constexpr pointer to the B subobject of a static object converted to B's virtual base class is a core constant expression: the A subobject of the most derived object (probe 1), the same from either base class subobject (probe 2; S46)."
    behavior := "GCC 16 rejects the conversion of a pointer to a base class subobject (\"the value of 'd' is not usable in a constant expression\"), though it accepts `constexpr A* p = &d;`; Clang accepts both."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-downcast-wrong-object", kind := .extension, rules := ["[expr.static.cast]/10", "[expr.const.core]/2"]
    standard := "A static_cast of a pointer to a B that is not a base class subobject of an object of type D to `D*` has undefined behavior, so the initializer of a constexpr variable that evaluates it is not a constant expression: a complete object of type B (probe 1), the B subobject of an object of another class derived from B (probe 2; S46)."
    behavior := "GCC 16 accepts both constexpr variables; Clang rejects them."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-base-conversion-past-the-end", kind := .extension, rules := ["[conv.ptr]/3", "[defns.undefined]", "[expr.static.cast]/10", "[expr.const.core]/2"]
    standard := "[conv.ptr]/3 gives a result only for a pointer to an object of the derived class, so a pointer past the end of an object converted to a pointer to a base class has undefined behavior (probe 1), and so has the downcast of a pointer past the end of a base class subobject, which points to no B (probe 2): not constant expressions (S46)."
    behavior := "GCC 16 accepts both constexpr variables; Clang rejects them."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-dynamic-cast-pointer-static-object", kind := .extension, rules := ["[expr.dynamic.cast]/8", "[expr.const.core]/2", "[expr.const.core]/9"]
    standard := "[I] (MODEL.md 9.2, S50) /9 makes the dynamic type of a static object `d` not usable in constant expressions constexpr-unknown, and the subset reads /2's bullet on \"a dynamic_cast ... on a glvalue that refers to an object whose dynamic type is constexpr-unknown\" as covering a pointer operand too, so `dynamic_cast<void*>(&d)` is not a core constant expression and the constexpr variable it initializes is ill-formed (candidate Core issue: the bullet says \"on a glvalue\", and no other bullet applies to `&d`); the reference stops on it."
    behavior := "GCC 16 accepts the constexpr variable; Clang rejects it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "dynamic-cast-pointer-static-object-order", kind := .nonconforming, rules := ["[expr.dynamic.cast]/8", "[expr.const.core]/2", "[expr.const.core]/9", "[basic.start.static]/2"]
    standard := "[I] (MODEL.md 9.2, S50) As `constexpr-dynamic-cast-pointer-static-object`: `void* v = dynamic_cast<void*>(&d);` at namespace scope for a static object `d` not usable in constant expressions is not a constant expression, so `v` is initialized dynamically, after an earlier dynamic initialization read it (candidate Core issue)."
    behavior := "GCC 16 initializes `v` statically (the earlier initialization reads `&d`); Clang initializes it dynamically."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "typeid-constexpr-unknown-variable", kind := .extension, rules := ["[expr.const.core]/2", "[expr.const.core]/9", "[expr.typeid]/4", "[basic.start.static]/2"]
    standard := "/9 makes the dynamic type of a variable not usable in constant expressions constexpr-unknown, and /2 excludes \"a ... typeid expression on a glvalue that refers to an object whose dynamic type is constexpr-unknown\": `typeid(d)` for such a `D d;` is not a constant expression, so a constexpr reference it initializes is ill-formed (probe 1), so is a static_assert-declaration with `typeid(h.d)` (probe 2), and `const std::type_info* p = &typeid(d);` at namespace scope is initialized dynamically (probe 3; S50). Candidate Core issue: /9's example accepts `typeid(dc)` for an `extern Swim dc;` (\"OK, can only be typeid(Swim)\"), against the definition."
    behavior := "Clang 21 and GCC 16 follow /9's example: they accept probes 1 and 2 and initialize `p` statically."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "typeid-constexpr-unknown-variable-converted", kind := .extension, rules := ["[expr.const.core]/2", "[expr.const.core]/9", "[expr.typeid]/4"]
    standard := "As `typeid-constexpr-unknown-variable`: `typeid(static_cast<B&>(d))`, a glvalue that refers to the variable `d`, not usable in constant expressions, is not a constant expression (S50)."
    behavior := "Clang 21 accepts the constexpr reference it initializes; GCC rejects it."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "typeid-unknown-object-through-usable-reference", kind := .extension, rules := ["[expr.const.core]/2", "[expr.const.core]/9", "[expr.const.init]/7", "[expr.typeid]/4"]
    standard := "[I] (MODEL.md 9.2, S50) typeid of a glvalue that refers to an object not usable in constant expressions through a reference (probes 1, 3) or a pointer (probe 2) usable in constant expressions: the subset reads the object's dynamic type as constexpr-unknown, so the expression is not a constant expression and the reference stops on it (candidate Core issue: /9 makes constexpr-unknown the dynamic type of the objects id-expressions refer to, and says nothing of an object reached through a usable reference or pointer)."
    behavior := "Clang 21 accepts the three constexpr references; GCC rejects them."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "aggregate-reference-member-destruction-order", kind := .nonconforming, rules := ["[class.temporary]/11", "[basic.start.term]/4"]
    standard := "[I] (MODEL.md 14, S44) The temporary a block variable's reference member binds is created during the variable's initialization, and is destroyed after the variable, as for a variable with static storage duration ([basic.start.term]/4's example, where the elements of `a` are destroyed before the `BTemp` temporaries); /11's \"created\" is not defined for an object and the temporaries of its initialization (candidate Core issue)."
    behavior := "GCC 16 destroys the temporary before the block variable's destructor runs; Clang destroys it after."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "aggregate-prvalue-lifetime-extension", kind := .nonconforming, rules := ["[class.temporary]/6", "[dcl.init.general]/16.6.1", "[dcl.init.aggr]/5"]
    standard := "An aggregate prvalue that initializes a variable (`T t = T{M{1}};`, probe 1) or a member of one (`U u{T{M{1}}, 2};`, probe 2) initializes it in place, so the temporary its reference member binds persists for the variable's lifetime (S44)."
    behavior := "Clang 21 destroys the temporary at the end of the full-expression and the member dangles; it extends it only when the member's initializer is a brace-enclosed list."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "aggregate-conditional-lifetime-extension", kind := .nonconforming, rules := ["[class.temporary]/6", "[expr.cond]/7", "[expr.comma]/1"]
    standard := "The operand of a prvalue conditional that initializes a variable (probe 1), and an aggregate temporary a reference binds through a comma's right operand (probe 2, the second note), extend the temporary a reference member binds (S44)."
    behavior := "GCC 16 destroys the temporary at the end of the full-expression; Clang extends it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "aggregate-comma-prvalue-lifetime-extension", kind := .nonconforming, rules := ["[class.temporary]/6", "[expr.comma]/1", "[dcl.init.general]/16.6.1"]
    standard := "The right operand of a prvalue comma expression that initializes a variable initializes it in place (`T t = (0, T{M{1}});`), so the temporary its reference member binds persists for the variable's lifetime (S44)."
    behavior := "Clang and GCC destroy the temporary at the end of the full-expression; the member dangles."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "downcast-lifetime-extension", kind := .nonconforming, rules := ["[class.temporary]/6", "[expr.static.cast]/2"]
    standard := "A static_cast to a reference to a derived class of a temporary expression refers to the temporary's complete object, which a reference bound to the result through a further derived-to-base conversion (probe 1) or a member access (probe 2) extends (S44)."
    behavior := "GCC 16 destroys the temporary at the end of the full-expression; Clang extends it (both extend when the reference binds the cast's result directly)."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "pointer-downcast-lifetime-extension", kind := .nonconforming, rules := ["[class.temporary]/6", "[expr.static.cast]/10"]
    standard := "`*static_cast<const D*>(&x)` of a temporary expression `x` is not one of the forms of [class.temporary]/6 (`*` and `&`), so the temporary is destroyed at the end of the full-expression (S44)."
    behavior := "GCC 16 extends the temporary to the reference's lifetime; Clang destroys it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "cstyle-cast-reference-const-prvalue", kind := .missing, rules := ["[expr.cast]/4", "[expr.static.cast]/5", "[expr.const.cast]/4"]
    standard := "[I] By the letter of [expr.cast]/4, `(S&)CS{1}` for `typedef const S CS;` is a static_cast to `const S&` binding the prvalue's temporary followed by a const_cast, well-formed (CWG 2878, open, which has this form as `(B&)f()`; the reference stops, MODEL.md 14)."
    behavior := "Clang 21 rejects it (\"C-style cast from rvalue to reference type\"); GCC 16 accepts it."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "string-literal-nonunique-comparison-constant", kind := .extension, rules := ["[expr.const.core]/2", "[basic.compound]/4", "[lex.string]/9"]
    standard := "An equality operator comparing pointers to potentially non-unique objects whose values are associated with different evaluations, which can both point to the same offset within one such object, is not a core constant expression: `lit() == lit()` for `constexpr const char* lit() { return \"foo\"; }` (the draft's `b2`, probe 1) and `+\"foo\" == \"foo\"` in a body (its `b1`, probe 2; S53); and (S54, constant evaluation recording the evaluation a value is associated with) two constexpr pointers each initialized by an evaluation of `\"foo\"` (probe 3) or by a call of `lit` (probe 4), a pointer from outside the evaluation against the evaluation of `\"foo\"` in a body (probe 5), and two members of an aggregate initialized by two evaluations (probe 6)."
    behavior := "GCC 16 accepts the static_assert (true); Clang rejects it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-indirection-dangling-pointer", kind := .extension, rules := ["[basic.compound]/6", "[expr.unary.op]/1", "[expr.const.core]/2"]
    standard := "An indirection through a pointer value that is not valid in the context of the evaluation (a pointer to a local of a function whose call has ended: the duration of its region of storage has ended) has undefined behavior, so an evaluation performing it is not a core constant expression, even where the lvalue is only bound to a reference: `const int& r = *f();` in a constexpr function's body for `constexpr const int* f() { int x = 1; return &x; }` (S54; a reference's own glvalue designating such an object is no indirection, [dcl.ref]/6)."
    behavior := "Clang 21 and GCC 16 accept the static_assert (true)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "return-parameter-reference-null", kind := .nonconforming, rules := ["[expr.call]/7", "[stmt.return]/6", "[dcl.ref]/6"]
    standard := "Where the implementation-defined end of a parameter's lifetime is the end of the full-expression containing the call (the Itanium choice for a parameter of a class with a destructor that is not trivial, MODEL.md 14), the reference to the parameter that `const S& self(S s) { return s; }` returns designates it until then: `self(S{3}).v` reads 3 (S54)."
    behavior := "GCC 16 makes `return s;` return a reference to the null pointer value (its -Wreturn-local-addr transformation), so the read crashes; it destroys the parameter at the end of the full-expression all the same, and `const S& q = s; return q;` returns it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "string-literal-nonunique-subtraction-constant", kind := .extension, rules := ["[expr.add]/5", "[lex.string]/9", "[expr.const.core]/2"]
    standard := "Two evaluations of a string-literal may give two string literal objects, and the subtraction of pointers into two array objects has undefined behavior, so `\"foo\" - \"foo\"` is not a core constant expression (S54)."
    behavior := "GCC 16 accepts `static_assert(\"foo\" - \"foo\" == 0)`; Clang rejects it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "string-literal-array-comparison", kind := .extension, rules := ["[expr.eq]/1", "[expr.eq]/2"]
    standard := "The array-to-pointer conversion is performed on an operand of an equality operator only if the other is a pointer or a null pointer constant, so two string-literals (of array type) compared are not converted, and the converted operands shall have scalar type: `\"foo\" == \"foo\"` is ill-formed (S54; before, the subset converted both)."
    behavior := "GCC 16 accepts the comparison of two string-literals (it rejects two arrays of another kind, `a == b`); Clang rejects both."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "past-the-end-complete-object-comparison-constant", kind := .extension, rules := ["[expr.eq]/4", "[expr.const.core]/2"]
    standard := "The equality comparison of a pointer past the end of one complete object with a pointer representing the address of another complete object has an unspecified result ([expr.eq]/4.1), so it is not a core constant expression: `a + 2 == b` for `int a[2], b[2];` in a constexpr function's body (S53)."
    behavior := "GCC 16 accepts it (false); Clang rejects it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "new-array-invalid-length-bad-alloc", kind := .missing, rules := ["[expr.new]/8", "[new.badlength]"]
    standard := "An array new-expression whose bound's value is invalid at run time (less than zero before its conversion to std::size_t, probe 1; fewer elements than the braced-init-list provides for, probe 2) calls no allocation function and throws an exception of a type that would match a handler of type std::bad_array_new_length (S64)."
    behavior := "Clang 21's binaries (at -O0) call operator new[] with a size it saturates and throw std::bad_alloc, which a handler of type std::bad_array_new_length does not match (at -O2 the new-expression and its delete-expression are elided and nothing is thrown); GCC 16's throw std::bad_array_new_length."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "new-array-scoped-enum-bound", kind := .extension, rules := ["[expr.new]/8", "[conv.integral]/1"]
    standard := "The expression of a noptr-new-declarator is implicitly converted to std::size_t, and a scoped enumeration does not implicitly convert to an integral type, so `new int[E::a]` is ill-formed (S64)."
    behavior := "GCC 16 accepts it, allocating E::a elements; Clang 21 rejects it (\"converting 'E' to incompatible type 'unsigned long'\")."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "new-array-deleted-destructor", kind := .extension, rules := ["[expr.new]/26", "[class.dtor]/14"]
    standard := "An array new-expression creating an array of objects of class type potentially invokes the destructor ([expr.new]/26), so `new S[2]` for a class whose destructor is deleted is ill-formed (S64)."
    behavior := "GCC 16 accepts it; Clang 21 rejects it (\"attempt to use a deleted function\")."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-delete-array-base", kind := .extension, rules := ["[expr.delete]/3", "[expr.const.core]/2"]
    standard := "In an array delete expression, a dynamic type of the elements not similar to their static type makes the behavior undefined, a virtual destructor notwithstanding ([expr.delete]/3), so `B* p = new D[2]; delete[] p;` in a constant evaluation is no core constant expression (S64)."
    behavior := "GCC 16 accepts the static_assert-declaration; Clang 21 rejects it (its note: \"delete of pointer to subobject\")."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-new-array-char-runtime-bound", kind := .missing, rules := ["[expr.const.core]/2", "[expr.new]/9", "[dcl.init.aggr]/6"]
    standard := "An array new-expression of char whose bound is evaluated within a constant evaluation, with fewer initializers than elements (probe 1: `new char[n]{'a', 'b'}`; probe 2: a string-literal), creates and initializes the array, the elements without an initializer copy-initialized from an empty initializer list, so the static_assert-declarations hold (S64)."
    behavior := "GCC 16 rejects probe 1 (\"accessing value of 'char [4]' object through a 'char [2]' glvalue in a constant expression\") and stops on probe 2 with an internal compiler error (in cxx_eval_store_expression), GCC bugs; Clang 21 accepts both."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "nothrow-new-array-invalid-length-throws", kind := .missing, rules := ["[expr.new]/8", "[new.delete.array]/5"]
    standard := "An array new-expression whose bound's value is invalid at run time (less than zero, probe 1; fewer elements than the braced-init-list provides for, probe 2) and whose allocation function has a non-throwing exception specification (operator new[](std::size_t, const std::nothrow_t&)) calls no allocation function, and its value is the null pointer value: no exception (/8.2.1; S65)."
    behavior := "GCC 16's binaries throw std::bad_array_new_length (std::terminate, exit 134); Clang 21's give the null pointer value."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-nothrow-new-array-invalid-length", kind := .missing, rules := ["[expr.new]/8", "[expr.const.core]/2"]
    standard := "Within a constant evaluation, an invalid bound with a nothrow form gives the null pointer value, no exception object, so `static_assert(f(-1) == 1)` (probe 1) and the case of too many initializers (probe 2) hold (S65, MODEL.md 9.2)."
    behavior := "GCC 16 rejects both (\"non-constant condition for static assertion\": an uncaught std::bad_array_new_length); Clang 21 accepts both."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-aligned-new-delete", kind := .extension, rules := ["[expr.delete]/9", "[new.delete.single]/11", "[new.delete.array]/10", "[expr.const.core]/2"]
    standard := "A delete-expression (probe 1) or array delete expression (probe 2) of storage that operator new(std::size_t, std::align_val_t) (or its array form) returned selects a deallocation function without an alignment parameter, whose precondition fails: undefined, so the static_assert-declaration's condition is no core constant expression (S65)."
    behavior := "GCC 16 accepts both; Clang 21 rejects both (its note: \"this placement new expression is not supported in constant expressions\", for the new-expression)."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "new-array-floating-bound", kind := .missing, rules := ["[expr.new]/8", "[conv.fpint]/1"]
    standard := "The expression of a noptr-new-declarator is implicitly converted to std::size_t, from a floating-point type too: `new int[d]` with `d` 2.75 (probe 1) and `new int[2.5]` (probe 2) allocate two elements (S65)."
    behavior := "GCC 16 rejects both (\"expression in new-declarator must have integral or enumeration type\", a rule of earlier drafts); Clang 21 accepts both."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "new-array-floating-invalid-bound", kind := .missing, rules := ["[expr.new]/8", "[new.badlength]"]
    standard := "A run-time bound of a floating-point type is invalid when its value before the conversion to std::size_t is less than zero (-0.5, probe 1) or when the size of the allocated object would exceed the maximum (1e30, probe 2; S65's [I], docs/UNCLEAR.md): std::bad_array_new_length is thrown, or with a nothrow form the value is the null pointer value (probe 3)."
    behavior := "Clang 21's binaries truncate -0.5 to 0 and allocate an array of no elements (probes 1 and 3: no exception, a non-null pointer), and throw std::bad_alloc for 1e30 (probe 2); GCC 16 rejects every floating-point bound (entry new-array-floating-bound)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "new-array-floating-negative-constant", kind := .extension, rules := ["[expr.new]/8"]
    standard := "A bound that is a potentially evaluated core constant expression whose value is invalid makes the program ill-formed: -0.5, less than zero before its conversion (probe 1), and 1e30, whose allocated object would exceed the maximum size (probe 2; S65's [I])."
    behavior := "Clang 21 accepts both (probe 1 allocates no element, probe 2 throws std::bad_alloc at run time); GCC 16 rejects both (for another reason: a floating-point bound)."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "new-array-unknown-bound-value-init", kind := .missing, rules := ["[expr.new]/7"]
    standard := "`new T[]()`: `()` supplies no initial element, so n is 0 and the array has no elements (S65's [I], docs/UNCLEAR.md): `new int[]()` (probe 1), and `new S[]()` running no constructor or destructor (probe 2)."
    behavior := "Clang 21 rejects both (\"cannot determine allocated array size from initializer\"); GCC 16 accepts both with no elements."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "constexpr-placement-new-array", kind := .missing, rules := ["[expr.const.core]/2", "[basic.life]/9", "[new.delete.placement]/5"]
    standard := "An array placement new-expression whose allocation function is operator new[](std::size_t, void*) and whose placement argument points to the first element of an array object of the allocated type, transparently replaceable by the new array object, in storage whose duration began within the evaluation, is a core constant expression: into an array new-expression's array (probe 1), a local array (probe 2), a local array of a class with constexpr constructor and destructor (probe 3), and with the array delete expression of its result (probe 4; S66, docs/UNCLEAR.md on [expr.delete]/2)."
    behavior := "Clang 21 rejects all four (\"placement new would change type of storage from 'int' to 'int[2]'\"), though it accepts a placement argument that points to the array object itself (tests/run/constexpr-new-array-placement-array-pointer.cpp); GCC 16 accepts them."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "placement-new-array-invalid-length", kind := .missing, rules := ["[expr.new]/8", "[new.delete.placement]/5"]
    standard := "An array placement new-expression whose bound's value is invalid at run time (less than zero, probe 1; fewer elements than the braced-init-list provides for, probe 2) and whose allocation function is operator new[](std::size_t, void*), which has a non-throwing exception specification, calls no allocation function, and its value is the null pointer value: no exception (/8.2.1; S66)."
    behavior := "Clang 21's binaries do not check the bound: probe 1 returns the placement argument (exit 8), probe 2 writes past the array (a segmentation fault, exit 139); GCC 16's throw std::bad_array_new_length (std::terminate, exit 134)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-placement-new-array-invalid-length", kind := .missing, rules := ["[expr.new]/8", "[expr.const.core]/2"]
    standard := "Within a constant evaluation, an invalid bound with the non-allocating form operator new[](std::size_t, void*), non-throwing, gives the null pointer value, which is no exception, so `static_assert(f(-1) == 1)` holds (S66, MODEL.md 9.2)."
    behavior := "Clang 21 rejects it (\"cannot allocate array; evaluated array bound -1 is negative\"); GCC 16 rejects it (an uncaught std::bad_array_new_length)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-placement-new-array-other-bound", kind := .extension, rules := ["[expr.const.core]/2", "[basic.life]/9"]
    standard := "An array of three int is not transparently replaceable by an array of two (not of the same type), so an array placement new-expression of `int[2]` whose placement argument points to the first element of a local `int[3]` is not a core constant expression (S66)."
    behavior := "GCC 16 accepts the static_assert-declaration; Clang 21 rejects it (for every array placement new-expression, entry constexpr-placement-new-array)."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-placement-new-array-no-elements", kind := .extension, rules := ["[expr.const.core]/2", "[basic.life]/9"]
    standard := "No object is transparently replaceable by an array of no elements (none is of its type with storage the new object exactly overlays), so the placement argument of `new (buf) int[0]` points to the first element of no such object and the new-expression is not a core constant expression (S66, docs/UNCLEAR.md)."
    behavior := "Clang 21 and GCC 16 accept the static_assert-declaration (the result equal to the placement argument, the old elements' values kept)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-placement-new-first-member", kind := .extension, rules := ["[expr.const.core]/2", "[basic.life]/9"]
    standard := "A placement argument `&p` for a local `struct P { int a; int b; } p` points to `p`, which is not transparently replaceable by an `int` (not of its type), so `new (&p) int(5)` is not a core constant expression, though at run time the new object becomes `p.a`, its corresponding direct subobject ([intro.object]/2; S69)."
    behavior := "GCC 16 accepts the static_assert-declaration (`p.a == 5`); Clang 21 rejects it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-void-pointer-interconvertible-member", kind := .extension, rules := ["[expr.const.core]/2", "[expr.static.cast]/12"]
    standard := "A conversion from `void*` to `int*` of a pointer to `s` of `struct S { int a; }` is not a core constant expression: the operand points to an object whose type `S` is not similar to `int`, though the result points to `s.a`, pointer-interconvertible with `s` (S70)."
    behavior := "GCC 16 accepts the static_assert-declaration (`*p == 3`); Clang 21 rejects it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-unsigned-char-indeterminate-use", kind := .missing, rules := ["[basic.indet]/2", "[expr.const.core]/2"]
    standard := "An indeterminate or erroneous value of unsigned char type that initializes an unsigned char object (a local, a parameter), is assigned to one, or is the second or third operand of a conditional, the right operand of a comma, the operand of a cast to unsigned char or a function's returned value initializing one, is no undefined or erroneous behavior ([basic.indet]/2), so a constant evaluation through these uses is a core constant expression ([expr.const.core]/2); only a result holding the value is no constant expression ([expr.const.const]/4) (S72)."
    behavior := "Clang 21 and GCC 16 reject every such static_assert: Clang \"read of uninitialized object is not allowed in a constant expression\", GCC \"the value of 'c' is not usable in a constant expression\" (automatic storage) and \"the content of uninitialized storage is not usable in a constant expression\" (dynamic storage)."
    switch := none
    clang := .has probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-unsigned-char-indeterminate-member-copy", kind := .missing, rules := ["[basic.indet]/2", "[class.copy.ctor]/15", "[expr.const.core]/2"]
    standard := "The implicit copy constructor of a class whose unsigned char member has an erroneous or indeterminate value copies it memberwise ([class.copy.ctor]/15), which [basic.indet]/2 allows for an unsigned char, so the copy in a constant evaluation is constant; a discarded-value cast to unsigned char of such a value is too (S72)."
    behavior := "Clang 21 rejects the static_assert (\"read of uninitialized object is not allowed in a constant expression\"); GCC 16 accepts it."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "constexpr-trivial-copy-indeterminate-member", kind := .extension, rules := ["[class.copy.ctor]/15", "[basic.indet]/2", "[expr.const.core]/2"]
    standard := "The implicit copy constructor of a non-union class copies each member as by direct-initialization ([class.copy.ctor]/15), so copying an `int` member with an indeterminate or erroneous value produces it, undefined or erroneous behavior ([basic.indet]/2), and the evaluation is not a core constant expression ([expr.const.core]/2). MODEL.md 9.1's S72 [I] on CWG2264 (drafting): the letter, though implementations copy the bytes of a trivially copyable class (S72)."
    behavior := "GCC 16 accepts the static_assert (it copies the object representation); Clang 21 rejects it (\"read of uninitialized object is not allowed in a constant expression\")."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-union-copy-indeterminate", kind := .missing, rules := ["[class.copy.ctor]/16", "[basic.indet]/2", "[expr.const.core]/2"]
    standard := "The implicit copy constructor of a union copies its object representation ([class.copy.ctor]/16), so copying a union whose member's value is indeterminate reads no value and the constant evaluation is constant (S72)."
    behavior := "GCC 16 rejects the static_assert (\"non-constant condition for static assertion\"); Clang 21 accepts it."
    switch := none
    clang := .lacks probed, gcc := .has probed, msvc := .unknown },
  { id := "constexpr-union-active-member-switch-padding", kind := .nonconforming, rules := ["[class.union.general]/5", "[obj.lifetime]/5", "[dcl.constexpr]/4", "[basic.indet]/1"]
    standard := "An assignment to a member of a union while another member is active implicitly creates the new member with no initialization ([class.union.general]/5), so under S84's reading (a) of [obj.lifetime]/5, extended to union members (S87, MODEL.md 9.4), its padding bits are the storage's contents before its creation; in a constexpr constructor (`union U { E e; int i; constexpr U(int) : i(1) { e = E(); } };`, `E` empty) the constant evaluation leaves in the object's storage what the same run-time initialization leaves (S85's [I] on [dcl.constexpr]/4): `e`'s byte is `i`'s byte 0, 1, for an automatic constexpr variable (probe 1), one at namespace scope (2), a block variable with static storage duration (3) and an anonymous union member (4)."
    behavior := "Clang 21's constant evaluator gives the byte 0 (its constant values carry no padding bits: exits 7, 7, 7 and 1); GCC 16 keeps the old member's byte, as kijun and its own and Clang's binaries at run time do."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "constexpr-union-copy-padding", kind := .nonconforming, rules := ["[class.copy.ctor]/16", "[class.copy.assign]/13", "[dcl.constexpr]/4", "[basic.indet]/1"]
    standard := "The implicit copy or move of a union copies its object representation ([class.copy.ctor]/16, [class.copy.assign]/13), so a union copied in a constant evaluation has the source's padding bits, as at run time (S88, MODEL.md 9.1's S88 [D]; S85's [I] on [dcl.constexpr]/4): with `constexpr U mk() { U u; u.i = 1; u.e = E(); return u; }` (`E` empty, the byte of `e` the old member's 1 by S87), a constexpr copy of a constexpr union at block scope (probe 1) and namespace scope (2), a copy within a constexpr function whose result is folded into an automatic (3) and a namespace-scope (4) variable, an assignment into an automatic and a static block variable (5), the memberwise copy of a class with a union member (6), and a by-value parameter returned (7) each have the byte 1. The only way to give a padding bit a nonzero value in a constant evaluation is S87's creation of a member by assignment, so the probes cannot tell this from that entry's departure: they show that none of the copies carries the byte."
    behavior := "Clang 21's constant evaluator gives the byte 0 in every probe (its constant values carry no padding bits: exits 7, 7, 7, 7, 6, 7, 7); GCC 16 keeps the source's byte (exit 8 each), as kijun and both compilers' binaries at run time do."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "reference-to-reference-parenthesized", kind := .extension, rules := ["[dcl.ref]/5", "[dcl.ref]/7", "[dcl.meaning.general]/8"]
    standard := "There shall be no references to references ([dcl.ref]/5); only a typedef-name or decltype-specifier denoting a reference type gives reference collapsing (/7). In `int& (&r) = i;` the parentheses do not alter the binding ([dcl.meaning.general]/8), so `r` is declared a reference to a reference, which is ill-formed (S90)."
    behavior := "Clang 21 accepts it without a diagnostic, as if the reference collapsed; GCC 16 rejects it (\"cannot declare reference to 'int&', which is not a typedef or a template type argument\")."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown },
  { id := "static-cast-rvalue-reference-bit-field", kind := .nonconforming, rules := ["[expr.static.cast]/3", "[dcl.init.ref]/5", "[class.bit]/3"]
    standard := "An lvalue of type T1 cast to \"rvalue reference to T2\": \"If the value is not a bit-field, the result refers to the object ...; otherwise, the lvalue-to-rvalue conversion is applied to the bit-field and the resulting prvalue is used as the operand of the static_cast for the remainder of this subclause\" ([expr.static.cast]/3), so `int&& r = static_cast<int&&>(s.b);` binds a temporary holding the bit-field's value, and `r = 1;` leaves `s.b` unchanged (S90): the probe exits 3."
    behavior := "Clang 21's binaries write through the reference into the bit-field (exit 2 at -O0 and -O2); GCC 16 binds a temporary (exit 3)."
    switch := none
    clang := .has probed, gcc := .lacks probed, msvc := .unknown }
]

/-- The catalogue and the dialects agree: where an entry is modelled and a compiler's
status is known, the dialect has the switch exactly when the status says so. -/
def consistent (d : Dialect) (status : Entry → Status) : Bool :=
  catalogue.all fun e =>
    match e.switch, status e with
    | some sw, .has _ => sw d
    | some sw, .lacks _ => !sw d
    | _, _ => true

/-- The draft has none of the modelled departures. -/
def standardIsStrict : Bool :=
  catalogue.all fun e =>
    match e.switch with
    | some sw => !sw Dialect.standard
    | none => true

example : standardIsStrict = true := by native_decide
example : consistent Dialect.clang (·.clang) = true := by native_decide
example : consistent Dialect.gcc (·.gcc) = true := by native_decide
example : consistent Dialect.msvc (·.msvc) = true := by native_decide

end Cxx
