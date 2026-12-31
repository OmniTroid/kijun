// expect: exit 0
// [expr.dynamic.cast]/3, /6 (S75): a dynamic_cast to the operand's own class and to a base class of the null pointer value is
// the null pointer value; the machine's check of the operand (TExpr.dynCheck) designates no object
struct A { int a; };
struct B : A { virtual ~B() {} };
int main() {
  B* p = nullptr;
  B* q = dynamic_cast<B*>(p);
  A* r = dynamic_cast<A*>(p);
  const B* s = dynamic_cast<const B*>(p);
  return q == nullptr && r == nullptr && s == nullptr ? 0 : 1;
}
