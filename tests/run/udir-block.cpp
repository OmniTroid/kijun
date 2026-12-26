// expect: exit 0
// [namespace.udir]/2: a using-directive at block scope; it is active only in its block
// ([basic.lookup.unqual]/1: it must inhabit a scope of the chain or a nominated namespace's), so
// after the block y is the block variable declared later
namespace N { int y = 2; }
int main() {
  int r = 0;
  {
    using namespace N;
    r = y;
  }
  int y = 5;
  return r == 2 && y == 5 ? 0 : 1;
}
