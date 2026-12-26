// expect: exit 7
// [class.access.base]/5, [basic.lookup.general]/4: a private member class beside a public data member of
// its name, and a public member class beside a private data member: access is checked on what each lookup
// finds, the type-only lookup of `struct S::y` the public class
class S {
  struct x { int v; };
 public:
  int x = 2;
  int f() { struct x t{3}; return t.v; }
};
class T {
  int y = 2;
 public:
  struct y { int w; };
  int f() { return y; }
};
int main() { S s; T t; struct T::y u{0}; return s.x + s.f() + t.f() + u.w; }
