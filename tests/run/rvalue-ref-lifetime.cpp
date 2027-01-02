// expect: exit 0
// [class.temporary]/6 (S90): the temporary an rvalue reference binds persists for the lifetime of the reference, as for a
// reference to const: through its conversion to a base class (`S&& s = D{}` binds the base class subobject of the extended
// temporary, whose complete object is destroyed with the reference), through a static_cast materializing it, and for a
// reference member of an aggregate at namespace and block scope
extern "C" int putchar(int);
struct S { int v; ~S() { putchar(83); } };
struct D : S { ~D() { putchar(68); } };
struct M { int v; ~M() { putchar(48 + v); } };
struct A { M&& m; };
A a{M{1}};
int main() {
  { S&& s = D{}; putchar(73); (void)s; }
  putchar(79);
  { S&& t = static_cast<S&&>(S{1}); putchar(65); (void)t; }
  A b{M{2}};
  putchar(66);
  return b.m.v - 2;
}
