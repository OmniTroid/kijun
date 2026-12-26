// expect: exit 0
// [basic.lookup.udir]/1: the lookup of a using-directive's namespace-name considers only namespace
// names, so the block variable N does not hide the namespace N
namespace N { int x = 4; }
int main() {
  int N = 1;
  using namespace N;
  return x + N == 5 ? 0 : 1;
}
