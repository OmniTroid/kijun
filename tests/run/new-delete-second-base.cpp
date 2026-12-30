// expect: exit 2
// [expr.delete]/2, /3, /10 (S63): the operand points to the second base class subobject of the object created, whose class
// has a virtual destructor: the most derived object is destroyed and its storage deallocated
extern "C" int putchar(int);
struct A { virtual ~A() { putchar('a'); } int a = 1; };
struct B { virtual ~B() { putchar('b'); } int b = 2; };
struct C : A, B { ~C() { putchar('c'); } };
int main() { B* p = new C; int r = p->b; delete p; return r; }
