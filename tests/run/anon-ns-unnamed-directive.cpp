// expect: exit 9
// [basic.lookup.unqual]/2, [namespace.qual]/1: an anonymous union of an unnamed namespace nested in a
// named namespace, found through a using-directive and through the unnamed namespace's directive
namespace A { namespace { static union { int x; char y; }; } int get() { return x; } }
namespace B { using namespace A; int set(int v) { x = v; return A::x; } }
int main() { int r = B::set(4); return r + A::get() + 1; }
