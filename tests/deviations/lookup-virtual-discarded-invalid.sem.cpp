// expect: exit 0
// [class.member.lookup]/6 (its example): S(x,D) is invalid, but its subobjects A and B of the
// virtual C are base class subobjects of E, so S(x,F) is S(x,E) (GCC calls it ambiguous: catalogue
// entry lookup-virtual-discarded-invalid)
struct A { int x; };
struct B { float x; };
struct C: public A, public B { };
struct D: public virtual C { };
struct E: public virtual C { char x; };
struct F: public D, public E { };
int main() { F f; f.x = 0; return f.x; }
