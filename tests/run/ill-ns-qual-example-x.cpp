// expect: ill-formed
// [namespace.qual]/1, example: AB::x is declared neither in AB nor in A or B, nor in Y or Z: the
// lookup finds nothing, though the global namespace declares x ([basic.lookup.general]/1)
int x;
namespace Y { void f(float); }
namespace Z { void h(double); }
namespace A { using namespace Y; void f(int); }
namespace B { using namespace Z; void f(char); }
namespace AB {
  using namespace A;
  using namespace B;
  void g();
}
int main() {
  AB::x++;
  return 0;
}
