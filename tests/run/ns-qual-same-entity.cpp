// expect: exit 0
// [namespace.qual]/2, example (made to run, without BD, which needs a using-declaration): BC::a finds
// A::a through B and through C, one declaration found twice, which is not an ambiguity
namespace A {
  int a = 1;
}
namespace B {
  using namespace A;
}
namespace C {
  using namespace A;
}
namespace BC {
  using namespace B;
  using namespace C;
}
int main() {
  BC::a++;
  return BC::a == 2 ? 0 : 1;
}
