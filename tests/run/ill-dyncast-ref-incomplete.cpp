// expect: ill-formed
// [expr.dynamic.cast]/2: the operand is of an incomplete class type
struct B { virtual ~B() {} };
struct I;
I& g();
int main() { dynamic_cast<B&>(g()); return 0; }
