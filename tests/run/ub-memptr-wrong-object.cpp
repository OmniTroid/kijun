// expect: undefined: a pointer to member applied to an object of another type [expr.mptr.oper]/4
// [expr.mptr.oper]/4: the object is not of the class (B is not standard-layout, so the cast does not reach a B)
struct A { int a; }; struct B { int b; private: int c; }; int main() { A x{1}; B* p = static_cast<B*>(static_cast<void*>(&x)); int B::* m = &B::b; return p->*m; }
