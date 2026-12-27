// expect: exit 27
// [dcl.type.cv]/1: non-static and static data members of a type alias of a const-qualified type are const;
// an aggregate with one is initialized and copied; a class through an alias of `const S`: its object's
// const member functions, `CS::m` and `CS::Nested` (the nested-name-specifier's class), `sizeof` and
// `alignof`
typedef const int CI;
struct S {
  int a;
  CI m;
  struct Nested { int b; };
  static CI k = 3;
  static CI j;
  int get() const { return a + m; }
};
CI S::j = 4;
typedef const S CS;
using CS2 = const S;
CS s{1, 2};
CS::Nested n{5};
int main() {
  S t = s;
  CS2 u = t;
  int S::* pm = &CS::a;
  return s.get() + u.get() + n.b + CS::k + S::j + (t.*pm) + sizeof(CS) + alignof(CS2) - 4;
}
