// expect: ill-formed
// [basic.lookup.unqual]/1: the using-directive inhabits the inner block, which does not contain the
// second use of x, so x is not found there ([basic.lookup.general]/1)
namespace N { int x = 2; }
int main() {
  {
    using namespace N;
    x = 3;
  }
  return x;
}
