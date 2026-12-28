// expect: exit 0
// [dcl.constexpr]/2, /4: a constexpr constructor and a constexpr destructor ([class.ctor.general]/1, [class.dtor]/1),
// invoked at run time as equivalent non-constexpr ones would be, their bodies calling a function that is not constexpr
extern "C" int putchar(int);
struct S {
  int v;
  constexpr S(int x) : v(x) { putchar('c'); }
  constexpr ~S() { putchar('d'); }
};
constexpr int twice(int x) { return 2 * x; }
int main() { { S s(twice(2)); putchar('0' + s.v); } putchar('\n'); return 0; }
