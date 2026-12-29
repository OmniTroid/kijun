// expect: exit 21
// [stmt.dcl]/2, [class.dtor]/13, [expr.const.core]/2: locals created within the evaluation are destroyed in the reverse
// order of their construction when control leaves their block; each destructor writes to a local of the caller, whose
// lifetime began within the evaluation (a modification it allows)
struct L {
  int* log; int id;
  constexpr L(int* p, int i) : log(p), id(i) {}
  constexpr ~L() { *log = *log * 10 + id; }
};
constexpr int order() { int r = 0; { L a(&r, 1); L b(&r, 2); } return r; }
static_assert(order() == 21);
int main() { return order(); }
