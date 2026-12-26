// expect: exit 0
// [class.inhctor.init]/1: the other subobjects initialized as by D's defaulted default constructor, after the B
// subobject: a second base class by its default constructor, a member by its default member initializer, a
// member of class type by its default constructor, and one without an initializer left alone
extern "C" int putchar(int);
struct B { int v; B(int x) : v(x) { putchar('B'); } };
struct C { C() { putchar('C'); } };
struct M { int m; M() : m(9) { putchar('M'); } };
int get() { putchar('g'); return 7; }
struct D : B, C { using B::B; int x; int y = get(); M m; };
int main() { D d(3); putchar('\n'); return d.v == 3 && d.y == 7 && d.m.m == 9 ? 0 : 1; }
