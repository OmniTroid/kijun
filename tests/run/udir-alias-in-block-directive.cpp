// expect: exit 7
// [namespace.alias], [namespace.udir]/2: a namespace alias at block scope used in a using-directive of
// the same block
namespace Outer { namespace Inner { int v = 7; } }
int main() {
  namespace I = Outer::Inner;
  using namespace I;
  return v;
}
