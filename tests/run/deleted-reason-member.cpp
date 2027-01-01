// expect: exit 7
// [dcl.fct.def.general]/1: a deleted-function-body `= delete ( unevaluated-string ) ;` of member functions, constructors,
// destructors and assignment operators in their class (S86; before, "expected ';'", a false ill-formed report)
struct S {
  S() = delete("use S(int)");
  S(int v) : x(v) {}
  S(const S&) = delete("not copyable");
  S& operator=(const S&) = delete("not assignable");
  void f() = delete("no f");
  int g() const { return x; }
  int x;
};
struct D { ~D() = delete("never destroyed"); };
int main() { S s(7); return s.g(); }
