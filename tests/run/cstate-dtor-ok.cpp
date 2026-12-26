// expect: exit 0
// [class.dtor]/13, [class.cdtor]/1: a destructor's body may use the object's members and bases, which are
// destroyed after it; a member's destructor may use an earlier member, destroyed after it; and a base
// class's destructor its own members (MODEL.md 9.1). Output shows the order.
extern "C" int putchar(int);
struct A { char c; A(char x) : c(x) {} ~A() { putchar(c); } char get() { return c; } };
struct M { A* other; M(A* o) : other(o) {} ~M() { putchar(other->get()); } };
struct B { A own; B() : own('b') {} ~B() { putchar(own.get()); } };
struct D : B { A first; M second; D() : first('f'), second(&first) {} ~D() { putchar(first.get()); putchar(own.get()); } };
int main() { { D d; } putchar('\n'); return 0; }
