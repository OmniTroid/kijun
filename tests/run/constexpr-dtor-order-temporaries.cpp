// expect: exit 21
// [class.temporary]/4: the temporaries of a full-expression are destroyed at its end in the reverse order of their
// construction, in the constant evaluation as at run time ([expr.comma]/1 sequences the operands)
struct L {
  int* log; int id;
  constexpr L(int* p, int i) : log(p), id(i) {}
  constexpr ~L() { *log = *log * 10 + id; }
};
constexpr int order() { int r = 0; (L(&r, 1), L(&r, 2), 0); return r; }
static_assert(order() == 21);
int main() { return order(); }
