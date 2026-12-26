// expect: ill-formed
// [namespace.udir]/2: a using-directive shall not appear in class scope
namespace N { int x = 1; }
struct S {
  using namespace N;
};
int main() { return 0; }
