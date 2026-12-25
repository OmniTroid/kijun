// expect: not in the reference yet
// [class.mi]/4, /6: virtual base classes are not in the reference yet
struct V { int v; };
struct A : virtual V { };
struct B : virtual V { };
struct D : A, B { };
int main() { D d; d.v = 1; return d.v - 1; }
