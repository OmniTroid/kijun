// expect: exit 15
// [class.union.anon]/2, [namespace.qual]/1, [basic.lookup.unqual]/2: members of static anonymous unions
// of unnamed namespaces (static is redundant there) found by qualified lookup and through
// using-directives
namespace N { namespace { static union { int a; long b; }; } }
namespace { namespace M { static union { int c; }; } }
int main() {
  int r = 0;
  N::a = 1;
  if (N::a == 1) r += 1;
  { using namespace N; a = 2; if (a == 2 && N::a == 2) r += 2; }
  M::c = 4;
  if (::M::c == 4) r += 4;
  N::b = 5;
  if (N::b == 5) r += 8;
  return r;
}
