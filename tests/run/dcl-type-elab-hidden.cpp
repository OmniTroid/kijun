// expect: exit 9
// [dcl.type.elab]/5, note: "an elaborated-type-specifier can be used to refer to a previously declared
// class-name or enum-name even if the name has been hidden by a non-type declaration": a class hidden by a
// variable, an enumeration by a function, and a class by an enumerator, each named by `struct` or `enum`
struct A { int v; };
int A = 1;
enum E { e1 = 2 };
int E() { return 3; }
struct C { int w; };
enum { C = 3 };
int main() {
  struct A a{0};
  enum E e = e1;
  struct C c{0};
  return A + e + E() + C + a.v + c.w;
}
