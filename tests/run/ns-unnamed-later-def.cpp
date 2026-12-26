// expect: exit 0
// [namespace.unnamed]/1: a class, a function and a static data member declared in one unnamed
// namespace definition and defined in a later one of the same scope are members of one namespace
namespace { struct S; int f(); struct T { static int s; }; }
namespace {
  struct S { int v = 2; };
  int f() { return 3; }
  int T::s = 4;
}
int main() { S s; return s.v + f() + T::s == 9 ? 0 : 1; }
