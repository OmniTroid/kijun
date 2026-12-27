// expect: exit 0
// [expr.cast]/4, [expr.type.conv]/2: (const int&)1, CR(2), (const S&)S{3} and CS(S{4}) are static_casts binding a
// temporary, extended by the reference ([class.temporary]/6's note: `const int& x = (const int&)1;`)
extern "C" int putchar(int);
struct S { int v; ~S() { putchar(48 + v); } };
typedef const int& CR;
typedef const S& CS;
int main() {
  {
    const int& a = (const int&)1;
    const int& b = CR(2);
    const S& c = (const S&)S{3};
    const S& d = CS(S{4});
    putchar('|');
    if (a + b != 3 || c.v + d.v != 7) return 1;
  }
  putchar('\n');
  return 0;
}
