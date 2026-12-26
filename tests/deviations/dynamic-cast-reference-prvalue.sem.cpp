// expect: ill-formed
// [expr.dynamic.cast]/2: the operand of a dynamic_cast to an lvalue reference type is an lvalue; A() is a
// prvalue (the run-time check, which would fail)
struct A { virtual ~A() {} };
struct B : A { };
int main() { try { dynamic_cast<B&>(A()); } catch (...) { return 0; } return 1; }
