// expect: exit 7
// [dcl.init.ref]/5, [class.bit]/3 (S90; [I] docs/UNCLEAR.md, CWG3139): an rvalue that is a bit-field binds a reference to
// const and an rvalue reference to a temporary holding its value (a static_cast of a bit-field lvalue to an rvalue
// reference: catalogue static-cast-rvalue-reference-bit-field, Clang)
struct S { int b : 3; };
int main() {
  S s{2};
  int&& r = static_cast<S&&>(s).b;
  const int& c = static_cast<S&&>(s).b;
  int&& t = S{3}.b;
  r = 0;
  return r + c + t + s.b;
}
