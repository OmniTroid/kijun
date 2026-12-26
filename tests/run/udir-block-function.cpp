// expect: exit 0
// [basic.lookup.unqual]/2: a using-directive in a function body and in a nested block of it; the
// nominated namespaces' members appear in the global namespace
namespace A { int f() { return 1; } }
namespace B { int g() { return 2; } }
int h() {
  using namespace A;
  int r = f();
  {
    using namespace B;
    r += g() + f();
  }
  return r;
}
int main() { return h() == 4 ? 0 : 1; }
