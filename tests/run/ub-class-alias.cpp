// expect: undefined: access to an object through a glvalue of an unrelated type [basic.lval]/11
// [basic.lval]/11, [expr.static.cast]/12: an object accessed through a glvalue of another class type
struct A { int a; }; struct B { int b; }; int main() { A x{1}; B* p = static_cast<B*>(static_cast<void*>(&x)); B y = *p; return y.b; }
