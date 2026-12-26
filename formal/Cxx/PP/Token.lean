import Cxx.Dialect
/-! Preprocessing tokens. [lex.pptoken] -/
namespace Cxx.PP

inductive Kind where
  | ident | number | charLit | strLit | headerName | punct
  | other        -- a single character matching no other category, [lex.pptoken]/1
  | placemarker  -- exists only within phase 4, [cpp.concat]/2
  deriving BEq, Repr, DecidableEq

/-- Where a token comes from (DESIGN.md, build order step 1: the first piece of the source manager): the
main source file, a header or source file the program supplies (found beside the including file or through
`-I`), or a header of the implementation (`lib/include`, at the end of the angled search list of the
phase-7 modes; component 12). A token produced by macro replacement has the origin of the macro
invocation it replaces, as it has its line ([cpp.replace], [cpp.rescan]): the point of expansion. -/
inductive Origin where
  | main | program | impl
  deriving BEq, Repr, DecidableEq

structure Token where
  kind : Kind
  text : String
  ws : Bool := false          -- preceded by whitespace
  nl : Bool := false          -- first token on its logical source line
  line : Nat := 0
  hide : List String := []    -- macro names no longer available for replacement, [cpp.rescan]/3
  directive : Bool := false   -- part of a pragma or other directive line kept in the output
  origin : Origin := .main
  deriving Repr

abbrev Err := String

def Token.isPunct (t : Token) (s : String) : Bool := t.kind == .punct && t.text == s
def Token.isIdent (t : Token) (s : String) : Bool := t.kind == .ident && t.text == s

/-- `#` or its alternative spelling. -/
def Token.isHash (t : Token) : Bool := t.isPunct "#" || t.isPunct "%:"
def Token.isHashHash (t : Token) : Bool := t.isPunct "##" || t.isPunct "%:%:"

def placemarker : Token := { kind := .placemarker, text := "" }

end Cxx.PP
