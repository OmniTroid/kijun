// expect: exit 0
// [namespace.udir]/5, [basic.lookup.unqual]/1: a using-directive in a nominated namespace is active
// too: M's members are found through N's directive
namespace M { int m = 3; }
namespace N { using namespace M; int n = 4; }
int main() {
  using namespace N;
  return m + n == 7 ? 0 : 1;
}
