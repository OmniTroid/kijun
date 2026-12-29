// expect: exit 99
// [class.dtor]/13: the destructor's body runs, then the non-static data members are destroyed in the reverse order of
// their declaration, then the base class subobjects, in the reverse order of their construction: 1, 2, 3, 4
struct L {
  int* log; int id;
  constexpr L(int* p, int i) : log(p), id(i) {}
  constexpr ~L() { *log = *log * 10 + id; }
};
struct B : L { constexpr B(int* p) : L(p, 4) {} };
struct M : B {
  L x, y; int* log;
  constexpr M(int* p) : B(p), x(p, 3), y(p, 2), log(p) {}
  constexpr ~M() { *log = *log * 10 + 1; }
};
constexpr int order() { int r = 0; { M m(&r); } return r; }
static_assert(order() == 1234);
int main() { return order() % 100 == 34 ? 99 : 0; }
