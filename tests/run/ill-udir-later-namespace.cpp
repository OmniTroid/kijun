// expect: ill-formed
// [basic.lookup.udir]/1, [basic.lookup.general]/1: the namespace-name of a using-directive is looked up
// at its point: N, declared after it, is not found
int main() {
  using namespace N;
  return 0;
}
namespace N { }
