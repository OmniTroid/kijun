// expect: exit 0
// [intro.execution]/5, the example, in the parts in the subset: S s1(1) and S s2 = 2, each a full-expression
// comprising the call of S::S(int); if (S(3).v()), whose temporary is destroyed after the lvalue-to-rvalue
// and int to bool conversions; s2 destroyed at the end of the block, s1 at the end of the program
extern "C" int putchar(int);
struct S {
  S(int i): I(i) { }            // full-expression is initialization of I
  int& v() { return I; }
  ~S() { putchar('0' + I); }
private:
  int I;
};
S s1(1);
void f() {
  S s2 = 2;
  if (S(3).v())
  { putchar('t'); }
  putchar('|');
}
int main() { f(); putchar('\n'); return 0; }
