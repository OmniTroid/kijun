// expect: exit 321
// [class.dtor]/13, [dcl.init.aggr]/8: the elements of a local array are constructed in order and destroyed in the
// reverse order of their construction, in the constant evaluation as at run time (the exit status 321 mod 256)
struct L {
  int* log; int id;
  constexpr L(int* p, int i) : log(p), id(i) {}
  constexpr ~L() { *log = *log * 10 + id; }
};
constexpr int order() { int r = 0; { L a[3] = {L(&r, 1), L(&r, 2), L(&r, 3)}; } return r; }
static_assert(order() == 321);
int main() { return order(); }
