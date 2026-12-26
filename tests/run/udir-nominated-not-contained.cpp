// expect: exit 0
// [basic.lookup.unqual]/2: the namespaces a using-directive active in A nominates are searched with the
// scope that contains them: X, transitively active through M, is contained by A, so its v hides the
// global v from A, though M, which nominates it, is a member of the global namespace
int v = 1;
namespace A { namespace X { int v = 2; } }
namespace M { using namespace A::X; }
namespace A {
  using namespace M;
  int f() { return v; }
}
int main() { return A::f() == 2 ? 0 : 1; }
