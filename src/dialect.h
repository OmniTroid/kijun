#pragma once

// Mirrors formal/Cxx/Dialect.lean: the switches by which a compiler departs from the
// working draft. All off is the draft. Each switch has an entry in the Lean catalogue.
struct Dialect {
  const char* name = "standard";
  // lexing
  bool dollarInIdentifier = false;
  bool loneQuote = false;
  // literals
  bool noOctalPrefix = false;
  bool decimalAsUnsigned = false;
  bool decimalAsInt128 = false;
  bool integerTruncates = false;
  bool sizeSuffixSigned = false;
  bool escapeOutOfRange = false;
  bool unknownEscape = false;
  bool escapeE = false;
  bool floatOverflowInfinity = false;
  bool lazyNumber = false;
  bool availabilityVersion = false;
  // macro definitions
  bool redefinition = false;
  bool noSpaceAfterMacroName = false;
  bool keywordMacro = false;
  bool vaArgsOutsideVariadic = false;
  bool namedVariadic = false;
  // macro replacement
  bool commaElision = false;
  bool lineAtCloseParen = false;
  // conditional inclusion
  bool definedAfterReplacement = false;
  bool overflowWraps = false;
  bool multicharLiteral = false;
  bool extraTokens = false;
  const char* const* queries = nullptr;  // null-terminated
  // other directives
  bool includeNext = false;
  bool identDirective = false;
  bool assertDirective = false;
  bool pragmaOnce = false;
  bool onceInMainFile = false;
  bool pragmaPushPopMacro = false;
  // declarations
  bool zeroLengthArray = false;
  bool scalarBraces = false;
  bool narrowingNonConstant = false;
  bool enumDoubleWidth = false;
  bool designatedElision = false;
  bool assignListDirect = false;
  // expressions
  bool enumEnumConversion = false;
  bool enumFloatConversion = false;

  static Dialect standard() { return {}; }
  static Dialect clang() {
    static const char* const q[] = {
        "__has_feature", "__has_extension", "__has_builtin", "__has_attribute",
        "__has_c_attribute", "__has_declspec_attribute", "__is_identifier", "__has_warning",
        "__has_constexpr_builtin", "__is_target_arch", "__is_target_vendor", "__is_target_os",
        "__is_target_environment", "__is_target_variant_os", "__is_target_variant_environment",
        nullptr};
    Dialect d;
    d.name = "clang";
    d.dollarInIdentifier = d.loneQuote = true;
    d.decimalAsUnsigned = d.unknownEscape = d.escapeE = d.floatOverflowInfinity = true;
    d.lazyNumber = d.availabilityVersion = true;
    d.redefinition = d.noSpaceAfterMacroName = d.keywordMacro = true;
    d.vaArgsOutsideVariadic = d.namedVariadic = true;
    d.commaElision = d.lineAtCloseParen = true;
    d.definedAfterReplacement = d.overflowWraps = d.multicharLiteral = d.extraTokens = true;
    d.queries = q;
    d.includeNext = d.identDirective = true;
    d.pragmaOnce = d.pragmaPushPopMacro = true;
    d.zeroLengthArray = d.scalarBraces = true;
    d.enumDoubleWidth = true;
    d.designatedElision = true;
    d.assignListDirect = true;
    return d;
  }
  static Dialect gcc() {
    static const char* const q[] = {"__has_feature", "__has_extension", "__has_builtin",
                                    "__has_attribute", "__has_c_attribute", nullptr};
    Dialect d = clang();
    d.name = "gcc";
    d.lineAtCloseParen = false;
    d.noOctalPrefix = true;
    d.lazyNumber = false;
    d.decimalAsUnsigned = false;
    d.decimalAsInt128 = d.integerTruncates = d.sizeSuffixSigned = d.escapeOutOfRange = true;
    d.onceInMainFile = true;
    d.queries = q;
    d.assertDirective = true;
    d.scalarBraces = false;
    d.narrowingNonConstant = true;
    d.enumEnumConversion = true;
    d.enumFloatConversion = true;
    d.enumDoubleWidth = false;
    d.assignListDirect = false;
    return d;
  }
  // MSVC with /Zc:preprocessor. Not checked against the compiler.
  static Dialect msvc() {
    Dialect d;
    d.name = "msvc";
    d.dollarInIdentifier = true;
    d.redefinition = d.extraTokens = true;
    d.commaElision = true;
    d.pragmaOnce = d.pragmaPushPopMacro = true;
    return d;
  }
};
