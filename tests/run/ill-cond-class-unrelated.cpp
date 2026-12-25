// expect: ill-formed
// [expr.cond]/4: two unrelated classes without converting constructors: no sequence is formed, and
// the operands' different class types have no built-in candidate (/6).
struct A { int v; };
struct B { int v; };
int argc = 1;
int main() { A a{1}; B b{2}; return (argc ? a : b).v; }
