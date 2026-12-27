// expect: exit 0
// [class.temporary]/6: functional notation to a reference type with a braced-init-list, the reference bound to the
// result of a temporary materialization conversion ([dcl.init.list]/3.10: CR{1} for an int, CS{3}, CS{} and CR{}
// value-initialized), extended; or bound directly to the sole element, a temporary expression (CS{S{4}}, /3.9)
extern "C" int putchar(int);
struct S { int v; ~S() { putchar(48 + v); } };
typedef const int& CR;
typedef const S& CS;
int main() {
  {
    const int& a = CR{1};
    const S& c = CS{3};
    const S& d = CS{};
    const int& e = CR{};
    const S& f = CS{S{4}};
    putchar('|');
    if (a != 1 || c.v != 3 || d.v != 0 || e != 0 || f.v != 4) return 1;
  }
  putchar('\n');
  return 0;
}
