// expect: ill-formed
// [expr.cond]/4.1 forms the sequence from D to "lvalue reference to B" ignoring access (note); the
// conversion itself needs an accessible base class ([conv.ptr]/3, [class.access.base]/4).
struct B { int v; };
struct D : private B { int w; };
int argc = 1;
int main() { D d; B b{1}; return (argc ? d : b).v; }
