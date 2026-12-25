// expect: exit 0
// [class.mi]/4, /6: one V subobject in a D, so d.v names one member ([class.member.lookup]/8)
struct V { int v; };
struct A : virtual V { };
struct B : virtual V { };
struct D : A, B { };
int main() { D d; d.v = 1; return d.v - 1; }
