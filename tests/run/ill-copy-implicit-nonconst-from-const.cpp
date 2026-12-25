// expect: ill-formed
// [class.copy.ctor]/7: the implicitly declared copy constructor is `X(X&)` here, which cannot copy
// a const object (/4, note, and its example).
struct M { M() {} M(M&) {} };
struct X { M m; };
int main() {
  const X a;
  X b(a);
  return 0;
}
