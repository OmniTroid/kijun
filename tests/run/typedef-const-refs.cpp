// expect: exit 7
// [dcl.ref]/1: cv-qualifiers introduced through a typedef-name on a reference type are ignored: `const R`
// and `typedef const R CR;` with `typedef int& R;` are `int&`, which binds to an lvalue and modifies it
typedef int& R;
typedef const R CR;
int y = 4;
const R r = y;
CR r2 = y;
struct S { CR m; };
int main() {
  r = 5;
  r2 = r2 + 1;
  S s{y};
  s.m = s.m + 1;
  return y;
}
