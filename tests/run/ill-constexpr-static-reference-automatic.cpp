// expect: ill-formed
// [dcl.constexpr]/6's example: `static constexpr int& sr = x;` (x is not constexpr-representable at the point of namespace scope after it)
namespace N {
  void f() {
    int x;
    static constexpr int& sr = x;
  }
}
int main() { return 0; }
