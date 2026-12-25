// expect: ill-formed
// [dcl.fct.def.default]/2: defaulted on its first declaration with a parameter `const X&` where
// the implicitly declared copy constructor would take `X&` ([class.copy.ctor]/7), the copy
// constructor is defined as deleted.
struct M { M() {} M(M&) {} };
struct X {
  M m;
  X() {}
  X(const X&) = default;
};
int main() {
  X a;
  X b(a);
  return 0;
}
