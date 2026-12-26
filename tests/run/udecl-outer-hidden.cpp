// expect: exit 0
// [basic.lookup.unqual]/1: a using-declarator at namespace scope is hidden in a block by a declaration
// of the name there
namespace N { int x = 2; }
using N::x;
int main() {
  int r = x;
  {
    int x = 5;
    r = r * 10 + x;
  }
  return r == 25 ? 0 : 1;
}
