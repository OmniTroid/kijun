// expect: ill-formed
// [expr.cond]/4.3.2: a const lvalue of D does not bind "lvalue reference to B", so it converts to the
// prvalue const B; the operands then have the types const B and B, which differ, and overload
// resolution finds no built-in candidate for class operands (/6, [over.built]).
struct B { int v = 1; };
struct D : B {};
int argc = 1;
int main() { const D cd; B b; return (argc ? cd : b).v; }
