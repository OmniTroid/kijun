// expect: exit 7
// [expr.cond]/4.1: `D` converts to "lvalue reference to const B" when the B operand is const, binding
// directly; the result is a const lvalue of B (/5), here bound to a reference to const.
struct B { int v; };
struct D : B { int w; };
int argc = 1;
int main() {
  D d{{3}, 2};
  const B b{4};
  const B& r = argc > 0 ? d : b;
  const B& s = argc > 5 ? d : b;
  return r.v + s.v;
}
