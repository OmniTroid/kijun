// expect: exit 7
// [class.union.anon]/2, [basic.link]/4, [namespace.qual]/1, [basic.lookup.unqual]/2: an anonymous union
// of an unnamed namespace nested in a named namespace, found by N::a and through a using-directive
namespace N { namespace { union { int a; long b; }; } }
int main() {
  int r = 0;
  N::a = 1;
  if (N::a == 1) r += 1;
  { using namespace N; a = 2; if (a == 2 && N::a == 2) r += 2; }
  N::b = 5;
  if (N::b == 5) r += 4;
  return r;
}
